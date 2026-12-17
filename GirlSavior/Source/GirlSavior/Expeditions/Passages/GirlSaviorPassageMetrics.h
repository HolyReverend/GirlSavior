#pragma once

#include "CoreMinimal.h"

class UWorld;

class FGirlSaviorPassageMetrics
{
public:
    FGirlSaviorPassageMetrics() = default;
    ~FGirlSaviorPassageMetrics();

    FGirlSaviorPassageMetrics(const FGirlSaviorPassageMetrics&) = delete;
    FGirlSaviorPassageMetrics& operator=(const FGirlSaviorPassageMetrics&) = delete;

    void Tick(const UWorld& World, const FGuid& TransitionId, int32 Phase, double StationCm);
    bool Flush();

private:
#if UE_BUILD_DEVELOPMENT
    struct FFrameSample
    {
        uint64 Frame;
        double ElapsedMs;
        double IntervalMs;
        FGuid TransitionId;
        int32 Phase;
        double StationCm;
        double GameMs;
        double RenderMs;
        double RhiMs;
        double GpuMs;
        int64 PrivateBytes;
        int64 VramUsedBytes;
        int64 VramBudgetBytes;
        int32 StreamingHandles;
        int32 LoadedStreamingLevels;
        int32 ActorCount;
        int32 GcCount;
        double GcWallMs;
        int32 ActivePsoPrecompiles;
    };

    void StopCollecting();
    void BeginGarbageCollection();
    void EndGarbageCollection();

    TArray<FFrameSample> Samples;
    FDelegateHandle PreGcHandle;
    FDelegateHandle PostGcHandle;
    double StartSeconds = 0.0;
    double PreviousSeconds = 0.0;
    double NextMemorySampleSeconds = 0.0;
    double GcStartSeconds = 0.0;
    double GcWallMsSinceTick = 0.0;
    int32 GcCountSinceTick = 0;
    bool bStopped = false;
#endif
};
