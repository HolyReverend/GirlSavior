#if PLATFORM_WINDOWS && UE_BUILD_DEVELOPMENT && !WITH_EDITOR

#include "AIController.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionFixtureGate.h"
#include "HAL/FileManager.h"
#include "InputAction.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorLightingRoom, Log, All);

namespace
{
constexpr TCHAR ComparisonMap[] = TEXT("/Game/Maps/TestMaps/ExpeditionRoomConnections");
constexpr double GateThresholdY = 400.0;
constexpr int32 DashFrameCount = 50;
constexpr int32 DashInputFrame = 17;
const FVector TorchStart(1400, 615, 90);
const FVector FarWitnessPosition(1400, 145, 45);

void SendKey(AGirlSaviorPlayerController& Controller, FViewport& Viewport, const FKey& Key, EInputEvent Event)
{
    Controller.InputKey(FInputKeyEventArgs(&Viewport, INPUTDEVICEID_NONE, Key, Event, FPlatformTime::Cycles64()));
}

bool IssueForwardMove(AGirlSaviorPlayerController& Controller, const AGirlSaviorPlayerCameraManager& Camera)
{
    auto* Input = Cast<UEnhancedPlayerInput>(Controller.PlayerInput);
    const auto* Move = FindObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
    if (!Input || !Move || !Controller.CanUseGameplayInput())
    {
        return false;
    }
    const FVector Direction(0, -1, 0);
    const FVector2D Intent(FVector::DotProduct(Direction, Camera.ToWorldMoveIntent(FVector2D(1, 0))),
        FVector::DotProduct(Direction, Camera.ToWorldMoveIntent(FVector2D(0, 1))));
    Input->InjectInputForAction(Move, FInputActionValue(Intent));
    return true;
}

bool SpawnMatteBlock(UWorld& World, UStaticMesh& Mesh, UMaterialInterface& Material,
    const FVector& Position, const FVector& Scale)
{
    auto* Block = World.SpawnActor<AStaticMeshActor>(Position, FRotator::ZeroRotator);
    if (!Block)
    {
        return false;
    }
    auto& Component = *Block->GetStaticMeshComponent();
    Component.SetMobility(EComponentMobility::Movable);
    Component.SetStaticMesh(&Mesh);
    Component.SetMaterial(0, &Material);
    Component.SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component.SetCanEverAffectNavigation(false);
    Block->SetActorScale3D(Scale);
    return true;
}

enum class ELightingRoomStep : uint8
{
    Setup, Closed, Open, Dash, Flush
};

class FLightingRoomProbe
{
public:
    explicit FLightingRoomProbe(FString InCaptureDirectory) : CaptureDirectory(MoveTemp(InCaptureDirectory)) {}

    bool Tick()
    {
        if (FPlatformTime::Seconds() > Deadline)
        {
            return Finish(false, TEXT("timed out waiting for the fixed room or the capture"));
        }
        UWorld* World = GEngine ? GEngine->GetCurrentPlayWorld() : nullptr;
        if (!World || !World->HasBegunPlay() || World->WorldType != EWorldType::Game)
        {
            return true;
        }
        if (World->GetOutermost()->GetName() != ComparisonMap)
        {
            return Finish(false, TEXT("wrong comparison map"));
        }
        auto* Controller = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
        auto* Hero = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
        auto* Camera = Controller ? Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager) : nullptr;
        FViewport* Viewport = World->GetGameViewport() ? World->GetGameViewport()->Viewport : nullptr;
        TActorIterator<AGirlSaviorRoomConnectionFixtureGate> Gate(World);
        TActorIterator<AGirlSaviorCombatEncounter> Encounter(World);
        if (!Hero || !Camera || !Viewport || !Gate || !Encounter || Encounter->GetHero() != Hero)
        {
            return true;
        }
        const double Now = World->GetTimeSeconds();

        switch (Step)
        {
        case ELightingRoomStep::Setup:
            if (!Prepare(*World, *Controller, *Hero, *Camera, **Gate, **Encounter))
            {
                return Finish(false, TEXT("could not prepare an opaque gate, matte witness and fixed start"));
            }
            if (CaptureDirectory.IsEmpty())
            {
                UE_LOG(LogGirlSaviorLightingRoom, Display, TEXT("STEP 25 LIGHTING ROOM READY map=%s gate=opaque hero=%s"),
                    ComparisonMap, *Hero->GetActorLocation().ToCompactString());
                return false;
            }
            SceneReadyAt = Now + 1.0;
            Step = ELightingRoomStep::Closed;
            return true;
        case ELightingRoomStep::Closed:
            if (Now < SceneReadyAt) { return true; }
            if (Gate->IsOpen() || !Gate->Visual->IsVisible() || !CheckWitness(*Controller, *Hero, **Gate, true))
            {
                return Finish(false, TEXT("closed opaque control geometry or projection failed"));
            }
            ClosedCamera = Camera->GetCameraLocation();
            ClosedRotation = Camera->GetCameraRotation();
            RequestCapture(TEXT("OpaqueClosed.png"));
            Step = ELightingRoomStep::Open;
            return true;
        case ELightingRoomStep::Open:
            if (!CaptureWritten(TEXT("OpaqueClosed.png"))) { return true; }
            if (!bOpenRequested)
            {
                SendKey(*Controller, *Viewport, EKeys::G, IE_Pressed);
                SendKey(*Controller, *Viewport, EKeys::G, IE_Released);
                bOpenRequested = true;
                SceneReadyAt = Now + 1.0;
                return true;
            }
            if (Now < SceneReadyAt) { return true; }
            if (!Gate->IsOpen() || Gate->Visual->IsVisible() || !CheckWitness(*Controller, *Hero, **Gate, false)
                || !Camera->GetCameraLocation().Equals(ClosedCamera, 0.1) || !Camera->GetCameraRotation().Equals(ClosedRotation, 0.01))
            {
                return Finish(false, TEXT("open control geometry, projection or matched camera failed"));
            }
            RequestCapture(TEXT("OpaqueOpen.png"));
            Step = ELightingRoomStep::Dash;
            return true;
        case ELightingRoomStep::Dash:
            return CaptureDash(*World, *Controller, *Hero, *Camera, *Viewport);
        case ELightingRoomStep::Flush:
            if (!CaptureWritten(TEXT("DashFrame000049.png"))) { return true; }
            if (!bCrossedDuringDash)
            {
                return Finish(false, TEXT("mapped dash did not cross the open gate while dashing"));
            }
            return Finish(true, TEXT("opaque gate pair and 50 consecutive dash frames"));
        }
        return false;
    }

private:
    bool Prepare(UWorld& World, AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero,
        AGirlSaviorPlayerCameraManager& Camera, AGirlSaviorRoomConnectionFixtureGate& Gate,
        AGirlSaviorCombatEncounter& Encounter) const
    {
        auto* Matte = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        UStaticMesh* Cube = Gate.Visual->GetStaticMesh();
        if (!Matte || Matte->GetBlendMode() != BLEND_Opaque || !Cube || !Gate.Bounds
            || !FMath::IsNearlyEqual(Gate.Bounds->GetComponentLocation().Y, GateThresholdY, 1.0))
        {
            return false;
        }
        Gate.Visual->ComponentTags.Remove(TEXT("CameraFade"));
        Gate.Visual->SetMaterial(0, Matte);
        Gate.Visual->SetCastShadow(true);
        Gate.SetOpen(false);
        Gate.ClosedMarker->SetHiddenInGame(true);
        for (auto* Enemy : Encounter.GetLivingEnemies())
        {
            Enemy->GetAttackComponent()->StopForEncounter();
            if (auto* AI = Cast<AAIController>(Enemy->GetController()))
            {
                AI->StopMovement();
                AI->SetActorTickEnabled(false);
            }
            Enemy->GetCharacterMovement()->DisableMovement();
            Enemy->SetActorEnableCollision(false);
            Enemy->SetActorHiddenInGame(true);
        }
        const FVector Start(TorchStart.X, TorchStart.Y, Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0);
        Hero.GetCharacterMovement()->StopMovementImmediately();
        if (!Hero.SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics)
            || !SpawnMatteBlock(World, *Cube, *Matte, FarWitnessPosition, FVector(.7, .7, .9))
            || !SpawnMatteBlock(World, *Cube, *Matte, FVector(1570, 680, 45), FVector(.85, .85, .9)))
        {
            return false;
        }
        Camera.RequestFollowSnap();
        if (!CaptureDirectory.IsEmpty())
        {
            Controller.SetAllowBackgroundViewportInputForTest(true);
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
        }
        return true;
    }

    bool CheckWitness(AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero,
        const AGirlSaviorRoomConnectionFixtureGate& Gate, bool bExpectedBlocked) const
    {
        const TInlineComponentArray<UPointLightComponent*> Lights(&Hero);
        for (const auto* Light : Lights)
        {
            if (Light->GetAttachParent() != Hero.GetRootComponent()) { continue; }
            FVector2D Pixel;
            const FVector VisibleWitness = FarWitnessPosition + FVector(0, 0, 45);
            const bool bBlocked = Gate.Crosses(Light->GetComponentLocation(), VisibleWitness);
            const bool bOnScreen = Controller.ProjectWorldLocationToScreen(VisibleWitness, Pixel);
            int32 Width = 0;
            int32 Height = 0;
            Controller.GetViewportSize(Width, Height);
            UE_LOG(LogGirlSaviorLightingRoom, Display,
                TEXT("STEP 25 WITNESS closed=%d blocked=%d radius=%.1f x=%.1f y=%.1f viewport=%dx%d"),
                !Gate.IsOpen(), bBlocked, Light->AttenuationRadius, Pixel.X, Pixel.Y, Width, Height);
            return bBlocked == bExpectedBlocked && bOnScreen && Pixel.X > 10 && Pixel.X < Width - 10
                && Pixel.Y > 10 && Pixel.Y < Height - 10
                && FVector::Dist(Light->GetComponentLocation(), VisibleWitness) < Light->AttenuationRadius;
        }
        return false;
    }

    bool CaptureDash(UWorld& World, AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero,
        AGirlSaviorPlayerCameraManager& Camera, FViewport& Viewport)
    {
        if (!CaptureWritten(TEXT("OpaqueOpen.png")) || FScreenshotRequest::IsScreenshotRequested()) { return true; }
        const double Now = World.GetTimeSeconds();
        if (DashFrame > 0 && !FMath::IsNearlyEqual(Now - PreviousFrameTime, 1.0 / 30.0, 0.001))
        {
            return Finish(false, TEXT("dash capture requires consecutive 30 Hz game frames"));
        }
        if (DashFrame > 0 && !CaptureWritten(*FString::Printf(TEXT("DashFrame%06d.png"), DashFrame - 1)))
        {
            return Finish(false, TEXT("a numbered dash PNG was not written"));
        }
        PreviousFrameTime = Now;
        auto& Movement = *CastChecked<UGirlSaviorCharacterMovementComponent>(Hero.GetCharacterMovement());
        const double HeroY = Hero.GetActorLocation().Y;
        if (PreviousHeroY >= GateThresholdY && HeroY < GateThresholdY && Movement.IsDashing())
        {
            bCrossedDuringDash = true;
            UE_LOG(LogGirlSaviorLightingRoom, Display, TEXT("STEP 25 DASH CROSSED frame=%d t=%.3f from_y=%.1f to_y=%.1f"),
                DashFrame, World.GetTimeSeconds(), PreviousHeroY, HeroY);
        }
        PreviousHeroY = HeroY;
        if (DashFrame >= DashInputFrame - 1 && DashFrame <= DashInputFrame + 2 && !IssueForwardMove(Controller, Camera))
        {
            return Finish(false, TEXT("mapped input was unavailable during dash recording"));
        }
        if (DashFrame == DashInputFrame) { SendKey(Controller, Viewport, EKeys::LeftShift, IE_Pressed); }
        if (DashFrame == DashInputFrame + 1) { SendKey(Controller, Viewport, EKeys::LeftShift, IE_Released); }
        RequestCapture(FString::Printf(TEXT("DashFrame%06d.png"), DashFrame));
        if (++DashFrame == DashFrameCount) { Step = ELightingRoomStep::Flush; }
        return true;
    }

    void RequestCapture(const FString& Name) const
    {
        FScreenshotRequest::RequestScreenshot(CaptureDirectory / Name, true, false);
    }

    bool CaptureWritten(const TCHAR* Name) const
    {
        return IFileManager::Get().FileSize(*(CaptureDirectory / Name)) > 0;
    }

    bool Finish(bool bSuccess, const TCHAR* Reason) const
    {
        UE_LOG(LogGirlSaviorLightingRoom, Display, TEXT("STEP 25 LIGHTING ROOM RESULT %s %s"),
            bSuccess ? TEXT("PASS") : TEXT("FAIL"), Reason);
        if (!CaptureDirectory.IsEmpty())
        {
            FPlatformMisc::RequestExitWithStatus(false, bSuccess ? 0 : 1, TEXT("LightingRoomProbe"));
        }
        return false;
    }

    const FString CaptureDirectory;
    const double Deadline = FPlatformTime::Seconds() + 150.0;
    ELightingRoomStep Step = ELightingRoomStep::Setup;
    FVector ClosedCamera = FVector::ZeroVector;
    FRotator ClosedRotation = FRotator::ZeroRotator;
    double SceneReadyAt = 0.0;
    double PreviousFrameTime = 0.0;
    double PreviousHeroY = TorchStart.Y;
    int32 DashFrame = 0;
    bool bOpenRequested = false;
    bool bCrossedDuringDash = false;
};

const FDelegateHandle LightingRoomStartup = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    if (!FParse::Param(CommandLine, TEXT("GirlSaviorLightingRoom"))) { return; }
    FString UserDirectory;
    FString ProfileText;
    FGuid Profile;
    FParse::Value(CommandLine, TEXT("UserDir="), UserDirectory);
    FString ProjectUserDirectory = FPaths::ProjectUserDir();
    FPaths::NormalizeDirectoryName(UserDirectory);
    FPaths::NormalizeDirectoryName(ProjectUserDirectory);
    if (UserDirectory.IsEmpty() || FPaths::IsRelative(UserDirectory)
        || !FPaths::IsSamePath(UserDirectory, ProjectUserDirectory)
        || !FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), ProfileText)
        || !FGuid::ParseExact(ProfileText, EGuidFormats::Digits, Profile) || !Profile.IsValid())
    {
        UE_LOG(LogGirlSaviorLightingRoom, Error, TEXT("STEP 25 LIGHTING ROOM RESULT FAIL requires an isolated launcher profile"));
        FPlatformMisc::RequestExitWithStatus(false, 1, TEXT("LightingRoomProbe"));
        return;
    }
    FString CaptureDirectory;
    if (FParse::Value(CommandLine, TEXT("GirlSaviorLightingRoomCaptureDir="), CaptureDirectory))
    {
        IFileManager& Files = IFileManager::Get();
        TArray<FString> PriorDashFrames;
        if (!FPaths::IsRelative(CaptureDirectory))
        {
            Files.FindFiles(PriorDashFrames, *(CaptureDirectory / TEXT("DashFrame*.png")), true, false);
        }
        if (CaptureDirectory.IsEmpty() || FPaths::IsRelative(CaptureDirectory) || !Files.DirectoryExists(*CaptureDirectory)
            || Files.FileExists(*(CaptureDirectory / TEXT("OpaqueClosed.png")))
            || Files.FileExists(*(CaptureDirectory / TEXT("OpaqueOpen.png"))) || !PriorDashFrames.IsEmpty())
        {
            UE_LOG(LogGirlSaviorLightingRoom, Error, TEXT("STEP 25 LIGHTING ROOM RESULT FAIL requires a fresh absolute capture directory"));
            FPlatformMisc::RequestExitWithStatus(false, 1, TEXT("LightingRoomProbe"));
            return;
        }
    }
    const auto Probe = MakeShared<FLightingRoomProbe>(MoveTemp(CaptureDirectory));
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
});
}

#endif
