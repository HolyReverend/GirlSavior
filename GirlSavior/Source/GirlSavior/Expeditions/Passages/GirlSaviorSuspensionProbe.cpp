#include "Expeditions/Passages/GirlSaviorSuspensionProbe.h"

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Engine/DataTable.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/GirlSaviorExpeditionTransitionSubsystem.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "HAL/FileManager.h"
#include "InputAction.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorVisitRoute.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "Widgets/SViewport.h"
#include "Slate/SceneViewport.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogPassage58, Log, All);

namespace GirlSavior::SuspensionWalk
{
struct FWalk
{
    enum class EPhase { Out, Enter, Claim, Prompt, Deposit, Return, Inspect, CrossRear, CrossBack, FinishGate, Done };
    const bool bSpend = FParse::Param(FCommandLine::Get(), TEXT("Passage58Spend"));
    const bool bCold = FParse::Param(FCommandLine::Get(), TEXT("Passage58Cold"));
    const bool bFinish = FParse::Param(FCommandLine::Get(), TEXT("Passage58Finish"));
    const bool bRepeat = FParse::Param(FCommandLine::Get(), TEXT("Passage58Repeat"));
    const FString Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()
        / (bFinish ? TEXT("Passage58Finish") : bCold ? TEXT("Passage58Cold") : TEXT("Passage58")));
    EPhase Phase = EPhase::Out;
    TWeakObjectPtr<AGirlSaviorCharacter> Hero;
    TWeakObjectPtr<AGirlSaviorCampPlayerController> Player;
    TWeakObjectPtr<APlayerCameraManager> Camera;
    TSet<FString> Captured;
    FGirlSaviorVisitKey Visit;
    FName EarlyCacheId;
    FName EarlyRoomId;
    FString SuspendedRouteDigest;
    double SuspendedHealth = 0.;
    TMap<FName, int32> Warehouse;
    FVector Previous = FVector::ZeroVector;
    FVector RearHere = FVector::ZeroVector;
    FVector RearThere = FVector::ZeroVector;
    FGuid CampaignId;
    int32 CampReturns = 0;
    int32 RearWaypoint = 0;
    double StartedAt = FPlatformTime::Seconds();
    double ReadyAt = 0.;
    double NextSampleAt = 0.;
    bool bFinished = false;
    bool bRollback = false;
    int64 BaseGeneration = 0;
    FString Fault;
    bool bCenteredForReturn = false;
    bool bTestGatewayTurn = FParse::Param(FCommandLine::Get(), TEXT("Passage58TurnBack"));
    bool bLeavingGateway = false;

    void Finish(bool bPass, const TCHAR* Reason)
    {
        if (bFinished) { return; }
        bFinished = true;
        UE_LOG(LogPassage58, Display, TEXT("PASSAGE58 RESULT %s %s phase=%d visit=%d returns=%d"),
            bPass ? TEXT("PASS") : TEXT("FAIL"), Reason, int32(Phase), Visit.Number, CampReturns);
        FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1, TEXT("Passage58Walk"));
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


    bool Stage(AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route, const UBoxComponent& Volume)
    {
        FVector Destination = Volume.GetComponentLocation();
        const FVector Start = Destination + FVector(0., 0., 200.);
        const FVector End = Destination - FVector(0., 0., 300.);
        FHitResult Floor;
        if (Pawn.GetWorld()->LineTraceSingleByChannel(Floor, Start, End, ECC_WorldStatic,
            FCollisionQueryParams(SCENE_QUERY_STAT(Passage58Fixture), false, &Pawn)))
        {
            Destination.Z = Floor.ImpactPoint.Z + Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.;
        }
        else { return false; }
        Pawn.GetCharacterMovement()->StopMovementImmediately();
        if (!Pawn.SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics)) { return false; }
        Previous = Pawn.GetActorLocation();
        Route.ResetCheckpointArrival(Previous);
        UE_LOG(LogPassage58, Display, TEXT("Post-admission fixture position=%s"), *Previous.ToCompactString());
        return true;
    }

    bool ReadRearEdge(const AGirlSaviorExpeditionRoute& Route, const FGirlSaviorExpeditionCheckpoint& Point)
    {
        const auto* Layout = Route.FixedResourceGatheringRoute.Layout.Get();
        const auto& Primary = Point.Route.Runtime.PrimaryPath;
        const int32 Index = Primary.Find(EarlyRoomId);
        if (!Layout || Index < 1) { return false; }
        const FName PriorRoom = Primary[Index - 1];
        for (const auto& Edge : Layout->Connections)
        {
            const bool bFirstHere = Edge.First.RoomInstanceId == EarlyRoomId && Edge.Second.RoomInstanceId == PriorRoom;
            const bool bSecondHere = Edge.Second.RoomInstanceId == EarlyRoomId && Edge.First.RoomInstanceId == PriorRoom;
            if (!bFirstHere && !bSecondHere) { continue; }
            const auto Resolve = [Layout](const auto& Ref, FVector& Position)
            {
                const auto* Room = Layout->Rooms.FindByPredicate([&Ref](const auto& Module)
                    { return Module && Module->RoomInstanceId == Ref.RoomInstanceId; });
                if (!Room) { return false; }
                const auto* Opening = (*Room)->Openings.FindByPredicate([&Ref](const auto& Socket)
                    { return Socket.OpeningId == Ref.OpeningId; });
                if (!Opening) { return false; }
                Position = (*Room)->GetActorTransform().TransformPosition(Opening->EntryTransformLocal.GetLocation());
                return true;
            };
            if (!Resolve(bFirstHere ? Edge.First : Edge.Second, RearHere)
                || !Resolve(bFirstHere ? Edge.Second : Edge.First, RearThere)) { return false; }
            const FVector Normal = (RearThere - RearHere).GetSafeNormal2D();
            RearHere -= Normal * 135.;
            RearThere += Normal * 135.;
            UE_LOG(LogPassage58, Display, TEXT("Rear edge %s prior=%s"), *Edge.ConnectionId.ToString(), *PriorRoom.ToString());
            return !Normal.IsNearlyZero();
        }
        return false;
    }

    void Tick(UWorld& World, float Delta)
    {
        if (bFinished || World.bIsTearingDown) { return; }
        const double Now = FPlatformTime::Seconds();
        if (Now - StartedAt > 180.) { Finish(false, TEXT("Walk timeout")); return; }
        auto* Controller = Cast<AGirlSaviorCampPlayerController>(World.GetFirstPlayerController());
        auto* Pawn = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
        auto* Transition = World.GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
        auto* Profile = UGameInstance::GetSubsystem<UGirlSaviorWeaponProfileSubsystem>(World.GetGameInstance());
        auto* Save = Profile ? Profile->GetCampaignSave() : nullptr;
        const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
        if (Hero.IsExplicitlyNull())
        {
            if (!Pawn || !Controller->PlayerCameraManager || !Transition || !Transition->IsCampReady()
                || !State || !Save->GetCampaignId().IsValid()) { return; }
            FParse::Value(FCommandLine::Get(), TEXT("Passage58Fault="), Fault);
            if (FParse::Param(FCommandLine::Get(), TEXT("Passage58ReadBefore")))
            {
                const auto* ActivePoint = State->GetActiveExpeditionCheckpoint();
                const bool bPrior = ActivePoint && State->Visits.Active.Number == 1
                    && ActivePoint->Objective.CurrentCount == 0 && State->Visits.Suspended.IsEmpty()
                    && !State->Visits.PendingTransfer() && Save->GetGeneration() == 1 && State->Warehouse.IsEmpty();
                Finish(bPrior, TEXT("verified previous active bank"));
                return;
            }
            if (FParse::Param(FCommandLine::Get(), TEXT("Passage58ReadAfter")))
            {
                if (State->Visits.PendingTransfer()) return;
                const auto* Row = State->Visits.FindDoor(TEXT("ResourceGathering.Weapon"));
                const auto* Receipt = Row ? State->Visits.FindReceipt(Row->Visit.RunId, 1, EGirlSaviorVisitEvent::Suspend) : nullptr;
                const bool bHome = Row && Row->Visit.Number == 1 && Row->Checkpoint.Objective.CurrentCount == 1
                    && Row->Checkpoint.Loot.Bag.MaterialCounts.IsEmpty() && !State->GetActiveExpeditionCheckpoint()
                    && Receipt && Receipt->bAcknowledged && Receipt->Materials.Num() == 2
                    && State->Warehouse.OrderIndependentCompareEqual(Receipt->Materials) && Save->GetGeneration() == 3;
                Finish(bHome, TEXT("verified committed Camp bank"));
                return;
            }
            if (bSpend && !bCold && !bFinish && Save->GetGeneration() == 0)
            {
                const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
                    TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
                FText Error;
                if (!Camp || !Camp->WeaponTable || !Save->UsesIsolatedCampaignStorage()
                    || Save->TryStartNewCampaign(*Camp->WeaponTable, Save->GetCampaignId(), 0, Error) != EGirlSaviorCampaignCommitResult::Applied)
                {
                    Finish(false, TEXT("Could not initialize purchase fixture"));
                }
                return;
            }
            if (bCold || bFinish)
            {
                if (State->Visits.Suspended.Num() != 1 || State->Visits.Suspended[0].Visit.Number != (bFinish ? 2 : 1))
                {
                    Finish(false, TEXT("Cold Camp has no matching suspended visit")); return;
                }
                const auto& Suspended = State->Visits.Suspended[0];
                Visit = Suspended.Visit;
                SuspendedRouteDigest = Visits::RouteDigest(Suspended.Checkpoint);
                SuspendedHealth = State->Visits.CurrentHealth;
            }
#if WITH_EDITOR
            if (World.WorldType == EWorldType::PIE)
            {
                if (auto* Scene = World.GetGameViewport()->GetGameViewport()) { Scene->SetFixedViewportSize(1280, 720); }
            }
#endif
            Controller->SetAllowBackgroundViewportInputForTest(true);
            Hero = Pawn;
            Player = Controller;
            Camera = Controller->PlayerCameraManager;
            CampaignId = Save->GetCampaignId();
            BaseGeneration = Save->GetGeneration();
            Previous = Pawn->GetActorLocation();
            ReadyAt = Now;
            IFileManager::Get().MakeDirectory(*Output, true);
            return;
        }
        if (!Pawn || !State || !Transition || Player.Get() != Controller || Hero.Get() != Pawn
            || !Camera.IsValid() || Camera.Get() != Controller->PlayerCameraManager
            || Controller->GetViewTarget() != Pawn || CampaignId != Save->GetCampaignId())
        {
            Finish(false, TEXT("World, controller, view target, pawn or campaign changed")); return;
        }
        const FVector Position = Pawn->GetActorLocation();
        if (FVector::Dist(Position, Previous) > 2500. * Delta + 25.)
        {
            Finish(false, TEXT("Pawn position discontinuity")); return;
        }
        Previous = Position;
        if (Now - ReadyAt < 1.) { return; }

        const auto& Path = Transition->GetPassagePath();
        const auto& Frame = Path.Gateway;
        FVector Local = Frame.InverseTransformPosition(Position);
        Local.X = Path.Station(Position);
        const auto* Point = State->GetActiveExpeditionCheckpoint();
        AGirlSaviorExpeditionRoute* Route = nullptr;
        if (Transition->IsLiveActive())
        {
            for (TActorIterator<AGirlSaviorExpeditionRoute> It(&World); It; ++It)
            {
                if (It->GetBoundEncounter() && Point && It->DescribeObjective().Kind == Point->Objective.Kind)
                {
                    Route = *It;
                    break;
                }
            }
        }
        if (Now >= NextSampleAt)
        {
            UE_LOG(LogPassage58, Display, TEXT("Sample phase=%d local=%s world=%s active=%d camp=%d exchange=%d generation=%lld frame=%.3f"),
                int32(Phase), *Local.ToCompactString(), *Position.ToCompactString(), Transition->IsLiveActive(),
                Transition->IsCampReady(), Transition->IsExchangingGateway(), Save->GetGeneration(), Delta);
            NextSampleAt = Now + 0.3;
        }
        if (Transition->HasLiveFailure() && !bRollback)
        {
            if (!bCold || (Fault != TEXT("Rear") && Fault != TEXT("Missing") && Fault != TEXT("Write")))
            {
                Finish(false, TEXT("Transition failed")); return;
            }
            bRollback = true;
            Phase = EPhase::Return;
            bCenteredForReturn = true;
        }
        const FVector Forward = (Path.FloorAt(Local.X + 115.) - Position).GetSafeNormal2D();
        if (Path.Turn)
        {
            const bool bGoingHome = Phase == EPhase::Return;
            if (FMath::Abs(Local.X - 3920.) < 40.) Capture(World, bGoingHome ? TEXT("TurnBack") : TEXT("TurnOut"));
            if (FMath::Abs(Local.X - 4520.) < 40.) Capture(World, bGoingHome ? TEXT("BBack") : TEXT("BOut"));
            if (FMath::Abs(Local.X - 5550.) < 40.) Capture(World, bGoingHome ? TEXT("RearBack") : TEXT("RearOut"));
            if (FMath::Abs(Local.X - 3250.) < 40.) Capture(World, bGoingHome ? TEXT("ArchBack") : TEXT("ArchOut"));
            if (FMath::Abs(Local.X - 800.) < 40.) Capture(World, bGoingHome ? TEXT("CampFacing") : TEXT("CampDeparture"));
        }
        FVector Direction = FVector::ZeroVector;
        switch (Phase)
        {
        case EPhase::Out:
            Capture(World, TEXT("01Camp"));
            if (bTestGatewayTurn && Path.Turn)
            {
                if (Local.X >= 6400.) bLeavingGateway = true;
                if (bLeavingGateway)
                {
                    Direction = (Path.FloorAt(Local.X - 115.) - Position).GetSafeNormal2D();
                    if (Local.X >= 5200.) break;
                    UE_LOG(LogPassage58, Display, TEXT("Bend reversal crossed closed rear twice without admission at %.1f"), Local.X);
                    bLeavingGateway = bTestGatewayTurn = false;
                }
            }
            Direction = Forward;
            if (Local.X >= 7495.) { Phase = EPhase::Enter; }
            break;
        case EPhase::Enter:
        {
            if (Transition->IsExchangingGateway()) { break; }
            if (!Route || !Point)
            {
                if (Visit.RunId.IsValid()) { Direction = Forward; }
                break;
            }
            if (Route->GetBoundEncounter()->GetRunState() != EGirlSaviorRunState::Active)
            {
                Direction = Forward;
                break;
            }
            if ((Visit.RunId.IsValid() && (State->Visits.Active.RunId != Visit.RunId
                || State->Visits.Active.Door != Visit.Door || State->Visits.Active.Number != Visit.Number + 1))
                || !State->Visits.Active.RunId.IsValid() || Point->Objective.TargetCount != 2)
            {
                Finish(false, TEXT("Admission did not preserve visit identity")); return;
            }
            const auto* HUD = Cast<AGirlSaviorCombatHUD>(Controller->GetHUD());
            const auto* Vitals = HUD ? HUD->GetVitalsWidget() : nullptr;
            if (FApp::CanEverRender() && (!Vitals || !Vitals->IsVisible() || !Vitals->IsInViewport())) { break; }
            if (Visit.RunId.IsValid() && (SuspendedRouteDigest.IsEmpty()
                || SuspendedRouteDigest != Visits::RouteDigest(*Point)
                || (SuspendedHealth > 0. && !FMath::IsNearlyEqual(Point->Hero.Health,
                    FMath::Min(SuspendedHealth, Point->Hero.MaximumHealth), 0.1))))
            {
                Finish(false, TEXT("Resume changed saved route or refilled health")); return;
            }
            Visit = State->Visits.Active;
            if (bSpend && (FMath::Abs(Point->Hero.Health - 73.) > .05
                || (Visit.Number > 1 && (Point->Hero.ActiveWeaponSlot != 1
                    || Point->Hero.WeaponSlots[1].WeaponId != TEXT("Pistol")
                    || State->Progression.GetUpgradeRank(EGirlSaviorProgressionUpgrade::WeaponDamage, TEXT("Pistol")) != 1))))
            {
                Finish(false, TEXT("Carried health, equipment or purchased rank mismatch")); return;
            }
            EarlyCacheId = Point->ResourceGatheringEarlyTargetCacheId;
            EarlyRoomId = Route->FixedResourceGatheringRoute.EarlyHubRoomId;
            Warehouse = State->Warehouse;
            UE_LOG(LogPassage58, Display, TEXT("Admitted campaign=%s run=%s door=%s visit=%d generation=%lld health=%.3f slot=%d room=%s digest=%s"),
                *CampaignId.ToString(), *Visit.RunId.ToString(), *Visit.Door.DoorId.ToString(), Visit.Number,
                Save->GetGeneration(), State->Visits.CurrentHealth, Point->Hero.ActiveWeaponSlot,
                *EarlyRoomId.ToString(), *Visits::CheckpointDigest(*Point));
            Capture(World, TEXT("02HUD"));
            Phase = Visit.Number == 1 || bFinish ? EPhase::Claim : EPhase::Inspect;
            break;
        }
        case EPhase::Claim:
        {
            if (!Route || !Point) { Finish(false, TEXT("Missing admitted route")); return; }
            const FName TargetId = bFinish ? Point->ResourceGatheringSharedTargetCacheId : EarlyCacheId;
            const auto* Cache = Route->LootCaches.FindByPredicate([TargetId](const auto& Item)
                { return Item && Item->CacheId == TargetId; });
            FText Error;
            if (!Cache || !(*Cache)->InteractionVolume || !Stage(*Pawn, *Route, *(*Cache)->InteractionVolume)
                || !Route->TryInteract(*Pawn, Error) || (!bFinish && Route->DescribeObjective().CurrentCount != 1))
            {
                UE_LOG(LogPassage58, Error, TEXT("Cache interaction: %s"), *Error.ToString());
                Finish(false, TEXT("Cache claim failed")); return;
            }
            Phase = bFinish ? EPhase::FinishGate : EPhase::Prompt;
            break;
        }
        case EPhase::Inspect:
        {
            const auto* Opened = Point ? Point->Loot.Caches.Find(EarlyCacheId) : nullptr;
            if (!Route || !Opened || !Opened->bOpened || Route->DescribeObjective().CurrentCount != 1
                || !ReadRearEdge(*Route, *Point))
            {
                Finish(false, TEXT("Claimed cache or original rear edge missing")); return;
            }
            Capture(World, TEXT("03ClaimedCache"));
            RearWaypoint = 0;
            Phase = EPhase::CrossRear;
            break;
        }
        case EPhase::CrossRear:
        case EPhase::CrossBack:
        {
            const FVector Target = RearWaypoint == 1 ? RearThere : RearHere;
            const FVector ToTarget = Target - Position;
            if (ToTarget.SizeSquared2D() <= FMath::Square(45.))
            {
                ++RearWaypoint;
                if (RearWaypoint == 2) { Phase = EPhase::CrossBack; Capture(World, TEXT("04PriorRoom")); }
                if (RearWaypoint == 3) { Phase = EPhase::Prompt; }
            }
            else { Direction = ToTarget.GetSafeNormal2D(); }
            break;
        }
        case EPhase::Prompt:
        {
            if (!Route || !Route->EarlyExtraction || !Route->EarlyExtraction->InteractionVolume)
            {
                Finish(false, TEXT("No early extraction location")); return;
            }
            auto& Exit = *Route->EarlyExtraction;
            const auto& Volume = *Exit.InteractionVolume;
            if (!Exit.IsPawnInReach(*Pawn))
            {
                if (Visit.Number == 1)
                {
                    if (!Stage(*Pawn, *Route, Volume)) { Finish(false, TEXT("Exit staging failed")); return; }
                }
                else { Direction = (Volume.GetComponentLocation() - Position).GetSafeNormal2D(); }
                if (Visit.Number == 1) { ReadyAt = Now - 0.7; }
                break;
            }
            const auto Interaction = Route->GetInteractionView(*Pawn);
            if (Interaction.Prompt.IsEmpty() || !Interaction.EarlyDepositUnits.IsSet()
                || (Interaction.EarlyDepositUnits.GetValue() > 0) != (Visit.Number == 1))
            {
                UE_LOG(LogPassage58, Warning, TEXT("Prompt rejected prompt=%s status=%s units=%d visit=%d released=%d objective=%d"),
                    *Interaction.Prompt.ToString(), *Interaction.Status.ToString(), Interaction.EarlyDepositUnits.Get(-1),
                    Visit.Number, Route->GetBoundEncounter()->IsPassageGameplayReleased(), Route->DescribeObjective().CurrentCount);
                Finish(false, TEXT("Missing early return prompt or incorrect bag units")); return;
            }
            const FString Label = FString::Printf(TEXT("05Exit%d"), Visit.Number);
            if (FApp::CanEverRender() && !Captured.Contains(Label))
            {
                Capture(World, Label);
                break;
            }
            if (FScreenshotRequest::IsScreenshotRequested()) { break; }
            FText Error;
            if (!Route->TryInteract(*Pawn, Error))
            {
                UE_LOG(LogPassage58, Error, TEXT("Early exit interaction: %s"), *Error.ToString());
                Finish(false, TEXT("Early exit rejected")); return;
            }
            Phase = EPhase::Deposit;
            break;
        }
        case EPhase::Deposit:
        {
            const auto* Suspended = State->Visits.FindDoor(Visit.Door.DoorId);
            if (!Suspended) { break; }
            const auto* Receipt = State->Visits.FindReceipt(Visit.RunId, Visit.Number, EGirlSaviorVisitEvent::Suspend);
            if (!Receipt || Suspended->Visit != Visit || Point || Suspended->Checkpoint.Objective.CurrentCount != 1
                || (Visit.Number == 1 ? Receipt->Materials.IsEmpty() || !Receipt->PaidCaches.Contains(EarlyCacheId)
                    : !Receipt->Materials.IsEmpty()))
            {
                Finish(false, TEXT("Deposit receipt or suspended checkpoint mismatch")); return;
            }
            for (const auto& Material : Receipt->Materials) { Warehouse.FindOrAdd(Material.Key) += Material.Value; }
            if (!State->Warehouse.OrderIndependentCompareEqual(Warehouse))
            {
                Finish(false, TEXT("Warehouse differs from prior stock plus receipt")); return;
            }
            UE_LOG(LogPassage58, Display, TEXT("Deposit run=%s door=%s visit=%d operation=%s generation=%lld materials=%d digest=%s"),
                *Visit.RunId.ToString(), *Visit.Door.DoorId.ToString(), Visit.Number,
                *Receipt->OperationId.ToString(), Save->GetGeneration(), Receipt->Materials.Num(), *Receipt->RouteDigest);
            SuspendedRouteDigest = Receipt->RouteDigest;
            SuspendedHealth = State->Visits.CurrentHealth;
            bCenteredForReturn = false;
            Phase = EPhase::Return;
            break;
        }
        case EPhase::Return:
        {
            if (Transition->IsExchangingGateway()) { break; }
            if (!bCenteredForReturn)
            {
                const FVector ToCenter = Frame.TransformPosition(FVector(7700., 245., 0.)) - Position;
                if (ToCenter.SizeSquared2D() > FMath::Square(85.))
                {
                    Direction = ToCenter.GetSafeNormal2D();
                    break;
                }
                bCenteredForReturn = true;
            }
            const FVector Corridor = Path.FloorAt(FMath::Min(7550., Local.X - 115.));
            Direction = (Corridor - Position).GetSafeNormal2D();
            const FString VisitText = FString::FromInt(Visit.Number);
            if (Local.X < 6000. && Local.X > 2400.) { Capture(World, TEXT("06Corridor") + VisitText); }
            if (Local.X < 1500. && Local.X > 650.) { Capture(World, TEXT("07Door") + VisitText); }
            if (Local.X < -160. && Transition->IsCampReady() && Transition->GetReturnCount() > CampReturns)
            {
                if (bRollback)
                {
                    const auto* Held = State->Visits.FindDoor(Visit.Door.DoorId);
                    const bool bUnchanged = Held && Held->Visit == Visit && Save->GetGeneration() == BaseGeneration
                        && !Point && SuspendedRouteDigest == Visits::RouteDigest(Held->Checkpoint);
                    Finish(bUnchanged, TEXT("rollback kept suspended visit"));
                    return;
                }
                if (State->Visits.PendingTransfer()) break;
                if (bSpend && Visit.Number == 1)
                {
                    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
                        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
                    const auto* Rules = Camp ? Camp->ProgressionRules.Get() : nullptr;
                    const auto* Offer = Rules ? Rules->FindPurchaseOffer(EGirlSaviorProgressionUpgrade::WeaponDamage, TEXT("Pistol")) : nullptr;
                    if (!Offer) { Finish(false, TEXT("No Pistol purchase")); return; }
                    FGirlSaviorProgressionPurchaseRequest Purchase;
                    Purchase.CampaignId = CampaignId;
                    Purchase.OperationId = FGuid::NewGuid();
                    Purchase.Upgrade = Offer->Upgrade;
                    Purchase.WeaponId = Offer->WeaponId;
                    Purchase.ShownCost = Offer->Cost;
                    FText Error;
                    auto Slots = State->ConfirmedLoadout;
                    Swap(Slots.Slot1, Slots.Slot2);
                    const int32 ShardsBefore = State->Warehouse.FindRef(TEXT("TwilightAlloyShard"));
                    if (Save->TryCommitProgressionPurchase(*Camp->WeaponTable, *Rules, Purchase, Error) != EGirlSaviorCampaignCommitResult::Applied
                        || Save->TryCommitWeaponLoadout(*Camp->WeaponTable, CampaignId, Slots, Error) != EGirlSaviorCampaignCommitResult::Applied)
                    {
                        UE_LOG(LogPassage58, Error, TEXT("Purchase: %s"), *Error.ToString());
                        Finish(false, TEXT("Purchase or slot change failed")); return;
                    }
                    const auto* Updated = Save->GetCommittedCampaignState();
                    const int32 ShardsAfter = Updated->Warehouse.FindRef(TEXT("TwilightAlloyShard"));
                    if (ShardsAfter != 1 || Updated->ConfirmedLoadout.Slot2 != TEXT("Pistol"))
                    {
                        Finish(false, TEXT("Unverified balance or slot")); return;
                    }
                    UE_LOG(LogPassage58, Display, TEXT("GS58 purchase shards=%d->%d slot2=Pistol generation=%lld"),
                        ShardsBefore, ShardsAfter, Save->GetGeneration());
                }
                if (!Path.Camp.GetRotation().IsIdentity())
                {
                    Finish(false, TEXT("Camp rotated on remount")); return;
                }
                ++CampReturns;
                Capture(World, TEXT("08CampDeposit") + VisitText);
                ReadyAt = Now;
                Phase = bRepeat && Visit.Number == 1 ? EPhase::Out : EPhase::Done;
                Direction = FVector::ZeroVector;
            }
            break;
        }
        case EPhase::FinishGate:
            if (Point && Point->Objective.bCompleted && Point->Objective.CurrentCount == 2 && Route
                && Route->GeneratedObjectiveGate && Route->GeneratedObjectiveGate->IsOpen())
            {
                if (!State->Warehouse.OrderIndependentCompareEqual(Warehouse) || State->Visits.Active != Visit)
                {
                    Finish(false, TEXT("2/2 settled or changed stock")); return;
                }
                Capture(World, TEXT("09Objective"));
                Phase = EPhase::Done;
                ReadyAt = Now;
            }
            break;
        case EPhase::Done:
            if (!FScreenshotRequest::IsScreenshotRequested()) { Finish(true, TEXT("Suspension witness complete")); }
            return;
        }
        if (bFinished || !Controller->CanUseGameplayInput())
        {
            if (Controller->GetCurrentPage() == EGirlSaviorCampPage::Walking)
            {
                UWidgetBlueprintLibrary::SetFocusToGameViewport();
            }
            return;
        }
        const auto* View = Cast<AGirlSaviorPlayerCameraManager>(Camera.Get());
        auto* Input = Cast<UEnhancedPlayerInput>(Controller->PlayerInput);
        const auto* Move = FindObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
        if (!View || !Input || !Move) { Finish(false, TEXT("Movement binding")); return; }
        const FVector2D Intent(FVector::DotProduct(Direction, View->ToWorldMoveIntent(FVector2D(1, 0))),
            FVector::DotProduct(Direction, View->ToWorldMoveIntent(FVector2D(0, 1))));
        Input->InjectInputForAction(Move, FInputActionValue(Intent));
    }
};
}
#endif
bool UGirlSaviorSuspensionProbe::ShouldCreateSubsystem(UObject* Outer) const
{
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    const auto* World = Cast<UWorld>(Outer);
    return World && World->IsGameWorld() && World->GetName().EndsWith(TEXT("SeamlessWorld"))
        && FParse::Param(FCommandLine::Get(), TEXT("Passage58Walk")) && Super::ShouldCreateSubsystem(Outer);
#else
    return false;
#endif
}

void UGirlSaviorSuspensionProbe::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    FString Namespace;
    FGuid ProfileId;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Namespace)
        || !FGuid::ParseExact(Namespace, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid())
    {
        UE_LOG(LogPassage58, Error, TEXT("PASSAGE58 RESULT FAIL isolated profile GUID required"));
        FPlatformMisc::RequestExitWithStatus(false, 1, TEXT("Passage58Walk"));
        return;
    }
    Walk = MakeShared<GirlSavior::SuspensionWalk::FWalk>();
#endif
}

void UGirlSaviorSuspensionProbe::Deinitialize()
{
    Walk.Reset();
    Super::Deinitialize();
}

void UGirlSaviorSuspensionProbe::Tick(float DeltaSeconds)
{
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (Walk) { Walk->Tick(GetWorldRef(), DeltaSeconds); }
#endif
}

TStatId UGirlSaviorSuspensionProbe::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UGirlSaviorSuspensionProbe, STATGROUP_Tickables);
}
