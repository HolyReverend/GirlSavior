#if WITH_EDITOR || UE_BUILD_DEVELOPMENT

#include "Algo/Compare.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Containers/UnrealString.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlates.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogGeneratedExpeditionProbe, Log, All);

namespace
{
const TCHAR CampMap[] = TEXT("/Game/Maps/TestMaps/CampPrototype");
const TCHAR GeneratedMap[] = TEXT("/Game/Maps/TestMaps/RescueLioraGenerated");
const TCHAR AuthoredMap[] = TEXT("/Game/Maps/TestMaps/RescueLiora");
const TCHAR PuzzleGateMap[] = TEXT("/Game/Maps/TestMaps/RescueLioraPuzzleGate");
const TCHAR PuzzleSideMap[] = TEXT("/Game/Maps/TestMaps/RescueLioraPuzzleSide");
const TCHAR CheckpointRoundTripFlag[] = TEXT("GirlSaviorWitnessCheckpointRoundTrip");

bool MatchesMap(const UWorld& World, const TCHAR* Package)
{
    return UWorld::RemovePIEPrefix(World.GetPackage()->GetName()) == Package;
}

bool Finish(bool bPassed, const FString& Details)
{
    UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_14C_%s %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), *Details);
    FString StartupScenario;
    if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbe="), StartupScenario))
    {
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
    }
    return false;
}

AGirlSaviorExpeditionTable* FindExpeditionTable(UWorld& World)
{
    for (TActorIterator<AGirlSaviorExpeditionTable> It(&World); It; ++It)
    {
        return *It;
    }
    return nullptr;
}

bool ReadCheckpointBanks(TArray<uint8>& BankA, TArray<uint8>& BankB)
{
    FString Profile;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Profile)) { return false; }
    FGuid ProfileId;
    if (!FGuid::ParseExact(Profile, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid()) { return false; }
    const FString Base = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"),
        TEXT("CampaignTest_") + ProfileId.ToString(EGuidFormats::Digits));
    const bool bReadA = FFileHelper::LoadFileToArray(BankA, *(Base + TEXT("_A.sav")), FILEREAD_Silent);
    const bool bReadB = FFileHelper::LoadFileToArray(BankB, *(Base + TEXT("_B.sav")), FILEREAD_Silent);
    return bReadA || bReadB;
}

bool MoveWitnessOutOfShelter(UWorld& World, AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
    const FVector& Spawn)
{
    const auto* Route = Encounter.GetBoundExpeditionRoute();
    const auto* Entry = Route ? Route->GetEntryRoom() : nullptr;
    if (!Entry) { return false; }
    const auto* Capsule = Hero.GetCapsuleComponent();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(CheckpointEntryWitness), false, &Hero);
    const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
    const auto Channel = Capsule->GetCollisionObjectType();
    const auto Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
    for (int32 Distance = 150; Distance <= 1800; Distance += 150)
    {
        for (int32 Angle = 0; Angle < 360; Angle += 45)
        {
            FVector Destination = Spawn + FVector::ForwardVector.RotateAngleAxis(Angle, FVector::UpVector) * Distance;
            FHitResult Floor;
            if (!Entry->ContainsPoint(Destination)
                || !World.LineTraceSingleByChannel(Floor, Destination, Destination - FVector(0, 0, 150), Channel, Query, Responses)
                || Floor.ImpactNormal.Z < 0.7)
            {
                continue;
            }
            Destination.Z = Floor.ImpactPoint.Z + HalfHeight + 2.0;
            if (Encounter.CrossesSafeAreaWithCapsule(Destination, Destination, Radius, HalfHeight)
                || World.OverlapBlockingTestByChannel(Destination, FQuat::Identity, Channel, Shape, Query, Responses))
            {
                continue;
            }
            return Hero.SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics);
        }
    }
    return false;
}

enum class ECheckpointRoundTripPhase : uint8
{
    FreshLaunch,
    PlayInEntry,
    ReturnToCamp,
    Restore,
    Hold,
    Release
};

struct FTableLaunchProbe
{
    TWeakObjectPtr<UGameInstance> Instance;
    TWeakObjectPtr<UWorld> OriginalCamp;
    TWeakObjectPtr<UWorld> FreshExpedition;
    TWeakObjectPtr<UWorld> ResumedExpedition;
    FString Expected;
    double DeadlineSeconds = 0.0;
    double RejectCheckSeconds = 0.0;
    double GeneratedHoldSinceSeconds = 0.0;
    bool bSawRecovery = false;
    bool bSawInitialHold = false;
    int32 ExpectedPathLength = 0;
    FString ExpectedPuzzleRole;
    TArray<FName> DraftAbilities;
    TArray<FName> UnlockedWeapons;
    TArray<FName> RescuedHeroines;
    TMap<FName, int32> Warehouse;
    int32 ExpeditionReceipts = 0;
    int32 RescueReceipts = 0;
    bool bCheckpointRoundTrip = false;
    ECheckpointRoundTripPhase CheckpointPhase = ECheckpointRoundTripPhase::FreshLaunch;
    FGirlSaviorExpeditionCheckpoint InitialCheckpoint;
    FGuid CheckpointCampaignId;
    int64 CheckpointGeneration = 0;
    FVector FreshSpawn = FVector::ZeroVector;
    FVector HeldSpawn = FVector::ZeroVector;
    double HoldStartedSeconds = 0.0;
    double HeldWorldSeconds = 0.0;
    double ObservedHoldSeconds = 0.0;
    TArray<uint8> InitialBankA;
    TArray<uint8> InitialBankB;
    bool bSawInvalidContentRejection = false;

    bool CampaignProgressMatches(const FGirlSaviorCampaignState& State) const
    {
        return State.UnlockedWeaponIds == UnlockedWeapons && State.RescuedHeroineIds == RescuedHeroines
            && State.Warehouse.OrderIndependentCompareEqual(Warehouse)
            && State.ExpeditionReceipts.Num() == ExpeditionReceipts && State.RescueObjectiveReceipts.Num() == RescueReceipts;
    }

    bool StartCheckpointRoundTrip(UWorld& World, UGirlSaviorExpeditionSessionSubsystem& Session,
        const UGirlSaviorCampaignSaveSubsystem& Campaign, AGirlSaviorCombatEncounter& Encounter,
        const AGirlSaviorPlayerController& Controller, FGuid RunId)
    {
        const auto* State = Campaign.GetCommittedCampaignState();
        const auto* Checkpoint = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
        auto* Hero = Encounter.GetHero();
        if (!Checkpoint || !Checkpoint->IsStructurallyValid() || Checkpoint->RunId != RunId
            || Checkpoint->RecordVersion != FGirlSaviorExpeditionCheckpoint::CurrentRecordVersion
            || Checkpoint->Trigger != EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch
            || Checkpoint->Marker.MarkerId.IsNone() || Session.GetVerifiedCheckpoint(World) != Checkpoint
            || !Hero || Controller.GetPawn() != Hero || Campaign.GetGeneration() <= 0)
        {
            return Finish(false, TEXT("Fresh Table launch did not verify an initial checkpoint for the possessed hero."));
        }

        InitialCheckpoint = *Checkpoint;
        CheckpointCampaignId = Campaign.GetCampaignId();
        CheckpointGeneration = Campaign.GetGeneration();
        FreshExpedition = &World;
        FreshSpawn = Hero->GetActorLocation();
        if (!ReadCheckpointBanks(InitialBankA, InitialBankB) || !MoveWitnessOutOfShelter(World, Encounter, *Hero, FreshSpawn))
        {
            return Finish(false, TEXT("The witness could not read the initial bank and position the hero outside the entry shelter."));
        }
        CheckpointPhase = ECheckpointRoundTripPhase::PlayInEntry;
        return true;
    }

    bool TickCheckpointRoundTrip(UWorld& World, UGirlSaviorExpeditionSessionSubsystem& Session,
        const UGirlSaviorCampaignSaveSubsystem& Campaign, const FGirlSaviorCampaignState* State)
    {
        const auto* Checkpoint = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
        if (!Checkpoint || Campaign.GetCampaignId() != CheckpointCampaignId
            || Campaign.GetGeneration() != CheckpointGeneration || !Checkpoint->MatchesIntent(InitialCheckpoint))
        {
            return Finish(false, TEXT("The verified campaign or checkpoint changed during leave, restore or release."));
        }

        if (CheckpointPhase == ECheckpointRoundTripPhase::PlayInEntry)
        {
            if (&World != FreshExpedition.Get()) { return Finish(false, TEXT("The active-play witness lost its world.")); }
            auto* Controller = Cast<AGirlSaviorPlayerController>(World.GetFirstPlayerController());
            TActorIterator<AGirlSaviorCombatEncounter> Encounter(&World);
            if (!Encounter || !Controller) { return true; }
            if (Encounter->GetRunState() != EGirlSaviorRunState::Active) { return true; }
            auto* Hero = Encounter->GetHero();
            if (!Hero || !Hero->GetDamageReceiver()->TryRestoreExpeditionHealth(InitialCheckpoint.Hero.Health - 13.0)
                || !Encounter->TryOpenCheckpointPause() || !World.IsPaused() || Controller->GetGameplayInputAvailable())
            {
                return Finish(false, TEXT("The active encounter could not be paused with unsaved health loss."));
            }
            Encounter->ExitCheckpointToCamp();
            if (!Session.IsReturnPendingFrom(World)) { return Finish(false, TEXT("The checkpoint exit did not schedule Camp travel.")); }
            CheckpointPhase = ECheckpointRoundTripPhase::ReturnToCamp;
            return true;
        }

        if (CheckpointPhase == ECheckpointRoundTripPhase::ReturnToCamp)
        {
            if (&World == FreshExpedition.Get()) { return true; }
            auto* Camp = Cast<AGirlSaviorCampPlayerController>(World.GetFirstPlayerController());
            if (!MatchesMap(World, CampMap) || &World == OriginalCamp.Get() || !Camp)
            {
                return Finish(false, TEXT("Checkpoint exit did not arrive in a new Camp world."));
            }
            if (!Camp->GetPawn() || Camp->GetCurrentPage() != EGirlSaviorCampPage::Walking)
            {
                return true;
            }
            auto* Table = FindExpeditionTable(World);
            if (!Table) { return Finish(false, TEXT("The returned Camp has no Expedition Table.")); }
            Camp->SetAllowBackgroundViewportInputForTest(true);
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            if (!Camp->CanUseGameplayInput()) { return true; }
            Table->Interact(*Camp);
            if (Camp->GetCurrentPage() != EGirlSaviorCampPage::ContinueExpedition)
            {
                return Finish(false, TEXT("The returned Camp Table did not offer Continue."));
            }
            const auto* Catalog = Table->GetCatalog();
            auto* MissingCatalog = Catalog ? DuplicateObject(Catalog, GetTransientPackage()) : nullptr;
            if (!MissingCatalog) { return Finish(false, TEXT("The witness could not prepare the isolated missing-content request.")); }
            MissingCatalog->ExpeditionCatalog = nullptr;
            FText Error;
            TArray<uint8> BankA;
            TArray<uint8> BankB;
            bSawInvalidContentRejection = !Session.RequestResume(World, *MissingCatalog, CheckpointCampaignId,
                InitialCheckpoint.RunId, CheckpointGeneration, Error) && !Session.IsLaunchPendingFrom(World)
                && !Error.IsEmpty() && ReadCheckpointBanks(BankA, BankB) && BankA == InitialBankA && BankB == InitialBankB;
            if (!bSawInvalidContentRejection)
            {
                return Finish(false, TEXT("Missing resume content did not preserve the verified banks."));
            }
            Camp->RequestResume();
            if (!Session.IsLaunchPendingFrom(World))
            {
                return Finish(false, TEXT("Table Continue did not schedule trusted resume."));
            }
            CheckpointPhase = ECheckpointRoundTripPhase::Restore;
            return true;
        }

        if (MatchesMap(World, CampMap))
        {
            return CheckpointPhase == ECheckpointRoundTripPhase::Restore
                || Finish(false, TEXT("The restored expedition returned to Camp before the witness could finish."));
        }
        if (&World == FreshExpedition.Get()
            || !MatchesMap(World, *InitialCheckpoint.DestinationMap.GetLongPackageName()))
        {
            return Finish(false, TEXT("Resume did not travel to a new world at the committed destination."));
        }
        auto* Controller = Cast<AGirlSaviorPlayerController>(World.GetFirstPlayerController());
        AGirlSaviorCombatEncounter* Encounter = nullptr;
        for (TActorIterator<AGirlSaviorCombatEncounter> It(&World); It; ++It)
        {
            Encounter = *It;
            break;
        }
        if (!Controller || !Encounter) { return true; }
        if (Encounter->GetRunState() == EGirlSaviorRunState::Recovery)
        {
            return Finish(false, TEXT("Resumed checkpoint went to recovery."));
        }
        if (!Session.IsExpeditionActive(World, InitialCheckpoint.RunId)) { return true; }
        const auto* Hero = Encounter->GetHero();
        if (!Hero || Controller->GetPawn() != Hero || Session.GetActiveRunId(World) != InitialCheckpoint.RunId)
        {
            return Finish(false, TEXT("Resume did not bind the same run to the possessed hero."));
        }
        if (CheckpointPhase == ECheckpointRoundTripPhase::Restore)
        {
            ResumedExpedition = &World;
            HeldSpawn = Hero->GetActorLocation();
            HeldWorldSeconds = World.GetTimeSeconds();
            HoldStartedSeconds = FPlatformTime::Seconds();
            CheckpointPhase = ECheckpointRoundTripPhase::Hold;
            if (!HeldSpawn.Equals(FreshSpawn, 3.0)
                || Hero->GetDamageReceiver()->GetHealth() != InitialCheckpoint.Hero.Health)
            {
                return Finish(false, FString::Printf(TEXT("Restored spawn or health differs: fresh=%s restored=%s"),
                    *FreshSpawn.ToString(), *HeldSpawn.ToString()));
            }
        }
        if (&World != ResumedExpedition.Get())
        {
            return Finish(false, TEXT("Checkpoint witness lost the resumed world."));
        }
        if (CheckpointPhase == ECheckpointRoundTripPhase::Hold)
        {
            if (!World.IsPaused() || Controller->GetGameplayInputAvailable() || World.GetTimeSeconds() != HeldWorldSeconds
                || !Hero->GetActorLocation().Equals(HeldSpawn, KINDA_SMALL_NUMBER))
            {
                return Finish(false, TEXT("The restored hero, world time or input advanced while the checkpoint was held."));
            }
            ObservedHoldSeconds = FPlatformTime::Seconds() - HoldStartedSeconds;
            if (ObservedHoldSeconds < 1.0) { return true; }
            Encounter->ContinueCheckpointPause();
            if (World.IsPaused() || !Controller->GetGameplayInputAvailable())
            {
                return Finish(false, TEXT("Continue did not release world time and gameplay input."));
            }
            Encounter->ContinueCheckpointPause();
            CheckpointPhase = ECheckpointRoundTripPhase::Release;
            return true;
        }
        if (World.IsPaused() || !Controller->GetGameplayInputAvailable())
        {
            return Finish(false, TEXT("A duplicate Continue changed the released state."));
        }
        if (World.GetTimeSeconds() <= HeldWorldSeconds) { return true; }

        const FString Details = FString::Printf(
            TEXT("scenario=%s run=%s revision=%d generation=%lld marker=%s spawn=%s held=%.3fs health=%g invalidContentBankMatch=%d"),
            *Expected, *InitialCheckpoint.RunId.ToString(EGuidFormats::Digits), InitialCheckpoint.RecordVersion,
            CheckpointGeneration, *InitialCheckpoint.Marker.MarkerId.ToString(), *HeldSpawn.ToString(), ObservedHoldSeconds,
            Hero->GetDamageReceiver()->GetHealth(), bSawInvalidContentRejection);
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_17D_PASS %s"), *Details);
        return Finish(true, Details);
    }

    bool Tick()
    {
        if (!Instance.IsValid() || FPlatformTime::Seconds() >= DeadlineSeconds)
        {
            return Finish(false, FString::Printf(TEXT("scenario=%s timed out"), *Expected));
        }
        auto* World = Instance->GetWorld();
        if (!World || !World->GetFirstPlayerController())
        {
            return true;
        }
        auto* Session = Instance->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
        auto* Profile = Instance->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
        const auto* Campaign = Profile ? Profile->GetCampaignSave() : nullptr;
        if (!Session || !Campaign || Campaign->GetPendingExpeditionResult())
        {
            return Finish(false, TEXT("Missing session/campaign or an unexpected settlement."));
        }
        const auto* State = Campaign->GetCommittedCampaignState();
        if (State && !CampaignProgressMatches(*State))
        {
            return Finish(false, TEXT("Setup changed the committed warehouse, roster, unlocks or receipt counts."));
        }
        if (CheckpointPhase != ECheckpointRoundTripPhase::FreshLaunch)
        {
            return TickCheckpointRoundTrip(*World, *Session, *Campaign, State);
        }
        if (Expected == TEXT("Reject"))
        {
            if (FPlatformTime::Seconds() < RejectCheckSeconds) { return true; }
            const auto* Controller = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
            return Finish(World == OriginalCamp.Get() && Controller && Controller->GetCurrentPage() == EGirlSaviorCampPage::Preparation
                && State && Controller->GetDraft().GetMissionId() == TEXT("Rescue.Liora") && Controller->GetModalWidget()
                && Algo::Compare(DraftAbilities, Controller->GetDraft().GetAbilityIds())
                && !Session->IsLaunchPendingFrom(*World), TEXT("preflight rejection and retained preparation draft"));
        }
        if (MatchesMap(*World, CampMap))
        {
            return bSawRecovery && State ? Finish(true, TEXT("ready failure returned to Camp with no settlement")) : true;
        }

        const bool bPuzzleFallback = Expected == TEXT("PuzzleFallback");
        const bool bSideWitness = Expected == TEXT("PuzzleSideWitness");
        const bool bExpectedGenerated = Expected != TEXT("Fallback") && Expected != TEXT("Authored") && !bPuzzleFallback && !bSideWitness;
        const TCHAR* ExpectedMap = bPuzzleFallback ? PuzzleGateMap : bSideWitness ? PuzzleSideMap : bExpectedGenerated ? GeneratedMap : AuthoredMap;
        if (!MatchesMap(*World, ExpectedMap))
        {
            return Finish(false, TEXT("Destination does not match the test scenario."));
        }
        const auto* Controller = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
        bSawInitialHold |= bExpectedGenerated && Controller && !Controller->GetGameplayInputAvailable();
        if (bSawInitialHold && GeneratedHoldSinceSeconds == 0.0)
        {
            GeneratedHoldSinceSeconds = FPlatformTime::Seconds();
        }
        AGirlSaviorCombatEncounter* Encounter = nullptr;
        for (TActorIterator<AGirlSaviorCombatEncounter> It(World); It; ++It)
        {
            Encounter = *It;
            break;
        }
        if (!Encounter || !Controller)
        {
            return true;
        }
        const FGuid RunId = Session->GetActiveRunId(*World);
        if (Expected == TEXT("Recovery") || Expected == TEXT("Timeout"))
        {
            if (RunId.IsValid() && Session->IsExpeditionActive(*World, RunId))
            {
                return Finish(false, TEXT("The failing fixture admitted gameplay."));
            }
            if (Encounter->GetRunState() != EGirlSaviorRunState::Recovery) { return true; }
            if (Controller->GetGameplayInputAvailable() || !Encounter->Rooms.IsEmpty() || bSawRecovery)
            {
                return Finish(false, TEXT("Recovery left generated gameplay or partial rooms active."));
            }
            const double HeldSeconds = FPlatformTime::Seconds() - GeneratedHoldSinceSeconds;
            if (Expected == TEXT("Timeout") && (!bSawInitialHold || HeldSeconds < 9.0 || HeldSeconds >= 15.0))
            {
                return Finish(false, FString::Printf(TEXT("Expected the local readiness deadline, held %.3f seconds."), HeldSeconds));
            }
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Scenario=%s held input %.3f seconds before recovery."), *Expected, HeldSeconds);
            FText Error;
            bSawRecovery = Encounter->ReturnToCamp(Error);
            return bSawRecovery || Finish(false, Error.ToString());
        }

        if (Encounter->GetRunState() == EGirlSaviorRunState::Recovery)
        {
            return Finish(false, TEXT("The claimant reached setup recovery instead of gameplay."));
        }
        if (!RunId.IsValid() || !Session->IsExpeditionActive(*World, RunId)) { return true; }
        if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWitnessPermanentBuild")))
        {
            const auto* Hero = Encounter->GetHero();
            const auto* Vitals = Hero ? Hero->GetDamageReceiver() : nullptr;
            if (!Vitals || !Vitals->HasVitals())
            {
                return Finish(false, TEXT("The settled launch has no bound hero vitals."));
            }
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_16D_LAUNCH run=%s health=%.4f maxHealth=%.4f"),
                *RunId.ToString(EGuidFormats::Digits), Vitals->GetHealth(), Vitals->GetMaxHealth());
        }

        auto* Route = Encounter->GetBoundExpeditionRoute();
        if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWitnessCombatCheckpointCapture")))
        {
            FGirlSaviorExpeditionCheckpoint Checkpoint;
            FText CheckpointError;
            if (!Encounter->StageRouteCheckpoint(EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch, nullptr, Checkpoint, CheckpointError)
                || !Encounter->StageCombatCheckpoint(Checkpoint, CheckpointError))
            {
                return Finish(false, FString::Printf(TEXT("Combat checkpoint capture failed: %s"), *CheckpointError.ToString()));
            }
            UE_LOG(LogGeneratedExpeditionProbe, Display,
                TEXT("GIRLSAVIOR_17C_CAPTURE run=%s revision=%d health=%.2f weapons=%d support=%d enemies=%d"),
                *RunId.ToString(EGuidFormats::Digits), Checkpoint.RecordVersion, Checkpoint.Hero.Health,
                Checkpoint.Hero.WeaponSlots.Num(), Checkpoint.SupportSlots.Num(), Checkpoint.Combat.Enemies.Num());
        }
        if (Expected == TEXT("Authored"))
        {
            const bool bAuthoredRouteAdmitted = Route && Route->GetEntryRoom() && Encounter->Rooms.Num() == 13
                && Controller->GetGameplayInputAvailable();
            if (bAuthoredRouteAdmitted && bCheckpointRoundTrip)
            {
                return StartCheckpointRoundTrip(*World, *Session, *Campaign, *Encounter, *Controller, RunId);
            }
            return Finish(bAuthoredRouteAdmitted, TEXT("default authored Liora route admitted through the Table"));
        }
        FGirlSaviorExpeditionLayoutRecord Record;
        FString Json;
        FString Error;
        if (!Route || !Route->GetEntryRoom() || !Controller->GetGameplayInputAvailable()
            || (bExpectedGenerated && !bSawInitialHold)
            || !FFileHelper::LoadFileToString(Json, *GirlSavior::ExpeditionAssembly::GetDevelopmentLayoutRecordPath(RunId))
            || !GirlSavior::ExpeditionAssembly::TryDeserializeLayoutRecord(Json, Record, Error))
        {
            return Finish(false, FString::Printf(TEXT("Missing admitted route, input release or record. %s"), *Error));
        }
        const auto PuzzleRole = Record.Layout.Puzzle.IsSet() ? Record.Layout.Puzzle->Role : EGirlSaviorExpeditionPuzzleRole::None;
        const FString PuzzleRoleName = StaticEnum<EGirlSaviorExpeditionPuzzleRole>()->GetNameStringByValue(int64(PuzzleRole));
        const bool bRecordMatches = Record.RunId == RunId && Record.EntryRoomId == Route->GetEntryRoom()->RoomId
            && Record.Layout.Rooms.Num() == Encounter->Rooms.Num() && Record.bAuthoredFallback != bExpectedGenerated
            && (ExpectedPathLength == 0 || Record.Layout.PathLength == ExpectedPathLength)
            && (ExpectedPuzzleRole.IsEmpty() || ExpectedPuzzleRole == PuzzleRoleName)
            && (!bPuzzleFallback || (PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Blocking && IsValid(Route->FixedPuzzle.Get())))
            && (!bSideWitness || (PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Side && IsValid(Route->FixedSidePuzzle.Get())));
        if (bRecordMatches && bCheckpointRoundTrip)
        {
            return StartCheckpointRoundTrip(*World, *Session, *Campaign, *Encounter, *Controller, RunId);
        }
        return Finish(bRecordMatches, FString::Printf(TEXT("scenario=%s run=%s path=%d rooms=%d heldBeforeCommit=%d currentWeapons=%d puzzle=%s"),
            *Expected, *RunId.ToString(EGuidFormats::Digits), Record.Layout.PathLength, Record.Layout.Rooms.Num(), bSawInitialHold,
            Profile->GetUnlockedWeaponIds().Num(), *PuzzleRoleName));
    }
};

void StartTableProbe(const TArray<FString>& Args, UWorld* World)
{
    auto* Camp = World ? Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController()) : nullptr;
    auto* Instance = World ? World->GetGameInstance() : nullptr;
    auto* Profile = Instance ? Instance->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>() : nullptr;
    const auto* Campaign = Profile ? Profile->GetCampaignSave() : nullptr;
    auto* Table = World ? FindExpeditionTable(*World) : nullptr;
    if (!Camp || !Table || !Campaign || !Campaign->UsesIsolatedCampaignStorage() || Campaign->GetPendingExpeditionResult()
        || !MatchesMap(*World, CampMap))
    {
        Finish(false, TEXT("Start in an isolated Camp with the actor and campaign ready."));
        return;
    }
    Table->Interact(*Camp);
    FText Error;
    if (!Camp->TrySelectExpeditionMission(TEXT("Rescue.Liora"), Error))
    {
        Finish(false, FString::Printf(TEXT("Cannot select the saved Liora card. %s"), *Error.ToString()));
        return;
    }
    Camp->OpenPreparationPage();
    const auto* State = Campaign->GetCommittedCampaignState();
    if (Camp->GetCurrentPage() != EGirlSaviorCampPage::Preparation || !State)
    {
        Finish(false, TEXT("The saved Liora card did not reach Table preparation."));
        return;
    }
    auto Probe = MakeShared<FTableLaunchProbe>();
    Probe->Instance = Instance;
    Probe->OriginalCamp = World;
    Probe->DraftAbilities.Append(Camp->GetDraft().GetAbilityIds().GetData(), Camp->GetDraft().GetAbilityIds().Num());
    Probe->UnlockedWeapons = State->UnlockedWeaponIds;
    Probe->RescuedHeroines = State->RescuedHeroineIds;
    Probe->Warehouse = State->Warehouse;
    Probe->ExpeditionReceipts = State->ExpeditionReceipts.Num();
    Probe->RescueReceipts = State->RescueObjectiveReceipts.Num();
    Probe->Expected = Args.IsEmpty() ? TEXT("Generated") : Args[0];
    Probe->ExpectedPathLength = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : 0;
    Probe->bCheckpointRoundTrip = FParse::Param(FCommandLine::Get(), CheckpointRoundTripFlag)
        || Args.Contains(TEXT("CheckpointRoundTrip"));
    if (Probe->bCheckpointRoundTrip && Probe->Expected != TEXT("Authored") && Probe->Expected != TEXT("Generated"))
    {
        Finish(false, TEXT("Checkpoint round trip requires the Authored or Generated Table scenario."));
        return;
    }
    FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbePuzzle="), Probe->ExpectedPuzzleRole);
    Probe->DeadlineSeconds = FPlatformTime::Seconds() + (Probe->bCheckpointRoundTrip ? 70.0 : 35.0);
    Probe->RejectCheckSeconds = FPlatformTime::Seconds() + 0.25;
    Camp->RequestLaunch();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
}

FAutoConsoleCommandWithWorldAndArgs TestGeneratedExpedition(
    TEXT("GirlSavior.TestGeneratedExpedition"),
    TEXT("Check an isolated Table launch. Usage: [scenario] [path length] [CheckpointRoundTrip]."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StartTableProbe));

const FDelegateHandle StartPackagedTableProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    FString Scenario;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbe="), Scenario))
    {
        return;
    }
    if (Scenario != TEXT("Generated") && Scenario != TEXT("Authored") && Scenario != TEXT("Fallback")
        && Scenario != TEXT("PuzzleFallback") && Scenario != TEXT("PuzzleSideWitness")
        && Scenario != TEXT("Reject") && Scenario != TEXT("Recovery") && Scenario != TEXT("Timeout"))
    {
        Finish(false, FString::Printf(TEXT("Unknown generated Table scenario: %s"), *Scenario));
        return;
    }
    FString PathLength;
    FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbePath="), PathLength);
    const double Deadline = FPlatformTime::Seconds() + 35.0;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Scenario, PathLength, Deadline](float)
    {
        if (FPlatformTime::Seconds() >= Deadline)
        {
            return Finish(false, TEXT("Timed out waiting for the saved Camp Table and local controller."));
        }
        if (!GEngine)
        {
            return true;
        }
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            auto* World = Context.World();
            if (!World || !World->IsGameWorld() || !MatchesMap(*World, CampMap) || World->GetTimeSeconds() < 0.5)
            {
                continue;
            }
            auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
            if (Camp && Camp->GetPawn() && Camp->GetCurrentPage() == EGirlSaviorCampPage::Walking)
            {
                Camp->SetAllowBackgroundViewportInputForTest(true);
                UWidgetBlueprintLibrary::SetFocusToGameViewport();
                if (Camp->CanUseGameplayInput())
                {
                    StartTableProbe({Scenario, PathLength}, World);
                    return false;
                }
            }
        }
        return true;
    }));
});

enum class EColdCheckpointPhase : uint8
{
    Camp,
    Launch,
    Hold,
    Release,
    Settle,
    Acknowledge
};

struct FColdCheckpointProbe
{
    FString Scenario;
    FString Profile;
    FGuid CampaignId;
    FGuid RunId;
    int64 Generation = 0;
    FName MarkerId;
    double DeadlineSeconds = 0.0;
    EColdCheckpointPhase Phase = EColdCheckpointPhase::Camp;
    TWeakObjectPtr<UGameInstance> Instance;
    TWeakObjectPtr<UWorld> CampWorld;
    TWeakObjectPtr<UWorld> HeldWorld;
    FGirlSaviorExpeditionCheckpoint SavedCheckpoint;
    FVector HeldLocation = FVector::ZeroVector;
    double HoldStartedSeconds = 0.0;
    double HeldWorldSeconds = 0.0;
    bool bPositionedOutsideEntryShelter = false;

    bool FinishColdProbe(uint8 ExitCode, const FString& Details) const
    {
        UE_LOG(LogGeneratedExpeditionProbe, Display,
            TEXT("GIRLSAVIOR_17E_%s scenario=%s profile=%s campaign=%s run=%s generation=%lld marker=%s phase=%d status=%d %s"),
            ExitCode == 0 ? TEXT("PASS") : TEXT("FAIL"), *Scenario, *Profile,
            *CampaignId.ToString(EGuidFormats::Digits), *RunId.ToString(EGuidFormats::Digits),
            Generation, *MarkerId.ToString(), int32(Phase), ExitCode, *Details);
        FPlatformMisc::RequestExitWithStatus(false, ExitCode);
        return false;
    }

    bool ReadExpectedIdentity()
    {
        FGuid ProfileId;
        FString ConflictingScenario;
        if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Profile)
            || !FGuid::ParseExact(Profile, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid()
            || FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbe="), ConflictingScenario))
        {
            return false;
        }
        if (Scenario == TEXT("Seed")) { return true; }
        FString CampaignText, RunText, GenerationText, MarkerText;
        if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorColdCheckpointCampaign="), CampaignText)
            || !FGuid::ParseExact(CampaignText, EGuidFormats::Digits, CampaignId) || !CampaignId.IsValid()
            || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorColdCheckpointRun="), RunText)
            || !FGuid::ParseExact(RunText, EGuidFormats::Digits, RunId) || !RunId.IsValid()
            || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorColdCheckpointGeneration="), GenerationText)
            || !LexTryParseString(Generation, *GenerationText) || Generation <= 0)
        {
            return false;
        }
        if (Scenario != TEXT("ResumeExtract"))
        {
            return Scenario == TEXT("ReadResult") || Scenario == TEXT("AcknowledgeResult")
                || Scenario == TEXT("ReadAcknowledged");
        }
        if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorColdCheckpointMarker="), MarkerText)) { return false; }
        MarkerId = FName(*MarkerText);
        return !MarkerId.IsNone();
    }

    bool TickCamp(UWorld& World, AGirlSaviorCampPlayerController& Camp,
        UGirlSaviorExpeditionSessionSubsystem& Session, const UGirlSaviorCampaignSaveSubsystem& Campaign,
        const FGirlSaviorCampaignState& State)
    {
        if (Camp.GetCurrentPage() == EGirlSaviorCampPage::CampEntryRecovery
            || Camp.GetCurrentPage() == EGirlSaviorCampPage::CampEntryStatus)
        {
            return FinishColdProbe(21, TEXT("reason=CampEntryFailed"));
        }
        const auto* Checkpoint = State.GetActiveExpeditionCheckpoint();
        const auto* Result = Campaign.GetPendingExpeditionResult();
        if (Scenario == TEXT("Seed") || Scenario == TEXT("ResumeExtract"))
        {
            if (Camp.GetCurrentPage() != EGirlSaviorCampPage::Walking || Result)
            {
                return FinishColdProbe(21, TEXT("reason=CampCannotUseTable"));
            }
            auto* Table = FindExpeditionTable(World);
            if (!Table) { return FinishColdProbe(21, TEXT("reason=MissingTable")); }
            Camp.SetAllowBackgroundViewportInputForTest(true);
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            if (!Camp.CanUseGameplayInput()) { return true; }
            if (Scenario == TEXT("Seed"))
            {
                if (Checkpoint || !State.ExpeditionReceipts.IsEmpty() || !State.RescueObjectiveReceipts.IsEmpty())
                {
                    return FinishColdProbe(22, TEXT("reason=SeedRequiresFreshProfile"));
                }
                CampaignId = Campaign.GetCampaignId();
                Generation = Campaign.GetGeneration();
                Table->Interact(Camp);
                FText Error;
                if (!Camp.TrySelectExpeditionMission(TEXT("Rescue.Liora"), Error))
                {
                    return FinishColdProbe(22, FString::Printf(TEXT("reason=LioraSelectionFailed detail=%s"), *Error.ToString()));
                }
                Camp.OpenPreparationPage();
                if (Camp.GetCurrentPage() != EGirlSaviorCampPage::Preparation)
                {
                    return FinishColdProbe(22, TEXT("reason=TablePreparationFailed"));
                }
                Camp.RequestLaunch();
            }
            else
            {
                if (!Checkpoint || !Checkpoint->IsStructurallyValid() || Checkpoint->RunId != RunId
                    || Checkpoint->Marker.MarkerId != MarkerId || Campaign.GetCampaignId() != CampaignId
                    || Campaign.GetGeneration() != Generation || Checkpoint->MissionId != TEXT("Rescue.Liora"))
                {
                    return FinishColdProbe(23, TEXT("reason=ColdCheckpointIdentityMismatch"));
                }
                SavedCheckpoint = *Checkpoint;
                Table->Interact(Camp);
                if (Camp.GetCurrentPage() != EGirlSaviorCampPage::ContinueExpedition || !Camp.GetModalWidget())
                {
                    return FinishColdProbe(23, TEXT("reason=TableContinueMissing"));
                }
                Camp.RequestResume();
            }
            if (!Session.IsLaunchPendingFrom(World))
            {
                return FinishColdProbe(23, TEXT("reason=TableTravelDidNotStart"));
            }
            CampWorld = &World;
            Phase = EColdCheckpointPhase::Launch;
            return true;
        }

        const auto* Receipt = FindSingleEarlyExit(State);
        if (!Receipt || Campaign.GetCampaignId() != CampaignId || Campaign.GetGeneration() != Generation)
        {
            return FinishColdProbe(26, TEXT("reason=ColdResultIdentityMismatch"));
        }
        if (Scenario == TEXT("ReadAcknowledged"))
        {
            if (Result || State.PendingExpeditionResultRunId.IsValid() || Camp.GetCurrentPage() != EGirlSaviorCampPage::Walking)
            {
                return FinishColdProbe(26, TEXT("reason=AcknowledgedResultReappeared"));
            }
            return FinishColdProbe(0, TEXT("checkpoint=0 receipts=1 unread=0 page=Walking"));
        }
        auto* Results = Cast<UGirlSaviorExpeditionResultsWidget>(Camp.GetModalWidget());
        if (Result != Receipt || Camp.GetCurrentPage() != EGirlSaviorCampPage::Results || !Results)
        {
            return FinishColdProbe(26, TEXT("reason=UnreadResultScreenMissing"));
        }
        if (Scenario == TEXT("ReadResult"))
        {
            return FinishColdProbe(0, TEXT("checkpoint=0 receipts=1 unread=1 page=Results"));
        }
        if (!Results->OnAcknowledge.ExecuteIfBound())
        {
            return FinishColdProbe(26, TEXT("reason=UnreadResultActionMissing"));
        }
        Phase = EColdCheckpointPhase::Acknowledge;
        return true;
    }

    const FGirlSaviorExpeditionReceipt* FindSingleEarlyExit(const FGirlSaviorCampaignState& State) const
    {
        if (State.GetActiveExpeditionCheckpoint() || State.ResumeDestination != EGirlSaviorResumeDestination::Camp
            || State.ExpeditionReceipts.Num() != 1)
        {
            return nullptr;
        }
        const auto& Receipt = State.ExpeditionReceipts[0];
        return Receipt.RunId == RunId && Receipt.MissionId == TEXT("Rescue.Liora") && Receipt.bHasFullReport
            && Receipt.Outcome == EGirlSaviorExpeditionOutcome::Extracted && Receipt.Report.Request.RunId == RunId
            && Receipt.Report.Request.Ending == EGirlSaviorExpeditionEnding::EarlyExit ? &Receipt : nullptr;
    }

    bool TickExpedition(UWorld& World, UGirlSaviorExpeditionSessionSubsystem& Session,
        const UGirlSaviorCampaignSaveSubsystem& Campaign, const FGirlSaviorCampaignState& State)
    {
        auto* Controller = Cast<AGirlSaviorPlayerController>(World.GetFirstPlayerController());
        TActorIterator<AGirlSaviorCombatEncounter> Encounter(&World);
        if (!Encounter || !Controller) { return true; }
        if (Encounter->GetRunState() == EGirlSaviorRunState::Recovery)
        {
            return FinishColdProbe(23, TEXT("reason=ExpeditionRecovery"));
        }
        const FGuid ActiveRun = Session.GetActiveRunId(World);
        if (!ActiveRun.IsValid() || !Session.IsExpeditionActive(World, ActiveRun)) { return true; }
        auto* Hero = Encounter->GetHero();
        auto* Vitals = Hero ? Hero->GetDamageReceiver() : nullptr;
        const auto* Checkpoint = State.GetActiveExpeditionCheckpoint();
        auto* Route = Encounter->GetBoundExpeditionRoute();
        if (!Checkpoint || Session.GetVerifiedCheckpoint(World) != Checkpoint || Campaign.GetCampaignId() != CampaignId
            || Checkpoint->RunId != ActiveRun || !MatchesMap(World, *Checkpoint->DestinationMap.GetLongPackageName())
            || !Vitals || Controller->GetPawn() != Hero || !Route)
        {
            return FinishColdProbe(24, TEXT("reason=VerifiedCheckpointOrPawnMismatch"));
        }
        if (Scenario == TEXT("Seed"))
        {
            if (Encounter->GetRunState() != EGirlSaviorRunState::Active) { return StageLiveGameplay(World, **Encounter, *Hero); }
            if (!Checkpoint->IsStructurallyValid() || Checkpoint->MissionId != TEXT("Rescue.Liora")
                || Checkpoint->Trigger != EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch
                || Campaign.GetGeneration() <= Generation || !Controller->GetGameplayInputAvailable()
                || !FMath::IsNearlyEqual(Vitals->GetHealth(), Checkpoint->Hero.Health))
            {
                return FinishColdProbe(24, TEXT("reason=FreshCheckpointNotPlayable"));
            }
            RunId = ActiveRun;
            Generation = Campaign.GetGeneration();
            MarkerId = Checkpoint->Marker.MarkerId;
            const double SavedHealth = Checkpoint->Hero.Health;
            const double UnsavedHealth = SavedHealth * 0.75;
            TArray<uint8> BankA, BankB, PausedBankA, PausedBankB;
            if (!ReadCheckpointBanks(BankA, BankB) || !Vitals->TryRestoreExpeditionHealth(UnsavedHealth)
                || !FMath::IsNearlyEqual(Vitals->GetHealth(), UnsavedHealth)
                || !Encounter->TryOpenCheckpointPause() || !World.IsPaused() || Controller->GetGameplayInputAvailable()
                || Campaign.GetGeneration() != Generation || !ReadCheckpointBanks(PausedBankA, PausedBankB)
                || BankA != PausedBankA || BankB != PausedBankB)
            {
                return FinishColdProbe(24, TEXT("reason=UnsavedHealthOrPauseFailed"));
            }
            return FinishColdProbe(0, FString::Printf(
                TEXT("map=%s room=%s connection=%s opening=%s savedHealth=%.6f quittingHealth=%.6f bankA=%d bankB=%d quit=DevelopmentHarness"),
                *Checkpoint->DestinationMap.GetLongPackageName(), *Checkpoint->Marker.RoomId.ToString(),
                *Checkpoint->Marker.ConnectionId.ToString(), *Checkpoint->Marker.OpeningId.ToString(),
                SavedHealth, Vitals->GetHealth(), BankA.Num(), BankB.Num()));
        }

        if (ActiveRun != RunId || Campaign.GetGeneration() != Generation || !Checkpoint->MatchesIntent(SavedCheckpoint))
        {
            return FinishColdProbe(24, TEXT("reason=ResumedCheckpointChanged"));
        }
        if (Phase == EColdCheckpointPhase::Launch)
        {
            const auto* EntryRoom = Route->GetEntryRoom();
            if (!EntryRoom || EntryRoom->RoomId != Checkpoint->Marker.RoomId || !EntryRoom->ContainsPoint(Hero->GetActorLocation())
                || !FMath::IsNearlyEqual(Vitals->GetHealth(), Checkpoint->Hero.Health))
            {
                return FinishColdProbe(24, TEXT("reason=RestoredRoomOrHealthMismatch"));
            }
            HeldWorld = &World;
            HeldLocation = Hero->GetActorLocation();
            HoldStartedSeconds = FPlatformTime::Seconds();
            HeldWorldSeconds = World.GetTimeSeconds();
            Phase = EColdCheckpointPhase::Hold;
        }
        if (Phase == EColdCheckpointPhase::Hold)
        {
            if (HeldWorld.Get() != &World || !World.IsPaused() || Controller->GetGameplayInputAvailable()
                || World.GetTimeSeconds() != HeldWorldSeconds || !Hero->GetActorLocation().Equals(HeldLocation)
                || !FMath::IsNearlyEqual(Vitals->GetHealth(), Checkpoint->Hero.Health))
            {
                return FinishColdProbe(24, TEXT("reason=HeldGameplayAdvanced"));
            }
            const double HoldSeconds = FPlatformTime::Seconds() - HoldStartedSeconds;
            if (HoldSeconds < 1.0) { return true; }
            Encounter->ContinueCheckpointPause();
            if (World.IsPaused() || !Controller->GetGameplayInputAvailable())
            {
                return FinishColdProbe(24, TEXT("reason=ContinueDidNotReleaseGameplay"));
            }
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_17E_RESUMED run=%s generation=%lld marker=%s held=%.3f health=%.6f spawn=%s"),
                *RunId.ToString(EGuidFormats::Digits), Generation, *MarkerId.ToString(), HoldSeconds,
                Vitals->GetHealth(), *HeldLocation.ToString());
            Phase = EColdCheckpointPhase::Release;
            return true;
        }
        if (World.GetTimeSeconds() <= HeldWorldSeconds) { return true; }
        if (Encounter->GetRunState() != EGirlSaviorRunState::Active) { return StageLiveGameplay(World, **Encounter, *Hero); }
        return RequestEarlyExtraction(World, *Hero, *Route);
    }

    bool StageLiveGameplay(UWorld& World, AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero)
    {
        if (bPositionedOutsideEntryShelter) { return true; }
        if (World.IsPaused() || Encounter.GetRunState() != EGirlSaviorRunState::Waiting
            || !MoveWitnessOutOfShelter(World, Encounter, Hero, Hero.GetActorLocation()))
        {
            return FinishColdProbe(24, TEXT("reason=CouldNotEnterLiveGameplay"));
        }
        bPositionedOutsideEntryShelter = true;
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_17E_STAGING purpose=LeaveEntryShelter location=%s"),
            *Hero.GetActorLocation().ToString());
        return true;
    }

    bool RequestEarlyExtraction(UWorld& World, AGirlSaviorCharacter& Hero, AGirlSaviorExpeditionRoute& Route)
    {
        auto* Exit = Route.EarlyExtraction.Get();
        if (!Exit || !Exit->InteractionVolume)
        {
            return FinishColdProbe(25, TEXT("reason=MissingEarlyExit"));
        }
        if (!Exit->IsPawnInReach(Hero))
        {
            const FVector Destination = Exit->InteractionVolume->GetComponentLocation();
            if (!Hero.SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics)
                || !Exit->IsPawnInReach(Hero))
            {
                return FinishColdProbe(25, TEXT("reason=EarlyExitOutOfReach"));
            }
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_17E_STAGING purpose=ReachEarlyExtraction location=%s"),
                *Destination.ToString());
        }
        FText Error;
        if (World.IsPaused() || !Route.TryInteract(Hero, Error))
        {
            return FinishColdProbe(25, FString::Printf(TEXT("reason=EarlyExitInteractionFailed detail=%s"), *Error.ToString()));
        }
        Phase = EColdCheckpointPhase::Settle;
        return true;
    }

    bool Tick()
    {
        if (FPlatformTime::Seconds() >= DeadlineSeconds)
        {
            return FinishColdProbe(20, TEXT("reason=Timeout"));
        }
        if (!Instance.IsValid() && GEngine)
        {
            for (const FWorldContext& Context : GEngine->GetWorldContexts())
            {
                auto* World = Context.World();
                if (World && World->IsGameWorld() && MatchesMap(*World, CampMap))
                {
                    Instance = World->GetGameInstance();
                    break;
                }
            }
        }
        auto* World = Instance.IsValid() ? Instance->GetWorld() : nullptr;
        if (!World || !World->GetFirstPlayerController()) { return true; }
        auto* Session = Instance->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
        auto* ProfileSubsystem = Instance->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
        const auto* Campaign = ProfileSubsystem ? ProfileSubsystem->GetCampaignSave() : nullptr;
        if (!Session || !Campaign || !Campaign->UsesIsolatedCampaignStorage())
        {
            return FinishColdProbe(21, TEXT("reason=IsolatedCampaignRequired"));
        }
        const auto* State = Campaign->GetCommittedCampaignState();
        if (Phase == EColdCheckpointPhase::Camp)
        {
            auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
            if (!Camp || !Camp->GetPawn() || World->GetTimeSeconds() < 0.5) { return true; }
            if (!State) { return true; }
            return TickCamp(*World, *Camp, *Session, *Campaign, *State);
        }
        if (!State) { return FinishColdProbe(21, TEXT("reason=CampaignStateLost")); }
        if (Phase == EColdCheckpointPhase::Acknowledge)
        {
            auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
            if (!Camp || !FindSingleEarlyExit(*State) || Campaign->GetCampaignId() != CampaignId
                || Campaign->GetGeneration() != Generation + 1 || Campaign->GetPendingExpeditionResult()
                || State->PendingExpeditionResultRunId.IsValid() || Camp->GetCurrentPage() != EGirlSaviorCampPage::Walking)
            {
                return FinishColdProbe(26, TEXT("reason=ResultAcknowledgmentFailed"));
            }
            Generation = Campaign->GetGeneration();
            return FinishColdProbe(0, TEXT("checkpoint=0 receipts=1 unread=0 page=Walking"));
        }
        if (Phase == EColdCheckpointPhase::Settle)
        {
            const auto* Pending = Campaign->GetPendingExpeditionResult();
            if (!Pending) { return true; }
            if (Pending != FindSingleEarlyExit(*State) || Campaign->GetCampaignId() != CampaignId
                || Campaign->GetGeneration() <= Generation)
            {
                return FinishColdProbe(25, TEXT("reason=EarlyExitSettlementMismatch"));
            }
            Generation = Campaign->GetGeneration();
            return FinishColdProbe(0, TEXT("checkpoint=0 receipts=1 unread=1 ending=EarlyExit"));
        }
        if (World == CampWorld.Get()) { return true; }
        return TickExpedition(*World, *Session, *Campaign, *State);
    }

};

const FDelegateHandle StartColdCheckpointProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    FString Scenario;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorColdCheckpointProbe="), Scenario)) { return; }
    auto Probe = MakeShared<FColdCheckpointProbe>();
    Probe->Scenario = Scenario;
    if (!Probe->ReadExpectedIdentity())
    {
        Probe->FinishColdProbe(19, TEXT("reason=InvalidProbeArguments"));
        return;
    }
    Probe->DeadlineSeconds = FPlatformTime::Seconds() + 80.0;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
});
}

#endif
