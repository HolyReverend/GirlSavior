#if WITH_EDITOR || UE_BUILD_DEVELOPMENT

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Core/GirlSaviorMainMenu.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorExpeditionUpgradeWidgets.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "ImageUtils.h"
#include "Widgets/SViewport.h"
#include "Slate/SceneViewport.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionTransitionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Puzzles/GirlSaviorShootingGallery.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformMisc.h"
#include "Input/Events.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorCampaignVisits.h"
#include "Save/GirlSaviorVisitRoute.h"

DEFINE_LOG_CATEGORY_STATIC(LogPassage59, Log, All);

namespace
{
bool Finish(bool bPass, const TCHAR* Reason)
{
    UE_LOG(LogPassage59, Display, TEXT("PASSAGE59 RESULT %s %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), Reason);
    FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1, TEXT("Passage59Walk"));
    return false;
}

void PressKey(FKey Key = EKeys::Enter)
{
    auto& Slate = FSlateApplication::Get();
    const FKeyEvent Event(Key, Slate.GetModifierKeys(), 0, false, 0, 0);
    Slate.ProcessKeyDownEvent(Event);
    Slate.ProcessKeyUpEvent(Event);
}

// The probe walks the gallery. Stage only at interaction points within an admitted route.
bool StageAt(AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route, const UBoxComponent& Volume)
{
    FVector Position = Volume.GetComponentLocation();
    FHitResult Floor;
    if (!Pawn.GetWorld()->LineTraceSingleByChannel(Floor, Position + FVector(0., 0., 200.),
        Position - FVector(0., 0., 300.), ECC_WorldStatic,
        FCollisionQueryParams(SCENE_QUERY_STAT(Passage59Fixture), false, &Pawn)))
    {
        return false;
    }
    Position.Z = Floor.ImpactPoint.Z + Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.;
    Pawn.GetCharacterMovement()->StopMovementImmediately();
    if (!Pawn.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics)) return false;
    Route.ResetCheckpointArrival(Pawn.GetActorLocation());
    return true;
}

bool MoveAlong(AGirlSaviorCampPlayerController& Controller, const FVector& Position, const FVector& Target)
{
    if (!Controller.CanUseGameplayInput())
    {
        if (Controller.GetCurrentPage() == EGirlSaviorCampPage::Walking)
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
        return true;
    }
    const auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller.PlayerCameraManager);
    auto* Input = Cast<UEnhancedPlayerInput>(Controller.PlayerInput);
    const auto* Move = FindObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
    if (!Camera || !Input || !Move) return false;
    const FVector Direction = (Target - Position).GetSafeNormal2D();
    const FVector2D Intent(FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(1, 0))),
        FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(0, 1))));
    Input->InjectInputForAction(Move, FInputActionValue(Intent));
    return true;
}

bool CheckReceipt(const FGirlSaviorExpeditionReceipt& Receipt)
{
    const auto& Request = Receipt.Report.Request;
    const bool bDeath = Receipt.Outcome == EGirlSaviorExpeditionOutcome::Defeated;
    if (!Receipt.bHasFullReport || (Request.BagRows.IsEmpty() && !Receipt.ResourceCredits.IsEmpty()) || Request.BagRows.Num() != Receipt.Report.RowResults.Num()
        || (bDeath && Request.DeathCause.IsEmpty())
        || (!Request.Objective.bCompleted && Request.Experience.EarnedExperience.ObjectiveExperience != 0))
    {
        return false;
    }

    TMap<FName, int32> Credits;
    for (int32 Index = 0; Index < Request.BagRows.Num(); ++Index)
    {
        const auto& Bag = Request.BagRows[Index];
        const auto& Row = Receipt.Report.RowResults[Index];
        if (Bag.MaterialId.IsNone()) continue;
        const int32 ExpectedAward = bDeath ? Bag.OriginalCount / 2 : Bag.OriginalCount;
        if (Row.AwardedCount != ExpectedAward || Row.LostCount != Bag.OriginalCount - ExpectedAward) return false;
        if (ExpectedAward) Credits.FindOrAdd(Bag.MaterialId) += ExpectedAward;
    }
    return Receipt.ResourceCredits.OrderIndependentCompareEqual(Credits);
}

// A disposable checkpoint variant uses the recorded receiving opening and the live
// catalog. No change to a bank is made outside the campaign writer.
bool SeedBranch(UWorld& World, AGirlSaviorCombatEncounter& Encounter, FGirlSaviorExpeditionCheckpoint Point, bool bOffer)
{
    const auto& Spurs = Point.Route.Runtime.Spurs;
    if (Spurs.IsEmpty() || Spurs.Last().RoomIds.IsEmpty()) return Finish(false, TEXT("fixture needs a spur"));
    const FName Destination = Spurs.Last().RoomIds.Last();
    auto* Room = Point.Route.Rooms.FindByPredicate([Destination](const auto& Row) { return Row.RoomId == Destination; });
    const auto* Link = Point.Route.Connections.FindByPredicate([Destination](const auto& Edge)
    {
        return Edge.InsertKind == EGirlSaviorRoomInsert::Arch
            && (Edge.First.RoomInstanceId == Destination || Edge.Second.RoomInstanceId == Destination);
    });
    if (!Room || !Link) return Finish(false, TEXT("missing branch opening"));
    Room->bVisited = Room->bEntryCheckpointHandled = true;
    const auto& Receiver = Link->First.RoomInstanceId == Destination ? Link->First : Link->Second;
    const FName Key(*FString::Printf(TEXT("%s.Entry.%s"), *Destination.ToString(), *Receiver.OpeningId.ToString()));
    Point.Trigger = EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry;
    Point.OperationId = FGuid::NewGuid();
    Point.Marker = {Destination, Key, Key, Link->ConnectionId, Receiver.OpeningId};
    FText Error;
    if (bOffer)
    {
        auto* Run = NewObject<UGirlSaviorExpeditionUpgradeRun>();
        const auto* Catalog = Cast<UGirlSaviorExpeditionUpgradeCatalog>(Point.Upgrades.Catalog.TryLoad());
        if (!Catalog || Point.Campfires.IsEmpty() || !Run->TryInitialize(Point.RunId, *Catalog, Error)
            || !Run->TryQueueReward(Point.RunId, {EGirlSaviorUpgradeSourceKind::Campfire, Point.Campfires[0].SourceId})
            || !Run->TryResolveNextOffer(Encounter.CaptureExpeditionUpgradeBuild(), Error) || !Run->GetPendingOffer())
            return Finish(false, TEXT("missing pending reward"));
        Point.Combat.bCombatActive = true;
        Point.Campfires[0].Phase = EGirlSaviorCampfirePhase::Spent;
        Run->CaptureCheckpoint(Point.Upgrades);
    }
    const auto Result = World.GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>()
        ->TryCommitCheckpoint(World, Point, Error);
    UE_LOG(LogPassage59, Display, TEXT("branch marker=%s cards=%d result=%d detail=%s"),
        *Key.ToString(), Point.Upgrades.PendingCardIds.Num(), int32(Result), *Error.ToString());
    return Finish(Result == EGirlSaviorCampaignCommitResult::Applied, TEXT("recorded branch checkpoint"));
}

class FTerminalWalk
{
public:
    explicit FTerminalWalk(FString InMode) : Mode(MoveTemp(InMode)) {}

    bool Observe(UWorld& World, const FString& Label)
    {
        if (LastView != Label)
        {
            LastView = Label;
            ReadyAt = FPlatformTime::Seconds() + .55;
            return false;
        }
        if (FPlatformTime::Seconds() < ReadyAt || FScreenshotRequest::IsScreenshotRequested()) return false;
        if (!FApp::CanEverRender() || Captured.Contains(Label)) return true;
        Captured.Add(Label);
        const FString Output = FPaths::ProjectSavedDir() / TEXT("Passage59");
        IFileManager::Get().MakeDirectory(*Output, true);
        const FString File = FPaths::ConvertRelativePathToFull(Output / (Label + TEXT(".png")));
        UE_LOG(LogPassage59, Display, TEXT("view=%s file=%s"), *Label, *File);
        if (World.WorldType == EWorldType::PIE)
        {
            const auto View = World.GetGameViewport()->GetGameViewportWidget();
            TArray<FColor> Pixels;
            FIntVector Size = FIntVector::ZeroValue;
            if (!View || !FSlateApplication::Get().TakeScreenshot(View.ToSharedRef(), Pixels, Size)
                || Size.X <= 0 || Size.Y <= 0 || Pixels.Num() != Size.X * Size.Y)
                return Finish(false, TEXT("PIE viewport"));
            for (auto& Pixel : Pixels) Pixel.A = 255;
            TArray64<uint8> Encoded;
            FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Encoded);
            if (Encoded.IsEmpty() || !FFileHelper::SaveArrayToFile(Encoded, *File)) return Finish(false, TEXT("Capture"));
        }
        else FScreenshotRequest::RequestScreenshot(File, true, false);
        return false;
    }

    bool Tick()
    {
        if (FPlatformTime::Seconds() > StartedAt + 180.)
        {
            UE_LOG(LogPassage59, Error, TEXT("Timed out phase=%d mode=%s"), int32(Phase), *Mode);
            return Finish(false, TEXT("timeout"));
        }
        if (!GEngine || !FSlateApplication::IsInitialized()) return true;
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            auto* World = Context.World();
            if (!World || !World->IsGameWorld() || World->bIsTearingDown || !World->HasBegunPlay()) continue;
            auto* Instance = World->GetGameInstance();
            auto* Save = Instance ? Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
            const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
            if (GirlSavior::MainMenu::IsMenuWorld(*World))
            {
                if (Phase == EPhase::ExpectMenu)
                {
                    if (!Observe(*World, TEXT("04ReturnedMenu"))) return true;
                    return Finish(State && State->Visits.Active == MenuVisit && Save->GetGeneration() == MenuGeneration
                        && State->GetActiveExpeditionCheckpoint() && !Save->GetPendingExpeditionResult(), TEXT("menu kept active visit"));
                }
                if (Phase == EPhase::Menu && State && World->GetFirstPlayerController()
                    && Save->UsesIsolatedCampaignStorage())
                {
                    if ((Mode == TEXT("Active") || Mode == TEXT("Report") || Mode == TEXT("Acknowledge"))
                        && Save->GetGeneration() <= 0)
                    {
                        return Finish(false, TEXT("cold mode requires a committed fixture"));
                    }
                    CampaignId = Save->GetCampaignId();
                    MenuGeneration = Save->GetGeneration();
                    MenuVisit = State->Visits.Active;
                    if (const auto* Point = State->GetActiveExpeditionCheckpoint())
                        CheckpointDigest = GirlSavior::Visits::CheckpointDigest(*Point);
                    if (!Observe(*World, TEXT("01Menu"))) return true;
                    if (Mode == TEXT("CancelNew") || Mode == TEXT("Replace"))
                    {
                        PressKey(EKeys::Tab);
                        PressKey();
                        Phase = EPhase::NewConfirmation;
                    }
                    else
                    {
                        Phase = EPhase::Arrival;
                        PressKey();
                    }
                }
                else if (Phase == EPhase::NewConfirmation && Observe(*World, TEXT("02NewConfirmation")))
                {
                    if (Mode == TEXT("CancelNew"))
                    {
                        PressKey(EKeys::Escape);
                        Phase = EPhase::VerifyCancelled;
                    }
                    else
                    {
                        PressKey(EKeys::Tab);
                        PressKey();
                        Phase = EPhase::Arrival;
                    }
                }
                else if (Phase == EPhase::VerifyCancelled && Observe(*World, TEXT("03Cancelled")))
                    return Finish(Save->GetCampaignId() == CampaignId && Save->GetGeneration() == MenuGeneration,
                        TEXT("declining New Game retained campaign"));
                else if (Phase != EPhase::Menu && Phase != EPhase::NewConfirmation && Phase != EPhase::VerifyCancelled
                    && World->GetTimeSeconds() > 5.) return Finish(false, TEXT("unexpected return to menu"));
                continue;
            }
            if (Phase == EPhase::Menu) return Finish(false, TEXT("expected MainMenu entry"));
            auto* Controller = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
            auto* Pawn = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
            auto* Transition = World->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
            if (Pawn && State && Transition && Controller->IsSeamlessWorld() && Save->UsesIsolatedCampaignStorage())
                return TickWorld(*World, *Controller, *Pawn, *Transition, *Save, *State);
        }
        return true;
    }

private:
    FString LastView;
    double ReadyAt = 0.;
    TSet<FString> Captured;
    enum class EPhase { WaitPortal, QuitCheck, ExpectMenu, NewConfirmation, VerifyCancelled, PauseReport, Confirm, Cancel, Reopen, VerifyAbandon, SelectAbandon, RetryDeparture, Menu, Arrival, Outbound, ClaimEarly, ClaimShared, Resolve, Publish, Inbound, Acknowledge, VerifyResume };
    const FString Mode;
    const double StartedAt = FPlatformTime::Seconds();
    EPhase Phase = EPhase::Menu;
    FGuid CampaignId;
    int64 MenuGeneration = 0;
    int64 TerminalGeneration = 0;
    FGirlSaviorVisitKey MenuVisit;
    FGirlSaviorVisitKey Visit;
    TMap<FName, int32> Warehouse;
    FString PriorRoute;
    FString CheckpointDigest;
    TMap<FName, int32> PriorDeposits;
    bool bReturnCentered = false;
    bool bRetriedWrite = false;
    bool bResumeAfterPause = false;
    FGuid PreviousRun;
    bool bRepeat = false;
    void StopAt(const TCHAR* Boundary, UGirlSaviorCampaignSaveSubsystem& Save)
    {
        FString Target;
        if (!FParse::Value(FCommandLine::Get(), TEXT("Passage59Stop="), Target) || Target != Boundary) return;
        UE_LOG(LogPassage59, Display, TEXT("STOP59 boundary=%s campaign=%s generation=%lld run=%s visit=%d"),
            Boundary, *Save.GetCampaignId().ToString(), Save.GetGeneration(), *Visit.RunId.ToString(), Visit.Number);
        GLog->Flush();
        // The isolated parent kills only this child once the durable boundary is observed.
        for (int32 Wait = 0; Wait < 150; ++Wait) FPlatformProcess::Sleep(.1f);
        Finish(false, TEXT("parent did not interrupt fixture"));
    }
    const bool bExpectSuspension = FParse::Param(FCommandLine::Get(), TEXT("Passage59Suspended"));

    bool TickWorld(UWorld& World, AGirlSaviorCampPlayerController& Controller, AGirlSaviorCharacter& Pawn,
        UGirlSaviorExpeditionTransitionSubsystem& Transition, UGirlSaviorCampaignSaveSubsystem& Save,
        const FGirlSaviorCampaignState& State)
    {
        if (Transition.HasLiveFailure()) return Finish(false, TEXT("live transition failed"));
        const auto* Point = State.GetActiveExpeditionCheckpoint();
        const auto* Receipt = Save.GetPendingExpeditionResult();
        const auto& Path = Transition.GetPassagePath();
        const FVector Position = Pawn.GetActorLocation();
        const double Station = Path.Station(Position);
        AGirlSaviorExpeditionRoute* Route = nullptr;
        if (Transition.IsLiveActive())
        {
            for (TActorIterator<AGirlSaviorExpeditionRoute> It(&World); It; ++It)
            {
                if (It->GetBoundEncounter()) { Route = *It; break; }
            }
        }

        if (Phase == EPhase::Arrival)
        {
            Controller.SetAllowBackgroundViewportInputForTest(true);
            if (Mode == TEXT("Offer"))
            {
                auto* Hud = Cast<AGirlSaviorCombatHUD>(Controller.GetHUD());
                const auto* Choices = Hud ? Hud->GetExpeditionUpgradeChoiceWidget() : nullptr;
                if (!Route || !Choices || !Choices->IsInViewport() || !Observe(World, TEXT("02Offer"))) return true;
                const auto* Run = Route->GetBoundEncounter()->GetExpeditionUpgradeRun();
                return Finish(Point && Save.GetGeneration() == MenuGeneration && State.Visits.Active == MenuVisit
                    && CheckpointDigest == GirlSavior::Visits::CheckpointDigest(*Point)
                    && Run && Run->GetPendingOffer() && Run->GetPendingOffer()->CardIds == Point->Upgrades.PendingCardIds
                    && World.IsPaused(), TEXT("original upgrade cards held before controls"));
            }
            if (Mode == TEXT("Active") || Mode == TEXT("QuitMenu"))
            {
                if (!Route || !Route->GetBoundEncounter()->WantsCheckpointPauseInput()
                    || !World.IsPaused() || Controller.CanUseGameplayInput()) return true;
                if (!Point || MenuVisit != State.Visits.Active || Save.GetGeneration() != MenuGeneration
                    || Save.GetCampaignId() != CampaignId || CheckpointDigest != GirlSavior::Visits::CheckpointDigest(*Point))
                    return Finish(false, TEXT("active resume changed committed visit or bank"));
                if (!Observe(World, TEXT("02Pause"))) return true;
                if (Mode == TEXT("QuitMenu"))
                {
                    PressKey(EKeys::Tab);
                    PressKey(EKeys::Tab);
                    Phase = EPhase::QuitCheck;
                }
                else Phase = EPhase::VerifyResume;
                PressKey();
                return true;
            }
            if (!Transition.IsCampReady()) return true;
            if (Mode == TEXT("Story"))
            {
                if (Controller.GetCurrentPage() != EGirlSaviorCampPage::VisualNovel || !Observe(World, TEXT("02Story"))) return true;
                return Finish(Save.GetGeneration() == MenuGeneration && State.Story.Checkpoint.CurrentLineId == TEXT("C01_M01_Liora_D03"),
                    TEXT("saved scene and line"));
            }
            if (Mode == TEXT("SeedStory"))
            {
                const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
                    TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
                const FName Liora(TEXT("Liora"));
                FText Error;
                if (!Camp || !Camp->WeaponTable || Save.TryCommitHeroineRescues(*Camp->WeaponTable, Save.GetCampaignId(),
                    MakeArrayView(&Liora, 1), Error) != EGirlSaviorCampaignCommitResult::Applied)
                    return Finish(false, TEXT("scene setup"));
                FGirlSaviorStoryCheckpoint Scene;
                Scene.SceneId = TEXT("C01_M01");
                Scene.CurrentLineId = TEXT("C01_M01_Liora_D03");
                Scene.bLioraRescued = true;
                const FName Read[] = {TEXT("C01_M01_Liora_D01"), TEXT("C01_M01_Hero_D02"), TEXT("C01_M01_Liora_D03")};
                return Finish(Save.TrySaveStoryCheckpointForDirectResume(*Camp, Save.GetCampaignId(), Scene, {}, Read, Error)
                    == EGirlSaviorCampaignCommitResult::Applied, TEXT("seed saved scene"));
            }
            if (Mode == TEXT("Replace"))
                return Finish(Save.GetCampaignId() != CampaignId && !Point && !Receipt && State.Visits.Suspended.IsEmpty()
                    && State.Visits.Receipts.IsEmpty(), TEXT("clean replacement campaign"));
            if (Mode == TEXT("Report") || Mode == TEXT("Acknowledge"))
            {
                if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Results) return true;
                if (Save.GetGeneration() != MenuGeneration || Save.GetCampaignId() != CampaignId
                    || Point || !Receipt || !CheckReceipt(*Receipt))
                    return Finish(false, TEXT("cold report differs or rewrote campaign"));
                if (!Observe(World, TEXT("02Report"))) return true;
                if (Mode == TEXT("Report"))
                {
                    if (bResumeAfterPause) return Finish(true, TEXT("cold report survived pause"));
                    Phase = EPhase::PauseReport;
                    PressKey(EKeys::Escape);
                    return true;
                }
                StopAt(TEXT("BeforeAck"), Save);
                Warehouse = State.Warehouse;
                Phase = EPhase::Acknowledge;
                PressKey();
                return true;
            }
            if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Walking) return true;
            if (!Observe(World, TEXT("02Camp"))) return true;
            if (Point || Receipt || (MenuGeneration == 0 ? (Mode != TEXT("SeedPortal") && Save.GetGeneration() != 1)
                : Save.GetGeneration() != MenuGeneration || Save.GetCampaignId() != CampaignId))
                return Finish(false, TEXT("unexpected foreground or campaign after menu"));
            if (Mode == TEXT("Camp")) return Finish(!Receipt && !Point, TEXT("Camp with no pending result"));
            CampaignId = Save.GetCampaignId();
            const auto* Held = State.Visits.FindDoor(TEXT("ResourceGathering.Weapon"));
            if (bExpectSuspension && (!Held || Held->Checkpoint.Objective.CurrentCount != 1))
                return Finish(false, TEXT("source fixture lacks the saved 1/2 door"));
            if (Held)
            {
                Visit = Held->Visit;
                PriorRoute = GirlSavior::Visits::RouteDigest(Held->Checkpoint);
                const auto* Deposit = State.Visits.FindReceipt(Visit.RunId, Visit.Number, EGirlSaviorVisitEvent::Suspend);
                if (Deposit) PriorDeposits = Deposit->Materials;
            }
            Warehouse = State.Warehouse;
            Phase = EPhase::Outbound;
        }
        if (Save.GetCampaignId() != CampaignId) return Finish(false, TEXT("campaign changed"));
        if (Phase == EPhase::QuitCheck)
        {
            if (!Observe(World, TEXT("03QuitCheck"))) return true;
            PressKey(EKeys::Tab);
            Phase = EPhase::ExpectMenu;
            PressKey();
            return true;
        }
        if (Phase == EPhase::PauseReport)
        {
            if (Controller.GetCurrentPage() != EGirlSaviorCampPage::ResultsPause || !Observe(World, TEXT("03Pause"))) return true;
            if (!Receipt || Save.GetGeneration() != MenuGeneration) return Finish(false, TEXT("pause acknowledged report"));
            Phase = EPhase::Arrival;
            bResumeAfterPause = true;
            PressKey(EKeys::Escape);
            return true;
        }
        if (Phase == EPhase::VerifyResume)
        {
            if (!Controller.CanUseGameplayInput()) return true;
            if (FParse::Param(FCommandLine::Get(), TEXT("Passage62Claimed")))
            {
                if (!Point || !Route || !Route->GetBoundEncounter()) return Finish(false, TEXT("missing claimed route"));
                const auto* Gallery = Route->SideChallenges.FindByPredicate([](const auto& Entry)
                {
                    return Entry.GalleryTier == 1 && Entry.bSolved && Entry.Reward.IsValid() && Entry.GalleryBoard.IsValid();
                });
                if (!Gallery || !Gallery->GalleryBoard->GetView().bClaimed || !Gallery->Reward->InteractionVolume)
                    return Finish(false, TEXT("cold gallery or chest did not restore"));
                auto& Loot = Route->GetBoundEncounter()->GetExpeditionLoot();
                FText Error;
                const auto Before = Loot.GetBagState();
                if (!Loot.IsCacheOpened(Gallery->Reward->CacheId)
                    || !StageAt(Pawn, *Route, *Gallery->Reward->InteractionVolume)
                    || !Gallery->Reward->IsPawnInReach(Pawn) || Route->TryInteract(Pawn, Error)
                    || !Before.MaterialCounts.OrderIndependentCompareEqual(Loot.GetBagState().MaterialCounts)
                    || Before.IndividualFinds != Loot.GetBagState().IndividualFinds)
                    return Finish(false, TEXT("cold gallery duplicated reward or missed the chest"));
                UE_LOG(LogPassage59, Display, TEXT("PASSAGE62 cold gallery verified room=%s visit=%d"),
                    *Gallery->RoomId.ToString(), MenuVisit.Number);
            }
            return Finish(Point && State.Visits.Active == MenuVisit && Save.GetGeneration() == MenuGeneration,
                TEXT("active resume"));
        }
        if (Phase == EPhase::Acknowledge)
        {
            if (Receipt) return true;
            StopAt(TEXT("AfterAck"), Save);
            return Finish(State.Warehouse.OrderIndependentCompareEqual(Warehouse) && Save.GetGeneration() == MenuGeneration + 1,
                TEXT("acknowledged without new settlement"));
        }
        if (Phase == EPhase::Confirm || Phase == EPhase::Reopen)
        {
            if (Controller.GetCurrentPage() != EGirlSaviorCampPage::AbandonConfirmation) return true;
            if (!Observe(World, Phase == EPhase::Confirm ? TEXT("03Abandon") : TEXT("04Reopen"))) return true;
            const bool bCancel = Phase == EPhase::Confirm;
            Phase = bCancel ? EPhase::Cancel : EPhase::SelectAbandon;
            PressKey(bCancel ? EKeys::Escape : EKeys::Tab);
            return true;
        }
        if (Phase == EPhase::Cancel)
        {
            if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Walking) return true;
            if (!State.Visits.FindDoor(Visit.Door.DoorId) || MenuGeneration != Save.GetGeneration())
                return Finish(false, TEXT("cancel changed door"));
            if (Mode == TEXT("Cancel")) return Finish(true, TEXT("cancel retained suspended door"));
            Phase = EPhase::Reopen;
            PressKey(EKeys::R);
            return true;
        }
        if (Phase == EPhase::SelectAbandon)
        {
            Phase = EPhase::VerifyAbandon;
            PressKey();
            return true;
        }
        if (Phase == EPhase::VerifyAbandon)
        {
            if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Walking || !Observe(World, TEXT("05Abandoned"))) return true;
            return Finish(!Receipt && !State.Visits.FindDoor(Visit.Door.DoorId)
                && State.Warehouse.OrderIndependentCompareEqual(Warehouse) && Save.GetGeneration() == MenuGeneration + 1,
                TEXT("abandon removed only the suspended visit"));
        }
        if (Phase == EPhase::WaitPortal)
        {
            if (!Point || Point->Trigger != EGirlSaviorExpeditionCheckpointTrigger::BeforeRescueActivation) return true;
            return Finish(Point->Marker.MarkerId == TEXT("BeforeRescue") && Point->FrozenRescueChargeSeconds == 0.,
                TEXT("portal checkpoint"));
        }
        if (Phase == EPhase::Outbound)
        {
            if ((Mode == TEXT("Abandon") || Mode == TEXT("Cancel")) && !Transition.GetAbandonableDoorId().IsNone())
            {
                Phase = EPhase::Confirm;
                PressKey(EKeys::R);
                return true;
            }
            if (!Route && Station > 4960.) StopAt(TEXT("Outbound"), Save);
            if (!Route || !Point || Route->GetBoundEncounter()->GetRunState() != EGirlSaviorRunState::Active)
                return MoveAlong(Controller, Position, Path.FloorAt(Station + 115.)) || Finish(false, TEXT("move binding"));
            if (Transition.IsExchangingGateway()) return true;
            if (bRepeat) return Finish(State.Visits.Active.Number == 1 && State.Visits.Active.RunId != PreviousRun
                && Point->Objective.CurrentCount == 0 && !Receipt, TEXT("fresh repeat starts at zero"));
            if (Mode == TEXT("SeedPortal"))
            {
                const auto* Portal = Route->RescuePortal.Get();
                FText Error;
                if (!Portal || !Portal->InteractionVolume || !StageAt(Pawn, *Route, *Portal->InteractionVolume)
                    || !Route->TryInteract(Pawn, Error)) return Finish(false, TEXT("portal interaction"));
                Phase = EPhase::WaitPortal;
                return true;
            }
            if (Mode == TEXT("SeedSpur") || Mode == TEXT("SeedOffer"))
                return SeedBranch(World, *Route->GetBoundEncounter(), *Point, Mode == TEXT("SeedOffer"));
            if (Point->Objective.TargetCount != 2 || !State.Visits.Active.RunId.IsValid()
                || (Visit.RunId.IsValid() && (Visit.RunId != State.Visits.Active.RunId
                    || Visit.Number + 1 != State.Visits.Active.Number || PriorRoute != GirlSavior::Visits::RouteDigest(*Point))))
                return Finish(false, TEXT("wrong gathering route or visit"));
            Visit = State.Visits.Active;
            StopAt(TEXT("Admitted"), Save);
            if (Mode == TEXT("SeedActive")) return Finish(true, TEXT("committed active fixture"));
            Phase = Point->Objective.CurrentCount == 0 ? EPhase::ClaimEarly : EPhase::ClaimShared;
        }

        if (Phase == EPhase::ClaimEarly || Phase == EPhase::ClaimShared)
        {
            if (!Route || !Point) return Finish(false, TEXT("missing active route"));
            const bool bEarly = Phase == EPhase::ClaimEarly;
            if (!Observe(World, bEarly ? TEXT("03Entry") : TEXT("04Claimed"))) return true;
            const FName Id = bEarly ? Point->ResourceGatheringEarlyTargetCacheId : Point->ResourceGatheringSharedTargetCacheId;
            const auto* Cache = Route->LootCaches.FindByPredicate([Id](const auto& Entry)
                { return Entry && Entry->CacheId == Id; });
            FText Error;
            if (!Cache || !(*Cache)->InteractionVolume || !StageAt(Pawn, *Route, *(*Cache)->InteractionVolume)
                || !Route->TryInteract(Pawn, Error))
            {
                UE_LOG(LogPassage59, Error, TEXT("cache=%s error=%s"), *Id.ToString(), *Error.ToString());
                return Finish(false, TEXT("cache interaction"));
            }
            Phase = bEarly && Mode != TEXT("Death") ? EPhase::ClaimShared : EPhase::Resolve;
            return true;
        }

        if (Phase == EPhase::Resolve)
        {
            if (!Route || !Point) return Finish(false, TEXT("missing active route at terminal resolve"));
            if (!Observe(World, TEXT("05Objective"))) return true;
            if (Mode == TEXT("Death") || Mode == TEXT("Race"))
            {
                if (Mode == TEXT("Race"))
                {
                    const auto* Exit = Route->EarlyExtraction.Get();
                    FText Error;
                    if (!Exit || !Exit->InteractionVolume || !StageAt(Pawn, *Route, *Exit->InteractionVolume)
                        || !Route->TryInteract(Pawn, Error)) return Finish(false, TEXT("race could not queue exit"));
                }
                auto* Receiver = Pawn.GetDamageReceiver();
                FGirlSaviorDamageSpec Hit;
                Hit.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
                Hit.SourceFaction = EGirlSaviorFaction::Enemy;
                Hit.Physical = 100000.f;
                Hit.Cause = FText::FromString(TEXT("Снаряд стрелка"));
                if (!Receiver || !Receiver->ResolveDamage(Hit).bKilled)
                    return Finish(false, TEXT("lethal damage rejected"));
            }
            else
            {
                if (!Point->Objective.bCompleted) return true;
                if (Mode == TEXT("Lost")) Save.LoseNextVisitReadbackForTest();
                if (Mode == TEXT("Write") && !bRetriedWrite) Save.SetBankWriteFailureForTests(CampaignId, true);
                const auto* Exit = Mode == TEXT("Final") ? Route->FinalExtraction.Get() : Route->EarlyExtraction.Get();
                FText Error;
                if (!Exit || !Exit->InteractionVolume || !StageAt(Pawn, *Route, *Exit->InteractionVolume)
                    || !Route->TryInteract(Pawn, Error))
                {
                    UE_LOG(LogPassage59, Error, TEXT("completed early exit: %s"), *Error.ToString());
                    return Finish(false, TEXT("terminal interaction"));
                }
            }
            StopAt(TEXT("BeforeTerminal"), Save);
            Phase = EPhase::Publish;
            return true;
        }

        if (Phase == EPhase::Publish)
        {
            if (!Receipt && Mode == TEXT("Write") && !bRetriedWrite && Observe(World, TEXT("05Failed")))
            {
                if (!Point || Save.HasUncertainWrite() || !Warehouse.OrderIndependentCompareEqual(State.Warehouse))
                    return Finish(false, TEXT("failed settlement changed state"));
                Save.SetBankWriteFailureForTests(CampaignId, false);
                bRetriedWrite = true;
                PressKey();
                return true;
            }
            if (!Receipt || Save.HasUncertainWrite()) return true;
            StopAt(TEXT("AfterTerminal"), Save);
            const auto* Settlement = State.Visits.FindReceipt(Visit.RunId, Visit.Number, EGirlSaviorVisitEvent::Settle);
            if (Point || !Settlement || Receipt->RunId != Visit.RunId || State.Visits.FindDoor(Visit.Door.DoorId)
                || !CheckReceipt(*Receipt)
                || (Receipt->Outcome == EGirlSaviorExpeditionOutcome::Defeated) != (Mode == TEXT("Death") || Mode == TEXT("Race"))
                || (Mode == TEXT("Final") && Receipt->Report.Request.Ending != EGirlSaviorExpeditionEnding::FinalExit)
                || (Mode == TEXT("Success") && (!Receipt->Report.Request.Objective.bCompleted
                    || Receipt->Report.Request.Ending != EGirlSaviorExpeditionEnding::EarlyExit)))
                return Finish(false, TEXT("terminal publication mismatch"));
            TMap<FName, int32> DisplayedDeposits;
            for (const auto& Row : Receipt->Report.PriorDeposits)
            {
                if (!Row.MaterialId.IsNone()) DisplayedDeposits.FindOrAdd(Row.MaterialId) += Row.OriginalCount;
            }
            if (!DisplayedDeposits.OrderIndependentCompareEqual(PriorDeposits))
                return Finish(false, TEXT("report prior deposits changed"));
            for (const auto& Row : Receipt->ResourceCredits) Warehouse.FindOrAdd(Row.Key) += Row.Value;
            if (!State.Warehouse.OrderIndependentCompareEqual(Warehouse))
                return Finish(false, TEXT("terminal stock differs from original stock plus terminal credits"));
            TerminalGeneration = Save.GetGeneration();
            UE_LOG(LogPassage59, Display, TEXT("published campaign=%s run=%s door=%s visit=%d generation=%lld rows=%d prior=%d"),
                *CampaignId.ToString(), *Visit.RunId.ToString(), *Visit.Door.DoorId.ToString(), Visit.Number,
                TerminalGeneration, Receipt->Report.Request.BagRows.Num(), Receipt->Report.PriorDeposits.Num());
            Phase = EPhase::Inbound;
        }
        if (Controller.GetCurrentPage() == EGirlSaviorCampPage::Results)
        {
            if (!Observe(World, TEXT("06Result"))) return true;
            if (Mode == TEXT("Repeat"))
            {
                PreviousRun = Visit.RunId;
                bRepeat = true;
                Phase = EPhase::Outbound;
                PressKey();
                return true;
            }
            return Finish(Transition.IsCampReady() && Receipt && Save.GetGeneration() == TerminalGeneration
                && (Mode == TEXT("Death") || Mode == TEXT("Race") || Transition.GetReturnCount() > 0),
                TEXT("terminal Camp report"));
        }
        if (Station < 5000. && Station > 3000.) StopAt(TEXT("Inbound"), Save);
        if (Mode == TEXT("Death") || Mode == TEXT("Race") || Transition.IsExchangingGateway()) return true;
        const FVector Center = Path.Gateway.TransformPosition(FVector(7700., 245., 0.));
        if (FVector::DistSquared2D(Position, Center) <= FMath::Square(85.)) bReturnCentered = true;
        const FVector Target = bReturnCentered ? Path.FloorAt(FMath::Min(7550., Station - 115.)) : Center;
        return MoveAlong(Controller, Position, Target) || Finish(false, TEXT("return move binding"));
    }
};

const FDelegateHandle StartTerminalWalk = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    if (!FParse::Param(CommandLine, TEXT("Passage59Walk"))) return;
    FString Mode;
    FString ProfileText;
    FString UserDir;
    FGuid Profile;
    if (!FParse::Value(CommandLine, TEXT("Passage59Mode="), Mode)
        || (Mode != TEXT("Success") && Mode != TEXT("Death") && Mode != TEXT("SeedActive") && Mode != TEXT("Active")
            && Mode != TEXT("Report") && Mode != TEXT("Acknowledge") && Mode != TEXT("Final")
            && Mode != TEXT("Abandon") && Mode != TEXT("Cancel") && Mode != TEXT("Repeat")
            && Mode != TEXT("Camp") && Mode != TEXT("Race") && Mode != TEXT("Write") && Mode != TEXT("Lost")
            && Mode != TEXT("SeedSpur") && Mode != TEXT("SeedOffer") && Mode != TEXT("Offer") && Mode != TEXT("SeedPortal")
            && Mode != TEXT("SeedStory") && Mode != TEXT("Story") && Mode != TEXT("QuitMenu")
            && Mode != TEXT("CancelNew") && Mode != TEXT("Replace"))
        || !FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), ProfileText)
        || !FGuid::ParseExact(ProfileText, EGuidFormats::Digits, Profile) || !Profile.IsValid()
        || !FParse::Value(CommandLine, TEXT("UserDir="), UserDir) || UserDir.IsEmpty() || FPaths::IsRelative(UserDir)
        || !FPaths::IsSamePath(FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir()), UserDir)
        || FPaths::IsSamePath(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()), UserDir))
    {
        Finish(false, TEXT("valid mode and isolated profile with absolute user directory required"));
        return;
    }
    const auto Probe = MakeShared<FTerminalWalk>(MoveTemp(Mode));
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
});
}

#endif
