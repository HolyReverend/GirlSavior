#if WITH_EDITOR || UE_BUILD_DEVELOPMENT

#include "Algo/Compare.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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
#include "Save/GirlSaviorCampaignSaveGame.h"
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

struct FTableLaunchProbe
{
    TWeakObjectPtr<UGameInstance> Instance;
    TWeakObjectPtr<UWorld> OriginalCamp;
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

    bool CampaignProgressMatches(const FGirlSaviorCampaignState& State) const
    {
        return State.UnlockedWeaponIds == UnlockedWeapons && State.RescuedHeroineIds == RescuedHeroines
            && State.Warehouse.OrderIndependentCompareEqual(Warehouse)
            && State.ExpeditionReceipts.Num() == ExpeditionReceipts && State.RescueObjectiveReceipts.Num() == RescueReceipts;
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
        if (Expected == TEXT("Authored"))
        {
            return Finish(Route && Route->GetEntryRoom() && Encounter->Rooms.Num() == 13
                && Controller->GetGameplayInputAvailable(), TEXT("default authored Liora route admitted through the Table"));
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
    AGirlSaviorExpeditionTable* Table = nullptr;
    if (World)
    {
        for (TActorIterator<AGirlSaviorExpeditionTable> It(World); It; ++It) { Table = *It; break; }
    }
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
    FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbePuzzle="), Probe->ExpectedPuzzleRole);
    Probe->DeadlineSeconds = FPlatformTime::Seconds() + 35.0;
    Probe->RejectCheckSeconds = FPlatformTime::Seconds() + 0.25;
    Camp->RequestLaunch();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
}

FAutoConsoleCommandWithWorldAndArgs TestGeneratedExpedition(
    TEXT("GirlSavior.TestGeneratedExpedition"), TEXT("Check Table launch in an isolated generated-rescue fixture."),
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
}

#endif
