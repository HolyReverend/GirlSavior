#include "Expeditions/Passages/GirlSaviorLiveWalkProbe.h"

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/GirlSaviorExpeditionTransitionSubsystem.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Components/BoxComponent.h"
#include "HAL/FileManager.h"
#include "InputAction.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "Widgets/SViewport.h"
#include "Slate/SceneViewport.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogPassage57, Log, All);

namespace GirlSavior::LivePassageWalk
{
struct FWalk
{
    enum class ELeg { Out, Back, AtWard, ClaimCache, CrossCacheOpening, Complete, ClaimShared, VerifyGate };
    enum class EDoorStep { Enter, ReturnToCamp, PartialBackstep, Done };
    const bool bCheckObjective = FParse::Param(FCommandLine::Get(), TEXT("Passage57Objective"));
    ELeg Leg = ELeg::Out;
    const bool bCold = FParse::Param(FCommandLine::Get(), TEXT("Passage57Cold"));
    const bool bCache = FParse::Param(FCommandLine::Get(), TEXT("Passage57Cache"));
    const bool bReverse = FParse::Param(FCommandLine::Get(), TEXT("Passage57Reverse"));
    const bool bOscillate = FParse::Param(FCommandLine::Get(), TEXT("Passage58Oscillate"));
    EDoorStep DoorStep = EDoorStep::Enter;
    const bool bMax = FParse::Param(FCommandLine::Get(), TEXT("Passage57Max"));
    const bool bRescue = FParse::Param(FCommandLine::Get(), TEXT("Passage57Rescue"));
    const FString Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()
        / (bCold ? TEXT("Passage57Cold") : TEXT("Passage57")));
    FString Fault;
    FString CheckpointWitness;
    TWeakObjectPtr<AGirlSaviorCharacter> Hero;
    TWeakObjectPtr<AGirlSaviorCampPlayerController> Player;
    TWeakObjectPtr<APlayerCameraManager> Camera;
    TSet<FString> Captured;
    FGuid CampaignId;
    int64 CampaignGeneration = 0;
    FVector Previous = FVector::ZeroVector;
    double Age = 0.;
    double NextSampleAt = 0.;
    double StartedAt = FPlatformTime::Seconds();
    double ReadyAt = 0.;
    double WardAt = 0.;
    double CompleteAt = 0.;
    int32 TripsDone = 0;
    bool bFinished = false;
    bool bDashPressed = false;
    bool bDashObserved = false;
    bool bDashReleased = false;
    bool bFailureObserved = false;
    double FailureAt = 0.;
    TWeakObjectPtr<AGirlSaviorExpeditionRoute> CacheRoute;
    FGuid CacheRun;
    FName CacheId;
    FName NextRoomId;
    FName NextConnectionId;
    FVector NextRoomEntry = FVector::ZeroVector;
    TMap<FName, int32> WarehouseBeforeCache;

    FWalk()
    {
        FParse::Value(FCommandLine::Get(), TEXT("Passage57Fault="), Fault);
    }

    bool ExpectsRollback() const
    {
        return Fault == TEXT("Missing") || Fault == TEXT("Nav") || Fault == TEXT("Write");
    }

    void Finish(bool bPass, const TCHAR* Reason)
    {
        if (bFinished) { return; }
        bFinished = true;
        UE_LOG(LogPassage57, Display, TEXT("PASSAGE57 RESULT %s %s cold=%d fault=%s trips=%d dash=%d generation=%lld wall=%.2fs"),
            bPass ? TEXT("PASS") : TEXT("FAIL"), Reason, bCold, *Fault, TripsDone,
            bDashObserved, CampaignGeneration, FPlatformTime::Seconds() - StartedAt);
        FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1, TEXT("Passage57Walk"));
    }
    void SendKey(AGirlSaviorCampPlayerController& Controller, const FKey& Key, EInputEvent Event) const
    {
        auto* Client = Controller.GetWorld()->GetGameViewport();
        Controller.InputKey(FInputKeyEventArgs(Client ? Client->Viewport : nullptr, INPUTDEVICEID_NONE,
            Key, Event, FPlatformTime::Cycles64()));
    }

    void Capture(UWorld& World, const FString& Label)
    {
        if (Captured.Contains(Label) || FScreenshotRequest::IsScreenshotRequested()) { return; }
        if (!FApp::CanEverRender()) { return; }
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


    bool ObserveCheckpoint(const UGirlSaviorCampaignSaveSubsystem& Save)
    {
        const auto* State = Save.GetCommittedCampaignState();
        const auto* Point = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
        if (!Point || !Point->RunId.IsValid() || Point->Marker.MarkerId.IsNone()
            || !Point->Route.IsRuntimeGenerated()) { return false; }
        const auto& Visit = State->Visits.Active;
        if (bOscillate && (State->Visits.Receipts.Num() != 1 || !State->Visits.ReceiptPageHashes.IsEmpty()
            || !State->Visits.Suspended.IsEmpty() || !State->ExpeditionReceipts.IsEmpty()))
        {
            return false;
        }
        const auto* Begin = State->Visits.FindReceipt(Point->RunId, 1, EGirlSaviorVisitEvent::Begin);
        if (!Begin || Visit.RunId != Point->RunId || Visit.Number != 1
            || Begin->OperationId != Point->OperationId || Begin->Generation != Save.GetGeneration())
        {
            return false;
        }
        if (!bRescue && (Point->MissionId != FName(TEXT("ResourceGathering.Weapon"))
            || Point->Objective.Kind != EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches
            || Point->Objective.CurrentCount != 0 || Point->Objective.TargetCount != 2 || Point->Objective.bCompleted))
        {
            return false;
        }
        const FString Digest = Visits::CheckpointDigest(*Point);
        const int32 RoomCount = Point->Route.Runtime.RoomBindings.Num();
        if (Digest.IsEmpty() || (bRescue && RoomCount != 50) || (!bRescue && bMax && RoomCount != 33)) { return false; }
        CheckpointWitness = FString::Printf(TEXT("campaign=%s generation=%lld run=%s visit=%d room=%s marker=%s objective=%d/%d rooms=%d primary=%d alternate=%d spurs=%d digest=%s"),
            *Save.GetCampaignId().ToString(), Save.GetGeneration(), *Visit.RunId.ToString(), Visit.Number,
            *Point->Marker.RoomId.ToString(), *Point->Marker.MarkerId.ToString(), Point->Objective.CurrentCount,
            Point->Objective.TargetCount, RoomCount, Point->Route.Runtime.PrimaryPath.Num(),
            Point->Route.Runtime.AlternatePath.Num(), Point->Route.Runtime.Spurs.Num(), *Digest);
        const FString WitnessFile = FPaths::ProjectSavedDir() / TEXT("Passage57/Checkpoint.txt");
        UE_LOG(LogPassage57, Display, TEXT("Checkpoint %s"), *CheckpointWitness);
        if (!bCold) { return FFileHelper::SaveStringToFile(CheckpointWitness, *WitnessFile); }

        FString Original;
        return FFileHelper::LoadFileToString(Original, *WitnessFile) && Original == CheckpointWitness;
    }

    void TickDoorOscillation(double PositionX, const UGirlSaviorExpeditionTransitionSubsystem& Transition,
        const UGirlSaviorCampaignSaveSubsystem& Save, FVector& Direction)
    {
        const auto* State = Save.GetCommittedCampaignState();
        const int32 Requests = Transition.GetRequestCount();
        const int32 Returns = Transition.GetReturnCount();
        if (!State || State->GetActiveExpeditionCheckpoint() || State->Visits.Active.RunId.IsValid()
            || !State->Visits.Receipts.IsEmpty() || !State->Visits.ReceiptPageHashes.IsEmpty()
            || !State->Visits.Suspended.IsEmpty() || !State->ExpeditionReceipts.IsEmpty()
            || Save.GetGeneration() != CampaignGeneration || Requests > TripsDone + 1
            || Returns < TripsDone || Returns > TripsDone + 1)
        {
            Finish(false, TEXT("Door oscillation changed history or duplicated a transition"));
            return;
        }

        if (DoorStep == EDoorStep::ReturnToCamp)
        {
            Direction = -FVector::ForwardVector;
            if (PositionX > 980.) { return; }
            if (Returns != TripsDone + 1 || Requests != Returns || !Transition.IsCampReady())
            {
                Finish(false, TEXT("Door oscillation did not return inside the Camp approach"));
                return;
            }
            ++TripsDone;
            UE_LOG(LogPassage57, Display, TEXT("Door oscillation returned x=%.1f requests=%d returns=%d generation=%lld"),
                PositionX, Requests, Returns, CampaignGeneration);
            DoorStep = EDoorStep::Enter;
            Direction = FVector::ForwardVector;
            return;
        }

        if (Returns != TripsDone)
        {
            Finish(false, TEXT("Door oscillation returned during an incomplete crossing"));
            return;
        }
        if (DoorStep == EDoorStep::PartialBackstep)
        {
            Direction = -FVector::ForwardVector;
            if (PositionX > 1300.) { return; }
            if (Requests != 3 || Returns != 2)
            {
                Finish(false, TEXT("Partial doorway backstep lost the third request"));
                return;
            }
            UE_LOG(LogPassage57, Display, TEXT("Door oscillation partial backstep x=%.1f requests=%d returns=%d"),
                PositionX, Requests, Returns);
            DoorStep = EDoorStep::Done;
            Direction = FVector::ForwardVector;
            return;
        }

        Direction = FVector::ForwardVector;
        if (PositionX < (TripsDone < 2 ? 1350. : 1500.)) { return; }
        if (Requests != TripsDone + 1)
        {
            Finish(false, TEXT("Door oscillation crossing did not request admission"));
            return;
        }
        UE_LOG(LogPassage57, Display, TEXT("Door oscillation entered x=%.1f requests=%d returns=%d"),
            PositionX, Requests, Returns);
        DoorStep = TripsDone < 2 ? EDoorStep::ReturnToCamp : EDoorStep::PartialBackstep;
        Direction = -FVector::ForwardVector;
    }

    bool StageCacheWitnessPawn(AGirlSaviorCharacter& Pawn, FVector Destination)
    {
        Destination.Z = Pawn.GetActorLocation().Z;
        Pawn.GetCharacterMovement()->StopMovementImmediately();
        if (!Pawn.SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics)) { return false; }
        Previous = Pawn.GetActorLocation();
        UE_LOG(LogPassage57, Display, TEXT("Cache witness repositioned after initial admission to %s"), *Previous.ToCompactString());
        return true;
    }

    void TickCacheWitness(AGirlSaviorCharacter& Pawn, UGirlSaviorCampaignSaveSubsystem& Save, FVector& Direction)
    {
        if (FScreenshotRequest::IsScreenshotRequested()) { return; }
        auto* Route = CacheRoute.Get();
        const auto* State = Save.GetCommittedCampaignState();
        const auto* Point = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
        if (!Route || !Point || Point->RunId != CacheRun) { Finish(false, TEXT("Cache visit identity lost")); return; }
        if (Leg == ELeg::ClaimCache)
        {
            if (Pawn.GetActorLocation().X < 8000.)
            {
                Direction = FVector::ForwardVector;
                return;
            }
            if (!Route->GetBoundEncounter() || Route->GetBoundEncounter()->GetRunState() != EGirlSaviorRunState::Active)
            {
                Finish(false, TEXT("Leaving ward did not start combat")); return;
            }
            const auto& Bindings = Route->FixedResourceGatheringRoute;
            const auto* Layout = Bindings.Layout.Get();
            const auto& Primary = Point->Route.Runtime.PrimaryPath;
            const int32 HubIndex = Primary.Find(Bindings.EarlyHubRoomId);
            if (!Layout || HubIndex == INDEX_NONE || !Primary.IsValidIndex(HubIndex + 1))
            {
                Finish(false, TEXT("Cache hub has no onward primary room")); return;
            }
            NextRoomId = Primary[HubIndex + 1];
            const FName HubId = Bindings.EarlyHubRoomId;
            const auto* Opening = Layout->Connections.FindByPredicate([HubId, this](const auto& Connection)
            {
                return (Connection.First.RoomInstanceId == HubId && Connection.Second.RoomInstanceId == NextRoomId)
                    || (Connection.Second.RoomInstanceId == HubId && Connection.First.RoomInstanceId == NextRoomId);
            });
            if (!Opening || Opening->InsertKind != EGirlSaviorRoomInsert::Arch)
            {
                Finish(false, TEXT("No open arch from early cache hub")); return;
            }
            NextConnectionId = Opening->ConnectionId;
            const auto OpeningPosition = [Layout](const auto& Ref, FVector& Position)
            {
                const auto* Module = Layout->Rooms.FindByPredicate([&Ref](const auto& Room)
                    { return Room && Room->RoomInstanceId == Ref.RoomInstanceId; });
                if (!Module) { return false; }
                const auto* Socket = (*Module)->Openings.FindByPredicate([&Ref](const auto& Candidate)
                    { return Candidate.OpeningId == Ref.OpeningId; });
                if (!Socket) { return false; }
                Position = (*Module)->GetActorTransform().TransformPosition(Socket->EntryTransformLocal.GetLocation());
                return true;
            };
            const bool bFirstIsHub = Opening->First.RoomInstanceId == HubId;
            FVector HubEntry;
            const auto* Cache = Route->LootCaches.FindByPredicate([this](const auto& Candidate)
                { return Candidate && Candidate->CacheId == CacheId; });
            FText Error;
            if (!OpeningPosition(bFirstIsHub ? Opening->First : Opening->Second, HubEntry)
                || !OpeningPosition(bFirstIsHub ? Opening->Second : Opening->First, NextRoomEntry)
                || !Cache || !(*Cache)->InteractionVolume
                || !StageCacheWitnessPawn(Pawn, (*Cache)->InteractionVolume->GetComponentLocation())
                || !(*Cache)->IsPawnInReach(Pawn) || !Route->TryInteract(Pawn, Error)
                || Route->DescribeObjective().CurrentCount != 1
                || !StageCacheWitnessPawn(Pawn, HubEntry))
            {
                UE_LOG(LogPassage57, Error, TEXT("Cache interaction or arch staging: %s"), *Error.ToString());
                Finish(false, TEXT("Early cache interaction or arch staging failed")); return;
            }
            Route->ResetCheckpointArrival(Pawn.GetActorLocation());
            NextRoomEntry += (NextRoomEntry - HubEntry).GetSafeNormal2D() * 175.;
            Leg = ELeg::CrossCacheOpening;
        }
        if (Point->Objective.CurrentCount == 1)
        {
            const auto* Opened = Point->Loot.Caches.Find(CacheId);
            FGirlSaviorVisitReceipt Deposit;
            if (!Opened || !Opened->bOpened || Opened->ResolvedAwards.IsEmpty()
                || Point->Objective.TargetCount != 2 || Point->Objective.bCompleted
                || Point->Marker.RoomId != NextRoomId || Point->Marker.ConnectionId != NextConnectionId
                || Point->Marker.MarkerId.IsNone() || Point->Trigger != EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry
                || Save.GetGeneration() != CampaignGeneration + 1
                || !State->Warehouse.OrderIndependentCompareEqual(WarehouseBeforeCache)
                || !State->Visits.DescribeDeposit(*Point, NAME_None, Deposit) || !Deposit.PaidCaches.Contains(CacheId))
            {
                Finish(false, TEXT("Cache checkpoint marker or deposit provenance mismatch")); return;
            }
            UE_LOG(LogPassage57, Display, TEXT("Cache checkpoint run=%s generation=%lld marker=%s connection=%s room=%s cache=%s eligibleCredits=%d progress=1/2"),
                *CacheRun.ToString(), Save.GetGeneration(), *Point->Marker.MarkerId.ToString(),
                *NextConnectionId.ToString(), *NextRoomId.ToString(), *CacheId.ToString(), Deposit.Credits.Num());
            CampaignGeneration = Save.GetGeneration();
            Capture(*Pawn.GetWorld(), TEXT("07CacheCheckpoint"));
            Leg = bCheckObjective ? ELeg::ClaimShared : ELeg::Complete;
            CompleteAt = FPlatformTime::Seconds();
            return;
        }
        const FVector ToOpening = NextRoomEntry - Pawn.GetActorLocation();
        if (ToOpening.SizeSquared2D() > FMath::Square(40.)) { Direction = ToOpening.GetSafeNormal2D(); }
    }

    void VerifyObjective(AGirlSaviorCharacter& Pawn, UGirlSaviorCampaignSaveSubsystem& Save)
    {
        if (FScreenshotRequest::IsScreenshotRequested()) return;
        auto* Route = CacheRoute.Get();
        const auto* State = Save.GetCommittedCampaignState();
        const auto* Point = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
        auto* Gate = Route ? Route->GeneratedObjectiveGate.Get() : nullptr;
        if (!Gate || !Point || Point->RunId != CacheRun || FPlatformTime::Seconds() - CompleteAt > 10.)
        {
            Finish(false, TEXT("Objective activation or gate readback timed out")); return;
        }
        const FVector Floor = Gate->GetActorLocation() - FVector(0.,0.,150.);
        const FVector Half = Gate->GetActorForwardVector() * 350.;
        const auto Reaches = [&](double Sign)
        {
            const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(&Pawn,
                Floor + Half * Sign, Floor - Half * Sign);
            return Path && Path->IsValid() && !Path->IsPartial() && Path->PathPoints.Num() >= 2;
        };
        if (Leg == ELeg::ClaimShared)
        {
            if (Gate->IsOpen() || Reaches(1.) || Reaches(-1.))
            {
                Finish(false, TEXT("Objective gate admitted early traversal")); return;
            }
            const auto* Cache = Route->LootCaches.FindByPredicate([Point](const auto& Item)
                { return Item && Item->CacheId == Point->ResourceGatheringSharedTargetCacheId; });
            FText Error;
            if (!Cache || !(*Cache)->InteractionVolume
                || !StageCacheWitnessPawn(Pawn, (*Cache)->InteractionVolume->GetComponentLocation())
                || !Route->TryInteract(Pawn, Error))
            {
                UE_LOG(LogPassage57, Error, TEXT("Second interaction rejected %s"), *Error.ToString());
                Finish(false, TEXT("Shared cache unavailable")); return;
            }
            Leg = ELeg::VerifyGate;
            return;
        }
        if (!Point->Objective.bCompleted || !Gate->IsOpen() || !Reaches(1.) || !Reaches(-1.)) return;
        if (Point->Objective.CurrentCount != 2 || Save.GetGeneration() != CampaignGeneration + 1
            || !State->Warehouse.OrderIndependentCompareEqual(WarehouseBeforeCache))
        {
            Finish(false, TEXT("Unexpected reward or generation at objective")); return;
        }
        UE_LOG(LogPassage57, Display, TEXT("Objective verified 2/2 gate closed then open nav=both warehouse=unchanged"));
        CampaignGeneration = Save.GetGeneration();
        Capture(*Pawn.GetWorld(), TEXT("08Objective"));
        Leg = ELeg::Complete;
        CompleteAt = FPlatformTime::Seconds();
    }

    void Tick(UWorld& World, float Delta)
    {
        if (bFinished || World.bIsTearingDown) { return; }
        Age += Delta;
        const double Now = FPlatformTime::Seconds();
        if (Now - StartedAt > 150.) { Finish(false, TEXT("Walk timeout")); return; }
        auto* Controller = Cast<AGirlSaviorCampPlayerController>(World.GetFirstPlayerController());
        auto* Pawn = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
        auto* Transition = World.GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
        auto* Profile = UGameInstance::GetSubsystem<UGirlSaviorWeaponProfileSubsystem>(World.GetGameInstance());
        auto* Save = Profile ? Profile->GetCampaignSave() : nullptr;
        if (Hero.IsExplicitlyNull())
        {
            if (!Pawn || !Controller->PlayerCameraManager || !Transition || (!bCold && !Transition->IsCampReady())
                || !Save || !Save->GetCampaignId().IsValid() || Age < 1.) { return; }
#if WITH_EDITOR
            if (World.WorldType == EWorldType::PIE)
            {
                if (auto* Scene = World.GetGameViewport()->GetGameViewport()) { Scene->SetFixedViewportSize(1280, 720); }
            }
#endif
            Hero = Pawn;
            Player = Controller;
            Camera = Controller->PlayerCameraManager;
            Controller->SetAllowBackgroundViewportInputForTest(true);
            Previous = Pawn->GetActorLocation();
            CampaignId = Save->GetCampaignId();
            CampaignGeneration = Save->GetGeneration();
            IFileManager::Get().MakeDirectory(*Output, true);
            return;
        }

        if (!Pawn || Player.Get() != Controller || Hero.Get() != Pawn || !Camera.IsValid()
            || Camera.Get() != Controller->PlayerCameraManager || Controller->GetViewTarget() != Pawn
            || !Transition || !Save || CampaignId != Save->GetCampaignId())
        {
            Finish(false, TEXT("Lost world, controller, view target, pawn or campaign identity"));
            return;
        }
        int32 PawnCount = 0;
        for (TActorIterator<AGirlSaviorCharacter> It(&World); It; ++It) { ++PawnCount; }
        const FVector Position = Pawn->GetActorLocation();
        const auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Pawn->GetCharacterMovement());
        if (PawnCount != 1 || Movement->IsFalling()
            || (!bCold && FVector::Dist(Position, Previous) > 2500. * Delta + 25.))
        {
            Finish(false, TEXT("Pawn count, floor or position continuity"));
            return;
        }
        Previous = Position;
        if (Age < 1.5) { return; }
        if (Now >= NextSampleAt)
        {
            UE_LOG(LogPassage57, Display, TEXT("Sample world=%u player=%u pawn=%u camera=%u cameraPos=%s leg=%d pos=%s speed=%.1f camp=%d ready=%d active=%d requests=%d returns=%d generation=%lld frame=%.3f elapsed=%.3f"),
                World.GetUniqueID(), Controller->GetUniqueID(), Pawn->GetUniqueID(), Camera->GetUniqueID(),
                *Camera->GetCameraLocation().ToCompactString(), int32(Leg), *Position.ToCompactString(),
                Pawn->GetVelocity().Size2D(), Transition->IsCampReady(), Transition->IsLiveReady(), Transition->IsLiveActive(),
                Transition->GetRequestCount(), Transition->GetReturnCount(), Save->GetGeneration(), Delta, Now - StartedAt);
            NextSampleAt = Now + 0.2;
        }
        if ((bCold || !Transition->IsLiveActive()) && Save->GetGeneration() != CampaignGeneration)
        {
            Finish(false, TEXT("Campaign generation changed outside verified live activation"));
            return;
        }

        const double X = Position.X;
        FVector Direction = FVector::ZeroVector;
        if (Leg == ELeg::ClaimShared || Leg == ELeg::VerifyGate)
        {
            VerifyObjective(*Pawn, *Save);
            return;
        }
        if (Leg == ELeg::Complete)
        {
            if (Now - CompleteAt >= 0.5 && !FScreenshotRequest::IsScreenshotRequested())
            {
                Finish(true, bCold ? TEXT("Cold checkpoint") : ExpectsRollback() ? TEXT("Rolled back to Camp")
                    : bCache ? TEXT("Live cache checkpoint") : TEXT("Live checkpoint"));
            }
            return;
        }
        if (bCold)
        {
            if (Transition->HasLiveFailure()) { Finish(false, TEXT("Cold reconstruction failed")); return; }
            if (Transition->IsLiveReady())
            {
                if (!ObserveCheckpoint(*Save)) { Finish(false, TEXT("Cold checkpoint drift")); return; }
                Capture(World, TEXT("01ColdReady"));
                Leg = ELeg::Complete;
                CompleteAt = Now;
            }
            return;
        }

        Capture(World, TEXT("01Camp"));
        if (Transition->HasLiveFailure())
        {
            if (!ExpectsRollback()) { Finish(false, TEXT("Unexpected live failure")); return; }
            if (!bFailureObserved) FailureAt = Now;
            bFailureObserved = true;
            if (Fault == TEXT("Write") && X > 7660.) { Finish(false, TEXT("Unverified hero escaped the ward")); return; }
            if (X > 1320. && (Fault != TEXT("Write") || Now - FailureAt > 1.)) { Leg = ELeg::Back; }
        }
        if (Leg == ELeg::Back)
        {
            Direction = -FVector::ForwardVector;
            if (X < 430. && Transition->IsCampReady() && Transition->GetReturnCount() > TripsDone)
            {
                ++TripsDone;
                const auto* State = Save->GetCommittedCampaignState();
                if (Transition->GetRequestCount() != TripsDone || Transition->GetReturnCount() != TripsDone
                    || !State || State->GetActiveExpeditionCheckpoint() || State->Visits.Active.RunId.IsValid())
                {
                    Finish(false, TEXT("Rollback left a visit or incorrect trip counts")); return;
                }
                Capture(World, TEXT("05Returned"));
                if (bFailureObserved && Fault == TEXT("Write"))
                {
                    UE_LOG(LogPassage57, Display, TEXT("Rejected write contained and returned; retrying same profile"));
                    Fault.Reset();
                    bFailureObserved = false;
                }
                Leg = bFailureObserved ? ELeg::Complete : ELeg::Out;
                CompleteAt = Now;
                Direction = FVector::ZeroVector;
            }
        }
        else if (Leg == ELeg::ClaimCache || Leg == ELeg::CrossCacheOpening)
        {
            TickCacheWitness(*Pawn, *Save, Direction);
        }
        else if (Leg == ELeg::Out && bOscillate && DoorStep != EDoorStep::Done)
        {
            if (X > 850.) { Capture(World, TEXT("02Entrance")); }
            TickDoorOscillation(X, *Transition, *Save, Direction);
        }
        else if (Leg == ELeg::Out)
        {
            if (bOscillate && (Transition->GetRequestCount() != 3 || Transition->GetReturnCount() != 2))
            {
                Finish(false, TEXT("Final forward leg lost the third doorway admission")); return;
            }
            Direction = FVector::ForwardVector;
            if (X > 850.) { Capture(World, TEXT("02Entrance")); }
            if (X > 1550. && !bDashPressed)
            {
                SendKey(*Controller, EKeys::LeftShift, IE_Pressed);
                bDashPressed = true;
            }
            bDashObserved |= Movement->IsDashing();
            if (bDashObserved && !bDashReleased && !Movement->IsDashing())
            {
                SendKey(*Controller, EKeys::LeftShift, IE_Released);
                bDashReleased = true;
            }
            if (X > 3950.) { Capture(World, TEXT("03Passage")); }
            if (bReverse && !ExpectsRollback() && TripsDone == 0 && X > 4850.)
            {
                Leg = ELeg::Back;
            }
            if (X >= 7495.)
            {
                Capture(World, TEXT("04Ward"));
                Leg = ELeg::AtWard;
                WardAt = Now;
                Direction = FVector::ZeroVector;
            }
        }
        if (Transition->IsLiveReady() && ReadyAt == 0.)
        {
            ReadyAt = Now;
            UE_LOG(LogPassage57, Display, TEXT("Live ready elapsed=%.3f hero=%s"),
                Now - StartedAt, *Position.ToCompactString());
        }
        if (Leg == ELeg::AtWard && Transition->IsLiveActive() && Pawn->GetVelocity().Size2D() < 15.)
        {
            const auto* HUD = Cast<AGirlSaviorCombatHUD>(Controller->GetHUD());
            const auto* Vitals = HUD ? HUD->GetVitalsWidget() : nullptr;
            if (!Vitals || !Vitals->IsInViewport() || !Vitals->IsVisible()
                || FScreenshotRequest::IsScreenshotRequested()) { return; }
            int32 MatchingRoutes = 0;
            const auto* State = Save->GetCommittedCampaignState();
            const auto* Checkpoint = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
            for (TActorIterator<AGirlSaviorExpeditionRoute> Route(&World); Route; ++Route)
            {
                if (Checkpoint && Route->DescribeObjective() == Checkpoint->Objective)
                {
                    CacheRoute = *Route;
                    ++MatchingRoutes;
                }
            }
            if (ExpectsRollback() || !bDashObserved || Save->GetGeneration() != CampaignGeneration + 1
                || Transition->GetRequestCount() != TripsDone + 1 || Transition->GetReturnCount() != TripsDone
                || FMath::Abs(Position.Y - 245.) > 75. || FMath::Abs(Position.Z - 90.) > 60.
                || MatchingRoutes != 1 || !ObserveCheckpoint(*Save))
            {
                Finish(false, TEXT("Live commit, dash or trip evidence")); return;
            }
            CampaignGeneration = Save->GetGeneration();
            UE_LOG(LogPassage57, Display, TEXT("Active elapsed=%.3f wardToActive=%.3f hero=%s"),
                Now - StartedAt, Now - WardAt, *Position.ToCompactString());
            Capture(World, TEXT("06Active"));
            if (bCache)
            {
                CacheRun = Checkpoint->RunId;
                CacheId = Checkpoint->ResourceGatheringEarlyTargetCacheId;
                WarehouseBeforeCache = State->Warehouse;
            }
            Leg = bCache ? ELeg::ClaimCache : ELeg::Complete;
            CompleteAt = Now;
        }
        if (bFinished || !Controller->CanUseGameplayInput())
        {
            if (!bFinished && Controller->GetCurrentPage() == EGirlSaviorCampPage::Walking)
            {
                UWidgetBlueprintLibrary::SetFocusToGameViewport();
            }
            return;
        }
        const auto* PlayerCamera = Cast<AGirlSaviorPlayerCameraManager>(Camera.Get());
        auto* Input = Cast<UEnhancedPlayerInput>(Controller->PlayerInput);
        const auto* Move = FindObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
        if (!PlayerCamera || !Input || !Move) { Finish(false, TEXT("Movement binding")); return; }
        const FVector2D Intent(FVector::DotProduct(Direction, PlayerCamera->ToWorldMoveIntent(FVector2D(1, 0))),
            FVector::DotProduct(Direction, PlayerCamera->ToWorldMoveIntent(FVector2D(0, 1))));
        Input->InjectInputForAction(Move, FInputActionValue(Intent));
    }
};
}
#endif

bool UGirlSaviorLiveWalkProbe::ShouldCreateSubsystem(UObject* Outer) const
{
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    const auto* World = Cast<UWorld>(Outer);
    return World && World->IsGameWorld() && World->GetName().EndsWith(TEXT("SeamlessWorld"))
        && FParse::Param(FCommandLine::Get(), TEXT("Passage57Walk")) && Super::ShouldCreateSubsystem(Outer);
#else
    return false;
#endif
}

void UGirlSaviorLiveWalkProbe::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    FString Namespace;
    FGuid ProfileId;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Namespace)
        || !FGuid::ParseExact(Namespace, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid())
    {
        UE_LOG(LogPassage57, Error, TEXT("PASSAGE57 RESULT FAIL isolated profile GUID required"));
        FPlatformMisc::RequestExitWithStatus(false, 1, TEXT("Passage57Walk"));
        return;
    }
    Walk = MakeShared<GirlSavior::LivePassageWalk::FWalk>();
#endif
}

void UGirlSaviorLiveWalkProbe::Deinitialize()
{
    Walk.Reset();
    Super::Deinitialize();
}

void UGirlSaviorLiveWalkProbe::Tick(float DeltaSeconds)
{
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (Walk) { Walk->Tick(GetWorldRef(), DeltaSeconds); }
#endif
}

TStatId UGirlSaviorLiveWalkProbe::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UGirlSaviorLiveWalkProbe, STATGROUP_Tickables);
}
