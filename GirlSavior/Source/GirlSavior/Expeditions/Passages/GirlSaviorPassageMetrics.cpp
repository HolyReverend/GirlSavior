#include "Expeditions/Passages/GirlSaviorPassageMetrics.h"

#if UE_BUILD_DEVELOPMENT
#include "DynamicRHI.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "CoreGlobals.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PipelineStateCache.h"
#include "RenderTimer.h"
#include "RHIStats.h"
#include "UObject/UObjectGlobals.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorPassageMetrics, Log, All);

namespace
{
constexpr int32 MaxSamples = 120000;
constexpr double MemorySampleIntervalSeconds = 0.25;

bool IsCaptureRequested()
{
    const TCHAR* CommandLine = FCommandLine::Get();
    FString ProfileText;
    FString UserDir;
    FGuid Profile;
    return FParse::Param(CommandLine, TEXT("Passage61Measure"))
        && FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), ProfileText)
        && FGuid::ParseExact(ProfileText, EGuidFormats::Digits, Profile) && Profile.IsValid()
        && FParse::Value(CommandLine, TEXT("UserDir="), UserDir)
        && !UserDir.IsEmpty() && !FPaths::IsRelative(UserDir)
        && FPaths::IsSamePath(FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir()), UserDir)
        && !FPaths::IsSamePath(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()), UserDir);
}

double TimingMs(uint32 Cycles)
{
    return Cycles > 0 ? FPlatformTime::ToMilliseconds64(Cycles) : -1.0;
}
}

void FGirlSaviorPassageMetrics::BeginGarbageCollection()
{
    GcStartSeconds = FPlatformTime::Seconds();
}

void FGirlSaviorPassageMetrics::EndGarbageCollection()
{
    if (GcStartSeconds > 0.0)
    {
        ++GcCountSinceTick;
        GcWallMsSinceTick += (FPlatformTime::Seconds() - GcStartSeconds) * 1000.0;
        GcStartSeconds = 0.0;
    }
}

void FGirlSaviorPassageMetrics::StopCollecting()
{
    bStopped = true;
    if (PreGcHandle.IsValid())
    {
        FCoreUObjectDelegates::GetPreGarbageCollectDelegate().Remove(PreGcHandle);
        FCoreUObjectDelegates::GetPostGarbageCollect().Remove(PostGcHandle);
        PreGcHandle.Reset();
        PostGcHandle.Reset();
    }
}
#endif

FGirlSaviorPassageMetrics::~FGirlSaviorPassageMetrics()
{
#if UE_BUILD_DEVELOPMENT
    StopCollecting();
#endif
}

void FGirlSaviorPassageMetrics::Tick(const UWorld& World, const FGuid& TransitionId, int32 Phase, double StationCm)
{
#if UE_BUILD_DEVELOPMENT
    static const bool bCaptureRequested = IsCaptureRequested();
    if (!bCaptureRequested || bStopped || World.WorldType != EWorldType::Game)
    {
        return;
    }

    const double NowSeconds = FPlatformTime::Seconds();
    if (Samples.IsEmpty())
    {
        StartSeconds = NowSeconds;
        Samples.Reserve(MaxSamples);
        PreGcHandle = FCoreUObjectDelegates::GetPreGarbageCollectDelegate().AddRaw(
            this, &FGirlSaviorPassageMetrics::BeginGarbageCollection);
        PostGcHandle = FCoreUObjectDelegates::GetPostGarbageCollect().AddRaw(
            this, &FGirlSaviorPassageMetrics::EndGarbageCollection);
    }

    const bool bBoundary = Samples.IsEmpty() || Samples.Last().TransitionId != TransitionId || Samples.Last().Phase != Phase;
    FFrameSample& Sample = Samples.AddDefaulted_GetRef();
    Sample.Frame = GFrameCounter;
    Sample.ElapsedMs = (NowSeconds - StartSeconds) * 1000.0;
    Sample.IntervalMs = PreviousSeconds > 0.0 ? (NowSeconds - PreviousSeconds) * 1000.0 : -1.0;
    PreviousSeconds = NowSeconds;
    Sample.TransitionId = TransitionId;
    Sample.Phase = Phase;
    Sample.StationCm = StationCm;

    // These engine counters come from the latest published thread or GPU frame.
    Sample.GameMs = TimingMs(GGameThreadTime);
    Sample.RenderMs = TimingMs(GRenderThreadTime);
    Sample.RhiMs = TimingMs(GRHIThreadTime);
    Sample.GpuMs = GDynamicRHI ? TimingMs(RHIGetGPUFrameCycles()) : -1.0;
    Sample.PrivateBytes = -1;
    Sample.VramUsedBytes = -1;
    Sample.VramBudgetBytes = -1;
    if (bBoundary || NowSeconds >= NextMemorySampleSeconds)
    {
        NextMemorySampleSeconds = NowSeconds + MemorySampleIntervalSeconds;
#if PLATFORM_WINDOWS
        const FPlatformMemoryStats ProcessMemory = FPlatformMemory::GetStats();
        Sample.PrivateBytes = ProcessMemory.UsedVirtual > 0 ? static_cast<int64>(ProcessMemory.UsedVirtual) : -1;
#endif
        if (GDynamicRHI)
        {
            FRHIMemoryStats VideoMemory;
            RHIGetMemoryStats(VideoMemory);
            if (VideoMemory.BudgetLocal > 0)
            {
                Sample.VramUsedBytes = static_cast<int64>(VideoMemory.UsedLocal);
                Sample.VramBudgetBytes = static_cast<int64>(VideoMemory.BudgetLocal);
            }
        }
    }

    Sample.StreamingHandles = World.GetStreamingLevels().Num();
    Sample.LoadedStreamingLevels = 0;
    for (const ULevelStreaming* StreamingLevel : World.GetStreamingLevels())
    {
        Sample.LoadedStreamingLevels += StreamingLevel && StreamingLevel->IsLevelLoaded() ? 1 : 0;
    }
    Sample.ActorCount = -1;
    if (bBoundary || Sample.PrivateBytes > 0)
    {
        Sample.ActorCount = 0;
        for (const ULevel* Level : World.GetLevels())
        {
            for (const AActor* Actor : Level->Actors)
            {
                Sample.ActorCount += IsValid(Actor) ? 1 : 0;
            }
        }
    }
    Sample.GcCount = GcCountSinceTick;
    Sample.GcWallMs = GcWallMsSinceTick;
    GcCountSinceTick = 0;
    GcWallMsSinceTick = 0.0;
    Sample.ActivePsoPrecompiles = GDynamicRHI ? PipelineStateCache::GetNumActivePipelinePrecompileTasks() : -1;

    if (Samples.Num() == MaxSamples)
    {
        StopCollecting();
        UE_LOG(LogGirlSaviorPassageMetrics, Warning, TEXT("Passage61 capture reached its %d frame limit"), MaxSamples);
    }
#endif
}

bool FGirlSaviorPassageMetrics::Flush()
{
#if UE_BUILD_DEVELOPMENT
    StopCollecting();
    if (Samples.IsEmpty())
    {
        return true;
    }

    FString Csv = TEXT("frame,elapsed_ms,interval_ms,transition_id,phase,station_cm,game_ms,render_ms,rhi_ms,gpu_ms,private_bytes,vram_used_bytes,vram_budget_bytes,streaming_handles,loaded_streaming_levels,actor_count,gc_count,gc_wall_ms,active_pso_precompiles\n");
    Csv.Reserve(Csv.Len() + Samples.Num() * 180);
    for (const FFrameSample& Sample : Samples)
    {
        Csv.Appendf(TEXT("%llu,%.6f,%.6f,%s,%d,%.3f,%.6f,%.6f,%.6f,%.6f,%lld,%lld,%lld,%d,%d,%d,%d,%.6f,%d\n"),
            Sample.Frame, Sample.ElapsedMs, Sample.IntervalMs, *Sample.TransitionId.ToString(EGuidFormats::Digits),
            Sample.Phase, Sample.StationCm, Sample.GameMs, Sample.RenderMs, Sample.RhiMs, Sample.GpuMs,
            Sample.PrivateBytes, Sample.VramUsedBytes, Sample.VramBudgetBytes, Sample.StreamingHandles,
            Sample.LoadedStreamingLevels, Sample.ActorCount, Sample.GcCount, Sample.GcWallMs, Sample.ActivePsoPrecompiles);
    }

    const FString Directory = FPaths::ProjectSavedDir() / TEXT("Passage61");
    const FString Path = Directory / TEXT("Frames.csv");
    IFileManager::Get().MakeDirectory(*Directory, true);
    if (!FFileHelper::SaveStringToFile(Csv, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        UE_LOG(LogGirlSaviorPassageMetrics, Error, TEXT("Could not save Passage61 frame metrics to %s"), *Path);
        return false;
    }

    UE_LOG(LogGirlSaviorPassageMetrics, Display, TEXT("Saved %d Passage61 frame samples to %s"), Samples.Num(), *Path);
    Samples.Empty();
#endif
    return true;
}
