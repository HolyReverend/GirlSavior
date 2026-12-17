#include "Expeditions/Rooms/GirlSaviorPassageProofSubsystem.h"

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Characters/GirlSaviorTorchSettings.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/Rooms/GirlSaviorPassageCrossing.h"
#include "InputAction.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "Widgets/SViewport.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogPassage54, Log, All);

namespace GirlSavior::PassageProof
{
constexpr double RearCm = 4800.;
constexpr double FrontCm = 6000.;
enum class EPhase { Boot, Ready, Sealing, Detached, Mounting, Validating, Opening, Failed };
enum class EFault { None, Missing, Blocked, Stall, Cancel, DelayedNavigation };
using FBlocks = TArray<TWeakObjectPtr<AStaticMeshActor>>;

static FVector At(double Distance, double Height = 0.) { return FVector(-Distance, 0, Height); }

struct FWalk : TSharedFromThis<FWalk>
{
    TWeakObjectPtr<AGirlSaviorCharacter> Hero;
    TWeakObjectPtr<AGirlSaviorCombatDoor> Rear, Front, Midpoint;
    FBlocks Tunnel, Route, Obstruction;
    Passage::FCrossing Crossing;
    EPhase Phase = EPhase::Boot;
    EFault Fault = EFault::None;
    FTimerHandle Completion, CancelledCompletion;
    uint32 Attempt = 0;
    bool bRoute = false, bTargetRoute = false, bRecovery = false, bMounted = false;
    bool bDriven = FParse::Param(FCommandLine::Get(), TEXT("Passage54Walk"));
    bool bFinished = false, bDashed = false, bAstride = false;
    bool bRearDashStarted = false, bRearDashCrossed = false, bOnePathReady = false;
    double Previous = -500., PhaseAge = 0., Age = 0., Hold = 0., PreviousFrameSeconds = 0.;
    int32 Failures = 0, RejectedCallbacks = 0, Leg = 0;
    FVector LastCamera = FVector::ZeroVector;
    FString Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Passage54"));
    TSet<FString> Captured;

    void Finish(bool bPass, const TCHAR* Reason)
    {
        if (bFinished) { return; }
        bFinished = true;
        UE_LOG(LogPassage54, Display, TEXT("PASSAGE54 RESULT %s %s attempt=%u recovered=%d stale=%d leg=%d"),
            bPass ? TEXT("PASS") : TEXT("FAIL"), Reason, Attempt, Failures, RejectedCallbacks, Leg);
        if (bDriven)
        {
            FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1, TEXT("Passage54Walk"));
        }
    }

    void Change(EPhase Next)
    {
        Phase = Next;
        PhaseAge = 0.;
        UE_LOG(LogPassage54, Display, TEXT("attempt=%u phase=%d route=%d target=%d recovery=%d fault=%d t=%.3f"),
            Attempt, int32(Phase), bRoute, bTargetRoute, bRecovery, int32(Fault), Age);
    }

    static void SetCollision(const FBlocks& Blocks, bool bEnable)
    {
        for (auto Block : Blocks)
        {
            if (Block.IsValid())
            {
                Block->GetStaticMeshComponent()->SetCollisionEnabled(
                    bEnable ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
            }
        }
    }

    static void Show(const FBlocks& Blocks, bool bVisible)
    {
        for (auto Block : Blocks)
        {
            if (Block.IsValid()) { Block->SetActorHiddenInGame(!bVisible); }
        }
    }

    bool Bind(UWorld& World, AGirlSaviorCharacter& Pawn)
    {
        for (TActorIterator<AGirlSaviorCombatDoor> It(&World); It; ++It)
        {
            if (It->ActorHasTag(TEXT("Rear"))) { Rear = *It; }
            if (It->ActorHasTag(TEXT("Front"))) { Front = *It; }
            if (It->ActorHasTag(TEXT("Midpoint"))) { Midpoint = *It; }
        }
        for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
        {
            if (It->ActorHasTag(TEXT("Tunnel"))) { Tunnel.Add(*It); }
            if (It->ActorHasTag(TEXT("Route"))) { Route.Add(*It); }
            if (It->ActorHasTag(TEXT("Fault"))) { Obstruction.Add(*It); }
        }
        const auto* Settings = Pawn.TorchSettings.Get();
        if (!Rear.IsValid() || !Front.IsValid() || !Midpoint.IsValid() || Tunnel.Num() != 10
            || Route.Num() != 8 || Obstruction.Num() != 1 || !Settings || !Settings->IsValidForUse()) { return false; }
        Hero = &Pawn;
        // PIE can duplicate navigation tiles from the template before dynamic geometry is registered.
        SetCollision(Tunnel, false);
        SetCollision(Tunnel, true);
        Previous = -Pawn.GetActorLocation().X;
        // The isolated map has no encounter or campaign. Use the combat pawn's authored base Torch.
        auto* Torch = NewObject<UPointLightComponent>(&Pawn, NAME_None, RF_Transient);
        Torch->SetMobility(EComponentMobility::Movable);
        Torch->SetIntensityUnits(ELightUnits::Lumens);
        Torch->SetIntensity(Settings->IntensityLumens);
        Torch->SetAttenuationRadius(Settings->BaseRadiusCm);
        Torch->SetLightColor(Settings->LightColor);
        Torch->SetSourceRadius(Settings->SourceRadiusCm);
        Torch->SetCastShadows(true);
        Torch->SetupAttachment(Pawn.GetRootComponent());
        Torch->SetRelativeLocation(Settings->LocalOffsetCm);
        if (auto* Mesh = Pawn.FindBodyMesh()) { Mesh->SetCastShadow(false); }
        Torch->RegisterComponent();
        IFileManager::Get().MakeDirectory(*Output, true);
        UE_LOG(LogPassage54, Display, TEXT("Bound world=%s pawn=%s torch=%s radius=%.1f driven=%d"),
            *World.GetPathName(), *Pawn.GetPathName(), *Settings->GetName(), Settings->BaseRadiusCm, bDriven);
        return true;
    }

    bool CheckPaths(UWorld& World, double Plane, bool bOpen) const
    {
        auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
        FNavLocation Left, Right;
        const FVector Extent(40, 40, 120);
        if (!Nav || !Nav->ProjectPointToNavigation(At(Plane - 310.), Left, Extent)
            || !Nav->ProjectPointToNavigation(At(Plane + 310.), Right, Extent)) { return false; }
        auto Complete = [&](const FVector& From, const FVector& To)
        {
            const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(&World, From, To);
            return Path && Path->IsValid() && !Path->IsPartial() && Path->PathPoints.Num() >= 2;
        };
        return Complete(Left.Location, Right.Location) == bOpen && Complete(Right.Location, Left.Location) == bOpen;
    }

    bool Supported(UWorld& World, FVector Centre, FName Expected = NAME_None, bool bRequireEmpty = false) const
    {
        Centre.Z = 10.;
        TArray<FHitResult> Hits;
        World.LineTraceMultiByObjectType(Hits, Centre, Centre - FVector(0,0,20),
            FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(PassageFloor), false, Hero.Get()));
        if (bRequireEmpty) { return Hits.IsEmpty(); }
        return Hits.Num() == 1 && Hits[0].ImpactNormal.Z > .99 && FMath::Abs(Hits[0].ImpactPoint.Z) < .1
            && (Expected.IsNone() || Hits[0].GetActor()->ActorHasTag(Expected));
    }

    bool Fits(UWorld& World, double Plane) const
    {
        FCollisionQueryParams Params(SCENE_QUERY_STAT(PassageFit), false, Hero.Get());
        Params.AddIgnoredActor(Rear.Get());
        Params.AddIgnoredActor(Front.Get());
        const auto* Capsule = Hero->GetCapsuleComponent();
        for (double Y : {-110., 0., 110.})
        {
            const FVector Offset(0, Y, 0);
            for (double X : {-400., -120., -2., 2., 120., 400.})
            {
                const FName Owner = Plane + X < RearCm ? (bTargetRoute ? TEXT("Prior.Floor") : TEXT("B.Floor"))
                    : Plane + X > FrontCm ? TEXT("Next.Floor") : TEXT("Gateway.Floor");
                if (!Supported(World, At(Plane + X) + Offset, Owner)) { return false; }
            }
            if (World.SweepTestByChannel(At(Plane - 400., 90.) + Offset, At(Plane + 400., 90.) + Offset,
                FQuat::Identity, ECC_Pawn, Capsule->GetCollisionShape(), Params)) { return false; }
        }
        return true;
    }

    void CompleteMount(uint32 Token)
    {
        if (Token != Attempt || Phase != EPhase::Mounting)
        {
            ++RejectedCallbacks;
            UE_LOG(LogPassage54, Display, TEXT("Discarded callback token=%u active=%u"), Token, Attempt);
            return;
        }
        if (Fault != EFault::Missing)
        {
            SetCollision(bTargetRoute ? Route : Tunnel, true);
            bMounted = true;
        }
        SetCollision(Obstruction, Fault == EFault::Blocked);
        Change(EPhase::Validating);
    }

    void Recover(EFault Cause, const TCHAR* Reason)
    {
        if (bRecovery || Attempt == 0 || (bDriven && (Cause != Fault || Cause == EFault::None)))
        {
            Finish(false, Reason);
            return;
        }
        UE_LOG(LogPassage54, Display, TEXT("Rejected attempt=%u reason=%s"), Attempt, Reason);
        ++Failures;
        ++Attempt;
        bRecovery = true;
        Fault = EFault::None;
        bTargetRoute = bRoute;
        Rear->SetOpen(false);
        Front->SetOpen(false);
        SetCollision(Obstruction, false);
        SetCollision(Tunnel, false);
        SetCollision(Route, false);
        bMounted = false;
        Change(EPhase::Detached);
    }

    void Advance(UWorld& World, double Distance)
    {
        if (Phase == EPhase::Ready)
        {
            if (!Crossing.Observe(Previous - RearCm, Distance - RearCm, Hero->GetCapsuleComponent()->GetScaledCapsuleRadius(),
                Rear->Bounds->GetScaledBoxExtent().X)) { return; }
            if (Distance >= FrontCm - 60.) { Finish(false, TEXT("Skipped gateway")); return; }
            ++Attempt;
            bRecovery = false;
            bTargetRoute = !bRoute;
            Fault = bDriven && !bRoute && Failures <= 4 ? EFault(Failures + 1) : EFault::None;
            Rear->SetOpen(false);
            Front->SetOpen(false);
            Change(EPhase::Sealing);
            return;
        }
        if (PhaseAge > 8.) { Recover(EFault::None, TEXT("Watchdog")); return; }
        if (Phase == EPhase::Boot || Phase == EPhase::Sealing)
        {
            if (!CheckPaths(World, RearCm, false) || (bRoute && !CheckPaths(World, FrontCm, false))) { return; }
            UE_LOG(LogPassage54, Display, TEXT("Sealed both directions attempt=%u"), Attempt);
            if (Phase == EPhase::Boot)
            {
                bMounted = true;
                Change(EPhase::Validating);
                return;
            }
            SetCollision(bRoute ? Route : Tunnel, false);
            bMounted = false;
            Change(EPhase::Detached);
            return;
        }
        if (Phase == EPhase::Detached)
        {
            if (!Supported(World, At(RearCm - 310.), NAME_None, true)
                || !Supported(World, At(FrontCm + 310.), NAME_None, true)) { return; }
            Change(EPhase::Mounting);
            const uint32 Token = Attempt;
            if (Fault != EFault::Stall)
            {
                World.GetTimerManager().SetTimer(Fault == EFault::Cancel ? CancelledCompletion : Completion, FTimerDelegate::CreateSP(AsShared(), &FWalk::CompleteMount, Token),
                    Fault == EFault::Cancel ? .05f : .025f, false);
            }
            if (Fault == EFault::Cancel) { Recover(EFault::Cancel, TEXT("Cancelled after detach")); }
            return;
        }
        if (Phase == EPhase::Mounting)
        {
            if (PhaseAge > .75) { Recover(EFault::Stall, TEXT("Stalled callback")); }
            return;
        }
        if (Phase == EPhase::Validating)
        {
            if (!bMounted || !Fits(World, RearCm) || (bTargetRoute && !Fits(World, FrontCm)))
            {
                Recover(bMounted ? EFault::Blocked : EFault::Missing, bMounted ? TEXT("Obstructed socket") : TEXT("Missing room"));
                return;
            }
            if (!CheckPaths(World, RearCm, false) || (bTargetRoute && !CheckPaths(World, FrontCm, false))
                || (!bTargetRoute && !CheckPaths(World, 2400., Midpoint->IsOpen()))) { return; }
            // Keep the solid panels in place while Recast rebuilds the open paths.
            Rear->FindComponentByClass<UGirlSaviorDoorNavModifier>()->SetNavigationRelevancy(false);
            if (bTargetRoute && Fault != EFault::DelayedNavigation)
            {
                Front->FindComponentByClass<UGirlSaviorDoorNavModifier>()->SetNavigationRelevancy(false);
            }
            Change(EPhase::Opening);
            return;
        }
        if (Phase == EPhase::Opening && Fault == EFault::DelayedNavigation && !bOnePathReady)
        {
            if (PhaseAge < .8 || !CheckPaths(World, RearCm, true) || !CheckPaths(World, FrontCm, false)) { return; }
            bOnePathReady = true;
            UE_LOG(LogPassage54, Display, TEXT("Asymmetric nav ready, both door guards held"));
            Front->FindComponentByClass<UGirlSaviorDoorNavModifier>()->SetNavigationRelevancy(false);
            return;
        }
        if (Phase == EPhase::Opening && CheckPaths(World, RearCm, true) && (!bTargetRoute || CheckPaths(World, FrontCm, true)))
        {
            Show(Tunnel, !bTargetRoute);
            Show(Route, bTargetRoute);
            Rear->SetOpen(true);
            Front->SetOpen(bTargetRoute);
            bRoute = bTargetRoute;
            UE_LOG(LogPassage54, Display, TEXT("Ready both directions attempt=%u route=%d recovery=%d"), Attempt, bRoute, bRecovery);
            Change(EPhase::Ready);
        }
    }

    void Capture(UWorld& World, const FString& Label)
    {
        if (Captured.Contains(Label) || FScreenshotRequest::IsScreenshotRequested()) { return; }
        Captured.Add(Label);
        const FString File = Output / (Label + TEXT(".png"));
#if WITH_EDITOR
        if (World.WorldType == EWorldType::PIE)
        {
            const auto View = World.GetGameViewport()->GetGameViewportWidget();
            TArray<FColor> Pixels;
            FIntVector Size = FIntVector::ZeroValue;
            if (!View || !FSlateApplication::Get().TakeScreenshot(View.ToSharedRef(), Pixels, Size)
                || Size.X <= 0 || Size.Y <= 0 || Pixels.Num() != Size.X * Size.Y)
            {
                Finish(false, TEXT("PIE viewport"));
                return;
            }
            for (auto& Pixel : Pixels) { Pixel.A = 255; }
            TArray64<uint8> Encoded;
            FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Encoded);
            if (Encoded.IsEmpty() || !FFileHelper::SaveArrayToFile(Encoded, *File)) { Finish(false, TEXT("Capture")); }
            return;
        }
#endif
        FScreenshotRequest::RequestScreenshot(File, true, false);
    }

    void Drive(UWorld& World, AGirlSaviorPlayerController& Controller, double D, double Delta)
    {
        Controller.SetAllowBackgroundViewportInputForTest(true);
        if (!Controller.CanUseGameplayInput()) { UWidgetBlueprintLibrary::SetFocusToGameViewport(); return; }
        if (Age < 1. || Phase == EPhase::Boot || (Attempt == 0 && Phase != EPhase::Ready)) { return; }
        auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement());
        if (Leg == 0 && D > 2250. && !bDashed)
        {
            bDashed = Movement->TryStartDash(At(1.));
            if (!bDashed) { Finish(false, TEXT("Dash admission")); return; }
        }
        double Direction = 1.;
        switch (Leg)
        {
        case 0:
            if (D > -350.) { Capture(World, TEXT("01Camp")); }
            if (D > 1940.) { Capture(World, TEXT("02Midpoint")); }
            if (D > 2800.) { Leg = 1; }
            break;
        case 1:
            Direction = -1.;
            if (D < 2200.) { Leg = 2; }
            break;
        case 2:
            if (D > 4320.) { Capture(World, TEXT("03Approach")); }
            if (D > RearCm - 19.)
            {
                Direction = 0.;
                Hold += Delta;
                if (Hold > .32)
                {
                    bAstride = FMath::Abs(D - RearCm) < 34. && Attempt == 0 && Rear->IsOpen();
                    if (!bAstride) { Finish(false, TEXT("Astride")); return; }
                    Capture(World, TEXT("04Astride"));
                    Leg = 3;
                }
            }
            break;
        case 3:
            Direction = -1.;
            if (D < 4600.) { Leg = 4; }
            break;
        case 4:
            if (!bRearDashStarted && D > 4660.)
            {
                bRearDashStarted = Movement->TryStartDash(At(1.));
                if (!bRearDashStarted) { Finish(false, TEXT("Rear dash admission")); return; }
            }
            if (Previous <= RearCm && D > RearCm && Movement->IsDashing())
            {
                bRearDashCrossed = true;
                UE_LOG(LogPassage54, Display, TEXT("Dash plane from=%.1f to=%.1f"), Previous, D);
            }
            if (Attempt > 0 && Phase != EPhase::Ready)
            {
                Direction = -1.;
                if (Fault == EFault::Stall && PhaseAge > .25) { Capture(World, TEXT("05Blocked")); }
                if (Fault == EFault::DelayedNavigation && PhaseAge > .35) { Capture(World, TEXT("06Waiting")); }
            }
            else if (bRoute) { Leg = 6; }
            else if (bRecovery && D > RearCm) { Leg = 5; }
            break;
        case 5:
            Direction = -1.;
            if (D < 4550.) { Leg = 4; bRecovery = false; }
            break;
        case 6:
            if (D > 5350.) { Capture(World, TEXT("07Open")); }
            if (D > 6440.) { Capture(World, TEXT("08Next")); Leg = 7; }
            break;
        case 7:
            Direction = -1.;
            if (D < 4250.) { Capture(World, TEXT("09Prior")); Leg = 8; }
            break;
        case 8:
            if (Attempt >= 10 && Phase == EPhase::Ready && !bRoute) { Leg = 9; }
            break;
        case 9:
            Direction = -1.;
            if (D < 4410.) { Capture(World, TEXT("10Back")); }
            if (D < -300.)
            {
                Finish(Attempt == 10 && Failures == 4 && RejectedCallbacks == 1 && bDashed && bAstride
                    && bRearDashCrossed && bOnePathReady && !bRoute,
                    TEXT("Returned to Camp"));
                return;
            }
            break;
        }

        const auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller.PlayerCameraManager);
        auto* Input = Cast<UEnhancedPlayerInput>(Controller.PlayerInput);
        const auto* Move = FindObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
        if (!Camera || !Input || !Move) { Finish(false, TEXT("Input binding")); return; }
        const FVector2D Intent(FVector::DotProduct(At(Direction), Camera->ToWorldMoveIntent(FVector2D(1,0))),
            FVector::DotProduct(At(Direction), Camera->ToWorldMoveIntent(FVector2D(0,1))));
        Input->InjectInputForAction(Move, FInputActionValue(Intent));
    }

    void Tick(UWorld& World, float Delta)
    {
        if (bFinished || World.bIsTearingDown) { return; }
        Age += Delta;
        PhaseAge += Delta;
        if (bDriven && Age > 75.) { Finish(false, TEXT("Walk timeout")); return; }
        auto* Controller = Cast<AGirlSaviorPlayerController>(World.GetFirstPlayerController());
        auto* Pawn = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
        if (Hero.IsExplicitlyNull())
        {
            if (!Pawn || !Controller->PlayerCameraManager) { return; }
            if (!Bind(World, *Pawn)) { Finish(false, TEXT("Map bindings")); return; }
        }
        if (!Pawn || Hero.Get() != Pawn || !Controller->PlayerCameraManager || !Rear.IsValid()
            || !Front.IsValid() || !Midpoint.IsValid()) { Finish(false, TEXT("Lost identity")); return; }
        const FVector Position = Pawn->GetActorLocation();
        const double D = -Position.X;
        const FVector Camera = Controller->PlayerCameraManager->GetCameraLocation();
        const bool bFloor = Supported(World, Position);
        if (bDriven)
        {
            UE_LOG(LogPassage54, Display, TEXT("Sample world=%u pawn=%u attempt=%u leg=%d dt=%.5f d=%.2f z=%.2f floor=%d rear=%d front=%d camera=%.2f,%.2f,%.2f"),
                World.GetUniqueID(), Pawn->GetUniqueID(), Attempt, Leg, Delta, D, Position.Z, bFloor,
                Rear->IsOpen(), Front->IsOpen(), Camera.X, Camera.Y, Camera.Z);
        }
        if (!bFloor || FMath::Abs(Position.Z - 90.) > 5. || FMath::Abs(D - Previous) > 1600. * Delta + 3.
            // The camera cache observed by the subsystem trails character movement by one frame.
            || (Age > 1. && FVector::Dist(Camera, LastCamera) > 2400. * PreviousFrameSeconds + 20.))
        {
            Finish(false, TEXT("Continuity")); return;
        }
        LastCamera = Camera;
        PreviousFrameSeconds = Delta;
        if (!bRoute && Phase == EPhase::Ready)
        {
            if (D > 2455. && Previous <= 2455.) { Midpoint->SetOpen(false); }
            if (D < 3200. && D < Previous && !Midpoint->IsOpen()) { Midpoint->SetOpen(true); }
        }
        Advance(World, D);
        for (const auto* Gate : {Rear.Get(), Front.Get(), Midpoint.Get()})
        {
            const FVector Side = Gate->GetActorLocation() + FVector(310, 0, 0);
            const FVector Other = Gate->GetActorLocation() - FVector(310, 0, 0);
            // Same immediate segment veto as GirlSaviorWaveSpatial::IsSegmentOpen while navigation catches up.
            if (Gate->Crosses(Side, Other, 34.f) == Gate->IsOpen() || Gate->Crosses(Other, Side, 34.f) == Gate->IsOpen()
                || Gate->Bounds->IsCollisionEnabled() == Gate->IsOpen())
            {
                Finish(false, TEXT("Door guard mismatch"));
                return;
            }
        }
        if (bDriven && !bFinished) { Drive(World, *Controller, D, Delta); }
        Previous = D;
    }
};
}
#endif

bool UGirlSaviorPassageProofSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    const auto* World = Cast<UWorld>(Outer);
    return World && World->IsGameWorld() && World->GetName().EndsWith(TEXT("SeamlessPassageProof"))
        && Super::ShouldCreateSubsystem(Outer);
#else
    return false;
#endif
}

void UGirlSaviorPassageProofSubsystem::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    Walk = MakeShared<GirlSavior::PassageProof::FWalk>();
#endif
}

void UGirlSaviorPassageProofSubsystem::OnWorldEndPlay(UWorld& World)
{
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (Walk)
    {
        World.GetTimerManager().ClearTimer(Walk->Completion);
        World.GetTimerManager().ClearTimer(Walk->CancelledCompletion);
        Walk.Reset();
    }
#endif
    Super::OnWorldEndPlay(World);
}

void UGirlSaviorPassageProofSubsystem::Tick(float DeltaSeconds)
{
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (Walk) { Walk->Tick(GetWorldRef(), DeltaSeconds); }
#endif
}

TStatId UGirlSaviorPassageProofSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UGirlSaviorPassageProofSubsystem, STATGROUP_Tickables);
}
