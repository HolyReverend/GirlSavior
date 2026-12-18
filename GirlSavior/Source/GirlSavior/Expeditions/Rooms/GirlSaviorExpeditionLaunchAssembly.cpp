#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchAssembly.h"
#include "Expeditions/Rooms/GirlSaviorMissionRouteGenerator.h"
#include "Save/GirlSaviorRuntimeExpeditionCheckpoint.h"

#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Engine/Level.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Traps/GirlSaviorBetrayingFloor.h"
#include "Expeditions/Traps/GirlSaviorStickySlime.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"
#include "Expeditions/Traps/GirlSaviorDuckCurse.h"
#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzleDefinition.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlates.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDefinition.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleRewards.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchLayout.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Rooms/GirlSaviorFixedResourceGatheringRouteValidation.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeCatalog.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "UObject/Package.h"

#define LOCTEXT_NAMESPACE "GirlSaviorGeneratedExpedition"
DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorGeneratedExpedition, Log, All);

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
const FName LioraTeachingMissionId(TEXT("Rescue.Liora"));
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
constexpr TCHAR SideWitnessPath[] =
    TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_Expedition_RescueLioraPuzzleSide.DA_Expedition_RescueLioraPuzzleSide");
constexpr TCHAR FixedWitnessReason[] = TEXT("Development fixed puzzle witness.");
#endif
const FName HuntMissionId(TEXT("Hunt.Stonebreaker"));
const FName HuntTargetId(TEXT("Hunt.Stonebreaker.Target"));
const FName HuntTargetRole(TEXT("HuntTarget"));
const FName HuntSupplyCacheId(TEXT("Hunt.Stonebreaker.SupplyCache"));
const FName HuntFinalCacheId(TEXT("Hunt.Stonebreaker.FinalCache"));
const FName ReconnaissanceMissionId(TEXT("Reconnaissance.Borderland"));
const FName ReconnaissanceObjectiveId(TEXT("Reconnaissance.Borderland.Survey"));
const FName ReconnaissanceFirstLandmarkId(TEXT("Reconnaissance.Borderland.Marker.First"));
const FName ReconnaissanceSecondLandmarkId(TEXT("Reconnaissance.Borderland.Marker.Second"));
const FName ReconnaissanceMapId(TEXT("Reconnaissance.Borderland.Map"));
const FName ReconnaissanceGateId(TEXT("Reconnaissance.Borderland.Gate.Final"));
const FName ReconnaissanceLandmarkRole(TEXT("ReconLandmark"));
const FName ReconnaissanceLandmarkSourceKind(TEXT("ReconnaissanceLandmark"));

bool IsSupportedReconnaissanceSpec(const FGirlSaviorExpeditionSpec& Spec)
{
    const auto& Survey = Spec.Reconnaissance;
    return Spec.Mode == EGirlSaviorExpeditionMode::Reconnaissance && Spec.MissionId == ReconnaissanceMissionId
        && Spec.RouteTopology == EGirlSaviorExpeditionRouteTopology::Linear && Spec.RegionId == TEXT("Abyss.Start")
        && ((Survey.TargetRegionId.IsNone() && Survey.MapFindInstanceId.IsNone())
            || (Survey.TargetRegionId == TEXT("Abyss.Borderland") && Survey.MapFindInstanceId == ReconnaissanceMapId))
        && Survey.ObjectiveId == ReconnaissanceObjectiveId
        && Survey.FirstLandmarkId == ReconnaissanceFirstLandmarkId && Survey.SecondLandmarkId == ReconnaissanceSecondLandmarkId;
}

bool IsSupportedHuntSpec(const FGirlSaviorExpeditionSpec& Spec)
{
    return Spec.Mode == EGirlSaviorExpeditionMode::Hunt && Spec.MissionId == HuntMissionId
        && Spec.RouteTopology == EGirlSaviorExpeditionRouteTopology::Linear && Spec.Hunt.TargetInstanceId == HuntTargetId
        && Spec.Hunt.TargetRole == EGirlSaviorEnemyRole::Stonebreaker;
}

bool IsSupportedGatheringSpec(const FGirlSaviorExpeditionSpec& Spec)
{
    return Spec.Mode == EGirlSaviorExpeditionMode::ResourceGathering
        && Spec.RouteTopology == EGirlSaviorExpeditionRouteTopology::FixedTwoBranchResourceGathering
        && ((Spec.MissionId == TEXT("ResourceGathering.Weapon") && Spec.RegionId == TEXT("Abyss.Start"))
            || (Spec.MissionId == TEXT("ResourceGathering.Borderland") && Spec.RegionId == TEXT("Abyss.Borderland")));
}

struct FWeaponAssemblyRegistration
{
    FName MissionId;
    FName WeaponId;
    FName PickupSourceId;
    FName FinalCacheId;
};

const FWeaponAssemblyRegistration WeaponRegistrations[] = {
    {TEXT("WeaponSearch.Shotgun"), TEXT("Shotgun"), TEXT("SupplyVault.ShotgunPickup"), TEXT("SupplyVault.FinalCache")},
    {TEXT("WeaponSearch.AssaultRifle"), TEXT("AssaultRifle"), TEXT("AbandonedGuardroom.AssaultRiflePickup"),
        TEXT("AbandonedGuardroom.FinalCache")},
};

const FWeaponAssemblyRegistration* FindWeaponRegistration(FName MissionId)
{
    for (const auto& Weapon : WeaponRegistrations)
    {
        if (MissionId == Weapon.MissionId)
        {
            return &Weapon;
        }
    }
    return nullptr;
}

const FWeaponAssemblyRegistration* FindWeaponRegistration(const FGirlSaviorExpeditionSpec& Spec)
{
    const auto* Weapon = FindWeaponRegistration(Spec.MissionId);
    return Weapon && Spec.Mode == EGirlSaviorExpeditionMode::WeaponSearch && Weapon->WeaponId == Spec.RewardWeaponId
        && Spec.RouteTopology == EGirlSaviorExpeditionRouteTopology::Linear
        && (Spec.RegionId.IsNone() || Spec.RegionId == TEXT("Abyss.Start")) ? Weapon : nullptr;
}

bool MatchesCheckpointObjective(const FGirlSaviorExpeditionLaunch& Launch, const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto& Spec = Launch.MissionSpec;
    if (IsSupportedReconnaissanceSpec(Spec))
    {
        return Checkpoint.Reconnaissance == Spec.Reconnaissance && Checkpoint.ReconnaissanceFinalGateId == ReconnaissanceGateId
            && Checkpoint.Objective.Kind == EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks
            && Checkpoint.Objective.TargetCount == 2 && Checkpoint.Objective.ObjectiveId == ReconnaissanceObjectiveId;
    }
    if (FindWeaponRegistration(Spec))
    {
        if (Launch.bReplayForResources)
        {
            return Checkpoint.Objective.Kind == EGirlSaviorExpeditionObjectiveKind::CombatClear
                && Checkpoint.Objective.ObjectiveId == TEXT("ClearRequiredEnemies")
                && Checkpoint.Objective.TargetCount == 3;
        }
        return Checkpoint.Objective.Kind == EGirlSaviorExpeditionObjectiveKind::WeaponPickup
            && Checkpoint.Objective.ObjectiveId == TEXT("FindWeapon");
    }
    return Checkpoint.Objective.ObjectiveId == GetGeneratedExpeditionObjectiveId(Spec)
        && (!IsSupportedHuntSpec(Spec)
            || (Checkpoint.Objective.Kind == EGirlSaviorExpeditionObjectiveKind::MarkedEliteDefeat
                && Checkpoint.Objective.TargetCount == 1));
}

bool IsSupportedLioraSpec(const FGirlSaviorExpeditionSpec& Spec)
{
    return Spec.Mode == EGirlSaviorExpeditionMode::HeroineRescue
        && Spec.RouteTopology == EGirlSaviorExpeditionRouteTopology::FixedTwoBranchRescue && Spec.MissionId == LioraTeachingMissionId;
}

bool MatchesGeneratedCatalog(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionSpec& Spec)
{
    return Catalog.MissionId == Spec.MissionId
        && Catalog.ObjectiveId == GetGeneratedExpeditionObjectiveId(Spec)
        && (Spec.Mode == EGirlSaviorExpeditionMode::HeroineRescue || Spec.RegionId.IsNone() || Catalog.RegionId == Spec.RegionId)
        && IsSupportedGeneratedCatalogPath(Spec, GirlSavior::ExpeditionAssembly::GetCatalogSaveKey(&Catalog))
        && IsSupportedMissionGeneration(Catalog, Spec.Mode);
}

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
void UpdateColdTransform(const AActor* Actor)
{
    if (auto* Root = Actor ? Actor->GetRootComponent() : nullptr; Root && !Root->IsRegistered())
    {
        Root->UpdateComponentToWorld();
    }
}

bool MatchesRecordedBudget(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionAssemblyRequest& Request)
{
    const auto& Budget = Request.Budget;
    if (Budget.TypeSnapshot.IsSet() && (!Budget.TypeSnapshot.IsValid() || Budget.TypeSnapshot.Tuning.Type != Catalog.Profile))
    {
        return false;
    }
    const auto Canonical = Budget.TypeSnapshot.IsSet()
        ? GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Budget.TypeSnapshot, Budget.Progress)
        : GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Catalog.Profile, Budget.Progress);
    return Request.MissionId == Catalog.MissionId && Request.ObjectiveId == Catalog.ObjectiveId && Budget.Profile == Catalog.Profile
        && FMath::IsNearlyEqual(Budget.MissionMultiplier, Canonical.MissionMultiplier)
        && FMath::IsNearlyEqual(Budget.DifficultyBudget, Canonical.DifficultyBudget)
        && FMath::IsNearlyEqual(Budget.ProgressFraction, Canonical.ProgressFraction)
        && FMath::IsNearlyEqual(Budget.NormalizedDifficulty, Canonical.NormalizedDifficulty)
        && Budget.BasePathLength == Canonical.BasePathLength;
}

FGirlSaviorResolvedExpeditionPuzzle ResolveAuthoredPuzzle(const FGirlSaviorExpeditionAssemblyVariant& Variant,
    FName RoomId, FName GateId)
{
    FGirlSaviorResolvedExpeditionPuzzle Puzzle;
    Puzzle.RoomId = RoomId;
    Puzzle.PuzzleId = Variant.PuzzleId;
    Puzzle.FamilyId = Variant.FamilyId;
    Puzzle.VariantId = Variant.VariantId;
    Puzzle.GateConnectionId = GateId;
    Puzzle.CacheId = Variant.PuzzleCacheId;
    Puzzle.Role = Variant.PuzzleRole;
    Puzzle.Tier = Variant.Tier;
    Puzzle.Definition = Variant.PuzzleDefinition.ToSoftObjectPath();
    return Puzzle;
}
#endif

enum class EPuzzleAssignment { Authored, NewTableRun, RestoreTableRun };

bool PreparePuzzlePayload(FGirlSaviorResolvedExpeditionLayout& Layout, FGirlSaviorExpeditionLaunch& Launch,
    EPuzzleAssignment Assignment, FGirlSaviorResolvedExpeditionPuzzle& Puzzle)
{
    const bool bRestore = Assignment == EPuzzleAssignment::RestoreTableRun;
    auto& Spec = Launch.MissionSpec;
    if (!Spec.CombatLootProfile || Puzzle.PuzzleId.IsNone())
    {
        return false;
    }
    const bool bBlocking = Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Blocking;
    TArray<FGirlSaviorMaterialAward> ExpectedAwards;
    TArray<FName> ExpectedInputs;
    const double Budget = Layout.Request.Budget.DifficultyBudget;
    FText Error;
    UDataAsset* Definition = Cast<UDataAsset>(Puzzle.Definition.TryLoad());
    const auto* Plates = Cast<UGirlSaviorMusicalPlatesDefinition>(Definition);
    if (bBlocking)
    {
        const auto* Gate = Cast<UGirlSaviorExpeditionPuzzleDefinition>(Definition);
        if (!Gate || !Gate->IsValidDefinition(Error) || Puzzle.Tier != 1
            || (!bRestore && !GirlSavior::Puzzles::TryResolveGateReward(Budget, *Spec.CombatLootProfile, ExpectedAwards)))
        {
            return false;
        }
        ExpectedInputs = {Gate->GetPrimarySourceId(), Gate->GetSecondarySourceId()};
        if (!Gate->bRunawayKey && Layout.Rooms.ContainsByPredicate([&Puzzle](const auto& Room)
            {
                return Room.SlotId == Puzzle.RoomId && Room.TemplateId == TEXT("Rescue.Room.MediumStraight")
                    && Room.YawQuarterTurns == 0;
            }))
        {
            // Freeze the second action in the same source pair as legacy vase departures.
            const bool bRecordedStatue = bRestore && Puzzle.InputOrder.Num() == 2
                && Puzzle.InputOrder[1] == CapriciousDoor::StatueSourceId;
            if (bRecordedStatue || (Assignment == EPuzzleAssignment::NewTableRun
                && FRandomStream(Layout.Request.Seed ^ 0x5029AC).RandHelper(2) == 1))
            {
                ExpectedInputs[1] = CapriciousDoor::StatueSourceId;
            }
        }
    }
    else if (Puzzle.Role != EGirlSaviorExpeditionPuzzleRole::Side || !Plates || Plates->Tier != Puzzle.Tier
        || !Plates->IsValidDefinition(Error)
        || (!bRestore && (GirlSavior::ExpeditionSelection::ResolveExpeditionContentTier(Layout.Request.Budget, false) < Puzzle.Tier
            || !GirlSavior::Puzzles::TryResolveSidePuzzleReward(Budget, Puzzle.Tier, *Spec.CombatLootProfile, ExpectedAwards))))
    {
        return false;
    }
    if (Plates)
    {
        for (const auto Symbol : Plates->Sequence)
        {
            ExpectedInputs.Add(FName(*StaticEnum<EGirlSaviorMusicalPlateSymbol>()->GetNameStringByValue(int64(Symbol))));
        }
    }
    if (bRestore)
    {
        if (Puzzle.InputOrder != ExpectedInputs)
        {
            return false;
        }
    }
    else
    {
        Puzzle.Awards = MoveTemp(ExpectedAwards);
        Puzzle.InputOrder = MoveTemp(ExpectedInputs);
    }
    if (bBlocking || Spec.FixedPuzzleId.IsNone())
    {
        Spec.FixedPuzzleId = Puzzle.PuzzleId;
        Spec.FixedPuzzleAwards = Puzzle.Awards;
    }
    if (Plates) { Spec.FixedPlatesDefinition = Plates; }
    Spec.bHasGeneratedPuzzleGate |= bBlocking && Assignment != EPuzzleAssignment::Authored;
    Launch.AssemblyDependencies.AddUnique(Definition);
    return true;
}

bool PreparePuzzleSpec(FGirlSaviorResolvedExpeditionLayout& Layout, FGirlSaviorExpeditionLaunch& Launch,
    EPuzzleAssignment Assignment, const FGirlSaviorExpeditionCheckpoint* Saved = nullptr)
{
    auto& Spec = Launch.MissionSpec;
    for (auto& Puzzle : Layout.Puzzles)
    {
        if (!PreparePuzzlePayload(Layout, Launch, Assignment, Puzzle)) { return false; }
    }
    // A standard-only detour still needs a material family and difficulty bracket.
    if (Layout.Puzzles.IsEmpty() && Assignment != EPuzzleAssignment::Authored)
    {
        if (Saved && !Saved->Route.Runtime.Puzzles.IsEmpty())
        {
            Spec.TableSideRewardBasis = GirlSavior::Puzzles::TieredSideAwards(
                Saved->Route.Runtime.Puzzles[0].Awards, false, 1);
            return !Spec.TableSideRewardBasis.IsEmpty();
        }
        return Spec.CombatLootProfile && GirlSavior::Puzzles::TryResolveSidePuzzleReward(
            Layout.Request.Budget.DifficultyBudget, 1, *Spec.CombatLootProfile, Spec.TableSideRewardBasis);
    }
    return true;
}

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
FGirlSaviorResolvedWaveSettings DescribeAuthoredWave(const UGirlSaviorWaveProfile* Profile, const UGirlSaviorWaveSettings* Settings)
{
    return Profile && Settings
        ? FGirlSaviorResolvedWaveSettings{ Profile->TargetCount, Profile->RefillThreshold, Profile->Interval, Settings->MaxGroupSize }
        : FGirlSaviorResolvedWaveSettings{};
}
#endif

bool ReadEntry(const FGirlSaviorResolvedExpeditionLayout& Layout, FGirlSaviorExpeditionLayoutRecord& Record)
{
    const auto* Start = Layout.Rooms.FindByPredicate([](const auto& Room) { return Room.RoleId == TEXT("Start"); });
    if (!Start)
    {
        return false;
    }
    Record.EntryRoomId = Start->SlotId;
    Record.EntryMarkerId = TEXT("Start.SafePocket");
    const auto* EntryLink = Layout.Connections.FindByPredicate([Start](const auto& Link)
    {
        return Link.First.RoomInstanceId == Start->SlotId || Link.Second.RoomInstanceId == Start->SlotId;
    });
    if (!EntryLink)
    {
        return false;
    }
    Record.EntryConnectionId = EntryLink->ConnectionId;
    Record.EntryOpening = EntryLink->First.RoomInstanceId == Start->SlotId ? EntryLink->First : EntryLink->Second;
    return true;
}

bool MatchesCanonicalEntry(const FGirlSaviorExpeditionLayoutRecord& Record)
{
    FGirlSaviorExpeditionLayoutRecord Actual;
    return ReadEntry(Record.Layout, Actual) && Record.EntryRoomId == Actual.EntryRoomId && Record.EntryMarkerId == Actual.EntryMarkerId
        && Record.EntryConnectionId == Actual.EntryConnectionId && Record.EntryOpening == Actual.EntryOpening;
}

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
bool ReadFixedPuzzleFixture(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionSpec& Selected,
    const FGirlSaviorExpeditionAssemblyRequest& Request, FGirlSaviorExpeditionLayoutRecord& Record, FString& OutReason,
    const UGirlSaviorExpeditionDefinition* Definition, const FGirlSaviorExpeditionAssemblyVariant* Variant)
{
    FText DefinitionError;
    if (!Definition || Definition->MissionId != Selected.MissionId || Definition->Mode != Selected.Mode
        || Definition->RescuedHeroineId != Selected.RescuedHeroineId || !Variant
        || !Definition->ValidateDefinition(DefinitionError)
        || Definition->RouteTopology != EGirlSaviorExpeditionRouteTopology::FixedTwoBranchRescue
        || Definition->RescueChargeDurationSeconds != Selected.RescueChargeDurationSeconds
        || Definition->CombatLootProfile != Selected.CombatLootProfile || Definition->RescueObjectiveAwards != Selected.RescueObjectiveAwards)
    {
        OutReason = TEXT("The authored puzzle fixture does not match the selected rescue and rewards.");
        return false;
    }
    const auto* FixtureWorld = Definition->DestinationMap.LoadSynchronous();
    const AGirlSaviorExpeditionRoute* Route = nullptr;
    if (FixtureWorld && FixtureWorld->PersistentLevel)
    {
        for (const AActor* Actor : FixtureWorld->PersistentLevel->Actors)
        {
            if (const auto* Candidate = Cast<AGirlSaviorExpeditionRoute>(Actor); Candidate && Candidate->MissionId == Selected.MissionId)
            {
                if (Route)
                {
                    OutReason = TEXT("The fixture contains multiple mission routes.");
                    return false;
                }
                Route = Candidate;
            }
        }
    }
    if (!Route || !Route->RescuePortal || !Route->EarlyExtraction || !Route->FinalExtraction || !Route->FixedRescueRoute.Layout)
    {
        OutReason = TEXT("Fixture room manifest or rescue interaction is missing.");
        return false;
    }

    const auto& Binding = Route->FixedRescueRoute;
    const auto& Manifest = *Binding.Layout;
    // LoadSynchronous reads a saved world without registering its components. Resolve the saved transforms
    // before comparing geometry or source rooms. A live or Editor-loaded map already has those transforms.
    UpdateColdTransform(&Manifest);
    for (const auto& Module : Manifest.Rooms)
    {
        UpdateColdTransform(Module.Get());
        UpdateColdTransform(Module ? Module->CombatRoom.Get() : nullptr);
    }
    UpdateColdTransform(Route->RescuePortal.Get());
    UpdateColdTransform(Route->EarlyExtraction.Get());
    UpdateColdTransform(Route->FinalExtraction.Get());
    UpdateColdTransform(Route->Campfire.Get());
    for (const auto& Cache : Route->LootCaches)
    {
        UpdateColdTransform(Cache.Get());
    }
    const bool bBlocking = Variant->PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Blocking;
    const bool bSide = Variant->PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Side;
    if ((!bBlocking && !bSide) || bBlocking != IsValid(Route->FixedPuzzle) || bSide != IsValid(Route->FixedSidePuzzle))
    {
        OutReason = TEXT("The authored witness does not contain the requested puzzle role.");
        return false;
    }
    if (bBlocking)
    {
        const auto& Puzzle = *Route->FixedPuzzle;
        if (Puzzle.PuzzleId != Variant->PuzzleId || !Puzzle.RewardCache || Puzzle.RewardCache->CacheId != Variant->PuzzleCacheId
            || FSoftObjectPath(Puzzle.Definition) != Variant->PuzzleDefinition.ToSoftObjectPath()
            || Puzzle.GateConnectionId != Binding.PuzzleGateConnectionId)
        {
            OutReason = TEXT("The authored vase binding does not match the puzzle fixture.");
            return false;
        }
        UpdateColdTransform(Puzzle.RequestPoint.Get());
        UpdateColdTransform(Puzzle.VasePoint.Get());
    }
    if (bSide)
    {
        const auto& Puzzle = *Route->FixedSidePuzzle;
        if (Puzzle.PuzzleId != Variant->PuzzleId || Puzzle.RoomId != Binding.PuzzlePocketRoomId
            || !Puzzle.RewardCache || Puzzle.RewardCache->CacheId != Variant->PuzzleCacheId)
        {
            OutReason = TEXT("The authored musical plates do not match the side witness.");
            return false;
        }
        UpdateColdTransform(Puzzle.ShowPoint.Get());
        UpdateColdTransform(Puzzle.HintPoint.Get());
    }

    TArray<FString> Errors;
    if (!ValidateRoomConnectionLayout(Manifest, Errors))
    {
        OutReason = TEXT("Fixture room manifest is incompatible. ") + FString::Join(Errors, TEXT(" "));
        return false;
    }

    const AGirlSaviorCombatEncounter* Encounter = nullptr;
    for (const AActor* Actor : FixtureWorld->PersistentLevel->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorCombatEncounter>(Actor); Candidate && Candidate->ExpeditionRoute == Route)
        {
            if (Encounter)
            {
                OutReason = TEXT("The fixture contains multiple encounters for the same route.");
                return false;
            }
            Encounter = Candidate;
        }
    }
    if (!Encounter || (Encounter->bWavesEnabled && (!Encounter->WaveSettings || !Encounter->WaveSettings->IsConfigurationValid())))
    {
        OutReason = TEXT("The fixture encounter or its saved wave settings are unavailable.");
        return false;
    }

    const auto& ExpectedRooms = Definition->Rooms;
    const auto* ArenaStep = ExpectedRooms.FindByPredicate([](const auto& Step) { return Step.Rule == EGirlSaviorExpeditionRoomRule::EvacuateHeroine; });
    const auto* FinalStep = ExpectedRooms.FindByPredicate([](const auto& Step) { return Step.Rule == EGirlSaviorExpeditionRoomRule::RewardRoom; });
    if (!ArenaStep || !FinalStep || Manifest.Rooms.Num() != ExpectedRooms.Num())
    {
        OutReason = TEXT("Fixture room identities no longer match the approved mission.");
        return false;
    }

    Record.Layout = {};
    auto& Layout = Record.Layout;
    Layout.Request = Request;
    Layout.CatalogRevision = Catalog.Revision;
    Layout.ShapeId = TEXT("Rescue.Liora.Authored");
    Layout.AlgorithmRevision = 2;
    Layout.GridStepCm = Manifest.Standard->GridStepCm;
    Layout.bHasPocket = Layout.bPocketRequested = bSide;
    Layout.Puzzles.Add(ResolveAuthoredPuzzle(*Variant, bBlocking ? Route->FixedPuzzle->RoomId : Route->FixedSidePuzzle->RoomId,
        bBlocking ? Binding.PuzzleGateConnectionId : NAME_None));
    for (const auto& Connection : Manifest.Connections)
    {
        const auto Purpose = Connection.ConnectionId == Binding.FinalGateConnectionId ? EGirlSaviorExpeditionGatePurpose::Objective
            : bBlocking && Connection.ConnectionId == Binding.PuzzleGateConnectionId ? EGirlSaviorExpeditionGatePurpose::Puzzle
            : EGirlSaviorExpeditionGatePurpose::None;
        Layout.Connections.Add({ Connection.ConnectionId, Connection.First, Connection.Second, Connection.InsertKind, Purpose });
    }
    const auto* Gate = Layout.Connections.FindByPredicate([&Binding](const auto& Link) { return Link.ConnectionId == Binding.FinalGateConnectionId; });
    const auto* AuthoredGate = Gate ? Manifest.Connections.FindByPredicate([Gate](const auto& Link)
        { return Link.ConnectionId == Gate->ConnectionId; }) : nullptr;
    const auto* GateActor = AuthoredGate ? Cast<AGirlSaviorCombatDoor>(AuthoredGate->InsertActor) : nullptr;
    if (!Gate || Gate->InsertKind != EGirlSaviorRoomInsert::Gate || !GateActor || GateActor->bStartsOpen
        || Layout.Connections.FilterByPredicate([](const auto& Link) { return Link.InsertKind == EGirlSaviorRoomInsert::Gate; }).Num() != (bBlocking ? 2 : 1)
        || !((Gate->First.RoomInstanceId == ArenaStep->RoomId && Gate->Second.RoomInstanceId == FinalStep->RoomId)
            || (Gate->Second.RoomInstanceId == ArenaStep->RoomId && Gate->First.RoomInstanceId == FinalStep->RoomId)))
    {
        OutReason = TEXT("Fixture objective gate no longer connects the arena and final exit.");
        return false;
    }
    for (const auto& Cap : Manifest.WallCaps)
    {
        Layout.WallCaps.Add(Cap.Opening);
    }
    for (const auto& Module : Manifest.Rooms)
    {
        if (!Module->CombatRoom || !ExpectedRooms.ContainsByPredicate([&Module](const auto& Step) { return Step.RoomId == Module->RoomInstanceId; }))
        {
            OutReason = TEXT("Fixture contains an unrecognized combat room.");
            return false;
        }
        auto& Room = Layout.Rooms.AddDefaulted_GetRef();
        Room.SlotId = Module->RoomInstanceId;
        Room.TemplateId = Module->TemplateId;
        Room.VariantId = Module->RoomInstanceId;
        Room.RoleId = TEXT("Authored");
        if (Room.SlotId == Binding.EntryRoomId) { Room.RoleId = TEXT("Start"); }
        if (Room.SlotId == Binding.EarlyExitRoomId) { Room.RoleId = TEXT("EarlyExit"); }
        if (Room.SlotId == FinalStep->RoomId) { Room.RoleId = TEXT("FinalExit"); }
        if (Room.SlotId == ArenaStep->RoomId)
        {
            Room.RoleId = TEXT("RescueArena");
            Room.ObjectiveId = Selected.RescuedHeroineId;
            Room.ActiveRescueWaveProfile = FSoftObjectPath(Route->ActiveRescueWaveProfile);
        }
        Room.bRiskBranch = Room.SlotId == Binding.RiskBranchRoomId;
        const FVector Position = Module->GetActorLocation();
        Room.GridCenter = FIntPoint(FMath::RoundToInt(Position.X / Layout.GridStepCm), FMath::RoundToInt(Position.Y / Layout.GridStepCm));
        Room.YawQuarterTurns = (FMath::RoundToInt(Module->GetActorRotation().Yaw / 90.0) + 4) % 4;
        Room.WaveProfile = FSoftObjectPath(Module->CombatRoom->Profile);
        Room.WaveSettings = DescribeAuthoredWave(Module->CombatRoom->Profile,
            Encounter->bWavesEnabled && Module->CombatRoom->bAllowsReinforcements ? Encounter->WaveSettings.Get() : nullptr);
        for (const auto& Link : Layout.Connections)
        {
            if (Link.First.RoomInstanceId == Room.SlotId) { Room.ActiveOpeningIds.Add(Link.First.OpeningId); }
            if (Link.Second.RoomInstanceId == Room.SlotId) { Room.ActiveOpeningIds.Add(Link.Second.OpeningId); }
        }
    }

    const auto FindDistances = [&Layout, &Binding](EGirlSaviorExpeditionGatePurpose ClosedGate)
    {
        TMap<FName, int32> Distance;
        TArray<FName> Visited{ Binding.EntryRoomId };
        Distance.Add(Binding.EntryRoomId, 1);
        for (int32 Index = 0; Index < Visited.Num(); ++Index)
        {
            const FName Id = Visited[Index];
            const int32 NextDistance = Distance.FindChecked(Id) + 1;
            for (const auto& Link : Layout.Connections)
            {
                if (ClosedGate != EGirlSaviorExpeditionGatePurpose::None && Link.GatePurpose == ClosedGate) { continue; }
                const FName Other = Link.First.RoomInstanceId == Id ? Link.Second.RoomInstanceId
                    : (Link.Second.RoomInstanceId == Id ? Link.First.RoomInstanceId : NAME_None);
                if (!Other.IsNone() && !Distance.Contains(Other))
                {
                    Distance.Add(Other, NextDistance);
                    Visited.Add(Other);
                }
            }
        }
        return Distance;
    };
    const auto Distance = FindDistances(EGirlSaviorExpeditionGatePurpose::None);
    const auto ClosedGateDistance = FindDistances(EGirlSaviorExpeditionGatePurpose::Objective);
    Layout.PathLength = Distance.FindRef(FinalStep->RoomId);
    Layout.SecondBranchRoomCount = Layout.Rooms.Num() - Layout.PathLength - int32(bSide);
    if (Layout.PathLength == 0 || Distance.Num() != Layout.Rooms.Num() || ClosedGateDistance.Num() != Layout.Rooms.Num() - 1
        || ClosedGateDistance.Contains(FinalStep->RoomId) || !ClosedGateDistance.Contains(Binding.EarlyExitRoomId)
        || !ClosedGateDistance.Contains(ArenaStep->RoomId) || !ReadEntry(Layout, Record))
    {
        OutReason = TEXT("Fixture has no complete recorded route from entry to final extraction.");
        return false;
    }
    if (bBlocking)
    {
        const auto Shut = FindDistances(EGirlSaviorExpeditionGatePurpose::Puzzle);
        const auto* Connection = Manifest.Connections.FindByPredicate([&Binding](const auto& Row)
            { return Row.ConnectionId == Binding.PuzzleGateConnectionId; });
        const auto* Door = Connection ? Cast<AGirlSaviorCombatDoor>(Connection->InsertActor) : nullptr;
        if (!Door || Door->bStartsOpen || Connection->InsertKind != EGirlSaviorRoomInsert::Gate
            || !Shut.Contains(Layout.Puzzles[0].RoomId) || !Shut.Contains(Binding.EarlyExitRoomId) || Shut.Contains(ArenaStep->RoomId))
        {
            OutReason = TEXT("The authored puzzle gate does not preserve the approach and retreat.");
            return false;
        }
    }
    Record.Destination = Definition->DestinationMap.ToSoftObjectPath();
    Record.bFixedPuzzleFixture = true;
    return TryCaptureGeneratedLayoutSources(*Route, Manifest, Record, OutReason);
}
#endif

bool PrepareGeneratedSpec(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorResolvedExpeditionLayout& Layout,
    FGirlSaviorExpeditionLaunch& Launch, const FGirlSaviorRuntimeExpeditionPlan& RuntimePlan)
{
    if (!Catalog.bUseFiniteEncounters || !Layout.Request.Budget.TypeSnapshot.IsValid())
    {
        return false;
    }
    const bool bGathering = Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering;
    const bool bWeaponSearch = Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch;
    const bool bHunt = Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::Hunt;
    const bool bReconnaissance = Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::Reconnaissance;
    const bool bResolveNonRescueRoster = bGathering || bHunt || bWeaponSearch || bReconnaissance;
    if (RuntimePlan.RegionId != Catalog.RegionId || RuntimePlan.Mode != Launch.MissionSpec.Mode)
    {
        return false;
    }
    if (bReconnaissance)
    {
        const bool bSupportedItinerary = RuntimePlan.AlternatePath.IsEmpty()
            && RuntimePlan.Milestones.FinalGateId == ReconnaissanceGateId
            && RuntimePlan.RoomBindings.ContainsByPredicate([](const auto& Binding) { return Binding.SourceId == ReconnaissanceFirstLandmarkId; })
            && RuntimePlan.Milestones.ObjectiveSourceId == ReconnaissanceSecondLandmarkId;
        if (!IsSupportedReconnaissanceSpec(Launch.MissionSpec) || !bSupportedItinerary || Layout.bHasPocket
            || Launch.bReplayForResources)
        {
            return false;
        }
    }
    if (bHunt && (!IsSupportedHuntSpec(Launch.MissionSpec) || Layout.bHasPocket || Launch.bReplayForResources
        || !RuntimePlan.AlternatePath.IsEmpty()
        || RuntimePlan.Milestones.ObjectiveSourceId != Launch.MissionSpec.Hunt.TargetInstanceId))
    {
        return false;
    }
    if (bWeaponSearch && (Layout.bHasPocket || !RuntimePlan.AlternatePath.IsEmpty()
        || !RuntimePlan.PrimaryPath.IsValidIndex(1) || !Layout.Rooms.ContainsByPredicate([&RuntimePlan](const auto& Room)
            { return Room.SlotId == RuntimePlan.PrimaryPath[1] && Room.RoleId == TEXT("WeaponIntroduction"); })))
    {
        return false;
    }
    TArray<EGirlSaviorEnemyRole> ResolvedEnemyRoles;
    if (bWeaponSearch)
    {
        ResolvedEnemyRoles = Launch.MissionSpec.EnemyRoles;
    }
    if (bHunt)
    {
        ResolvedEnemyRoles.Add(Launch.MissionSpec.Hunt.TargetRole);
    }
    if (bGathering)
    {
        const auto& Gathering = Launch.MissionSpec.ResourceGathering;
        if (Layout.bHasPocket || RuntimePlan.Milestones.EarlyExitSourceId != Gathering.EarlyTargetCacheId
            || RuntimePlan.Milestones.ObjectiveSourceId != Gathering.SharedTargetCacheId)
        {
            return false;
        }
        const auto& PrimaryPath = RuntimePlan.PrimaryPath;
        const auto& AlternatePath = RuntimePlan.AlternatePath;
        const int32 PathRoomCount = PrimaryPath.Num();
        if (AlternatePath.Num() != PathRoomCount)
        {
            return false;
        }
        int32 BranchIndex = 0;
        while (BranchIndex < PathRoomCount && PrimaryPath[BranchIndex] == AlternatePath[BranchIndex])
        {
            ++BranchIndex;
        }
        int32 MergeIndex = BranchIndex;
        while (MergeIndex < PathRoomCount && PrimaryPath[MergeIndex] != AlternatePath[MergeIndex])
        {
            ++MergeIndex;
        }
        if (MergeIndex == PathRoomCount)
        {
            return false;
        }
        const FName MergeRoomId = PrimaryPath[MergeIndex];
        if (Layout.Rooms.ContainsByPredicate([MergeRoomId](const auto& Room)
        {
            return (Room.SlotId == MergeRoomId || Room.RoleId == TEXT("Start") || Room.RoleId == TEXT("EarlyExit")
                || Room.RoleId == TEXT("FinalExit")) && !Room.WaveProfile.IsNull();
        }))
        {
            return false;
        }
    }
    for (const auto& Row : Layout.Rooms)
    {
        const FName Role = Row.RoleId;
        if ((bReconnaissance || bHunt || bWeaponSearch) && !Row.ActiveRescueWaveProfile.IsNull()) { return false; }
        if (!Row.WaveProfile.IsNull())
        {
            const bool bReturnOrStart = Role == TEXT("Start") || Role == TEXT("EarlyExit") || Role == TEXT("FinalExit");
            if (bReconnaissance && (bReturnOrStart || Role == ReconnaissanceLandmarkRole)) { return false; }
            if (bHunt && (bReturnOrStart || Role == TEXT("QuietApproach") || Role == HuntTargetRole)) { return false; }
            if (bWeaponSearch && Row.FiniteEncounterRoles.IsEmpty()) { return false; }
        }
        const auto* Template = Catalog.Templates.FindByPredicate([&Row](const auto& Entry) { return Entry.TemplateId == Row.TemplateId; });
        UClass* ModuleClass = Template ? Template->ModuleClass.LoadSynchronous() : nullptr;
        const auto* Binding = RuntimePlan.RoomBindings.FindByPredicate([&Row](const auto& Entry) { return Entry.RoomId == Row.SlotId; });
        if (!ModuleClass || !Binding || Binding->ModuleClass != FSoftClassPath(ModuleClass)) { return false; }
        Launch.AssemblyDependencies.AddUnique(ModuleClass);

        if (bResolveNonRescueRoster)
        {
            for (const auto Enemy : Row.FiniteEncounterRoles) { ResolvedEnemyRoles.AddUnique(Enemy); }
        }
        for (const auto* Path : { &Row.WaveProfile, &Row.ActiveRescueWaveProfile })
        {
            if (Path->IsNull()) { continue; }
            auto* Profile = Cast<UGirlSaviorWaveProfile>(Path->TryLoad());
            if (!Profile || !Profile->IsConfigurationValid()) { return false; }
            Launch.AssemblyDependencies.AddUnique(Profile);
            if (!bResolveNonRescueRoster || !Row.FiniteEncounterRoles.IsEmpty()) { continue; }
            if (!Row.ActiveRescueWaveProfile.IsNull()) { return false; }
            if (Profile->bHasIntroduction) { ResolvedEnemyRoles.AddUnique(Profile->IntroductionRole); }
            for (const auto& Recipe : Profile->Recipes)
            {
                for (const auto Enemy : Recipe.Roles) { ResolvedEnemyRoles.AddUnique(Enemy); }
            }
        }
    }
    TArray<FGirlSaviorExpeditionRoomStep> Rooms;
    if (bWeaponSearch || bHunt || bReconnaissance)
    {
        const auto& PrimaryPath = RuntimePlan.PrimaryPath;
        for (const FName RoomId : PrimaryPath)
        {
            const auto* Room = Layout.Rooms.FindByPredicate([RoomId](const auto& Row) { return Row.SlotId == RoomId; });
            if (!Room)
            {
                return false;
            }
            auto Rule = EGirlSaviorExpeditionRoomRule::PassThrough;
            if (bHunt && Room->RoleId == HuntTargetRole) { Rule = EGirlSaviorExpeditionRoomRule::DefeatMarkedElite; }
            if (bWeaponSearch && Room->RoleId == TEXT("RequiredEncounter")) { Rule = EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies; }
            if (bWeaponSearch && Room->RoleId == TEXT("FinalExit")) { Rule = EGirlSaviorExpeditionRoomRule::RewardRoom; }
            Rooms.Add({RoomId, Rule});
        }
    }
    else
    {
        for (const auto& Room : Layout.Rooms)
        {
            auto Rule = EGirlSaviorExpeditionRoomRule::PassThrough;
            if (Room.RoleId == TEXT("RescueArena")) { Rule = EGirlSaviorExpeditionRoomRule::EvacuateHeroine; }
            if (Room.RoleId == TEXT("FinalExit")) { Rule = EGirlSaviorExpeditionRoomRule::RewardRoom; }
            Rooms.Add({Room.SlotId, Rule});
        }
    }
    Launch.MissionSpec.Rooms = MoveTemp(Rooms);
    if (bResolveNonRescueRoster)
    {
        Launch.MissionSpec.EnemyRoles = MoveTemp(ResolvedEnemyRoles);
    }
    Launch.MissionSpec.DestinationMap = Catalog.DestinationMap;
    Launch.ExpeditionMap = Catalog.DestinationMap;
    return true;
}

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
bool TryReadRecordedPuzzleFixture(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionLayoutRecord& Recorded, FGirlSaviorExpeditionLayoutRecord& Actual,
    FGirlSaviorExpeditionLaunch& Launch, FString& OutReason)
{
    const UGirlSaviorExpeditionDefinition* Witness = nullptr;
    const FGirlSaviorExpeditionAssemblyVariant* Variant = nullptr;
    if (Recorded.Layout.Puzzles.Num() == 1)
    {
        Variant = Catalog.Variants.FindByPredicate([&Recorded](const auto& Row) { return Row.VariantId == Recorded.Layout.Puzzles[0].VariantId; });
        if (Variant && Variant->PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Blocking)
        {
            Witness = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
                TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_Expedition_RescueLioraPuzzleGate.DA_Expedition_RescueLioraPuzzleGate"));
        }
        else if (Variant && Variant->PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Side
            && Recorded.FixtureReason == FixedWitnessReason)
        {
            Witness = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr, SideWitnessPath);
        }
        if (!Witness)
        {
            OutReason = TEXT("The recorded authored puzzle witness is unavailable.");
            return false;
        }
    }
    Actual = Recorded;
    if (!ReadFixedPuzzleFixture(Catalog, Launch.MissionSpec, Recorded.Layout.Request, Actual, OutReason, Witness, Variant)
        || !PreparePuzzleSpec(Actual.Layout, Launch, EPuzzleAssignment::Authored))
    {
        return false;
    }
    if (Witness)
    {
        Launch.MissionSpec.Rooms = Witness->Rooms;
        Launch.MissionSpec.DestinationMap = Launch.ExpeditionMap = Witness->DestinationMap;
    }
    return true;
}

#endif

template<typename T>
bool HaveMatchingReplayRecords(const TArray<T>& Actual, const TArray<T>& Expected)
{
    return Actual.Num() == Expected.Num()
        && !Expected.ContainsByPredicate([&Actual](const T& Row) { return !Actual.Contains(Row); })
        && !Actual.ContainsByPredicate([&Expected](const T& Row) { return !Expected.Contains(Row); });
}

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
bool MatchesPuzzleFixture(const FGirlSaviorExpeditionLayoutRecord& Actual, const FGirlSaviorExpeditionLayoutRecord& Recorded)
{
    const auto& Layout = Actual.Layout;
    const auto& Expected = Recorded.Layout;
    if (Actual.Destination != Recorded.Destination || Actual.EntryRoomId != Recorded.EntryRoomId
        || Actual.EntryOpening != Recorded.EntryOpening || Actual.EntryMarkerId != Recorded.EntryMarkerId
        || Actual.EntryConnectionId != Recorded.EntryConnectionId
        || !HaveMatchingReplayRecords(Actual.Sources, Recorded.Sources)
        || Layout.CatalogRevision != Expected.CatalogRevision || Layout.AlgorithmRevision != Expected.AlgorithmRevision
        || Layout.ShapeId != Expected.ShapeId || Layout.GridStepCm != Expected.GridStepCm
        || Layout.PathLength != Expected.PathLength || Layout.SecondBranchRoomCount != Expected.SecondBranchRoomCount
        || Layout.bPocketRequested != Expected.bPocketRequested || Layout.bHasPocket != Expected.bHasPocket
        || !HaveMatchingReplayRecords(Layout.Rooms, Expected.Rooms)
        || !HaveMatchingReplayRecords(Layout.Connections, Expected.Connections)
        || !HaveMatchingReplayRecords(Layout.WallCaps, Expected.WallCaps) || Layout.Puzzles.Num() != 1 || Expected.Puzzles.Num() != 1)
    {
        return false;
    }
    auto Puzzle = Layout.Puzzles[0];
    if (!HaveMatchingReplayRecords(Puzzle.Awards, Expected.Puzzles[0].Awards))
    {
        return false;
    }
    Puzzle.Awards = Expected.Puzzles[0].Awards;
    return Puzzle == Expected.Puzzles[0];
}
#endif

bool IsExpectedGeneratedHearthRoom(const FGirlSaviorExpeditionLayoutRecord& Record, const FGirlSaviorResolvedExpeditionRoom& Room)
{
    if (!Record.RuntimePlan || Record.RuntimePlan->ProfileRevision < 2)
    {
        return Room.RoleId == TEXT("EarlyExit");
    }
    if (Room.RoleId != TEXT("QuietPassage") || !Room.WaveProfile.IsNull())
    {
        return false;
    }
    const auto& Plan = *Record.RuntimePlan;
    if (Plan.ProfileRevision >= 4 && Room.SlotId.ToString().EndsWith(TEXT(".LateHearth")))
    {
        return Plan.PrimaryPath.Contains(Room.SlotId) && (Plan.AlternatePath.IsEmpty() || Plan.AlternatePath.Contains(Room.SlotId));
    }
    const auto* Early = Plan.RoomBindings.FindByPredicate([&Plan](const auto& Binding)
        { return Binding.SourceId == Plan.Milestones.EarlyExitSourceId; });
    return Early && Record.Layout.Connections.ContainsByPredicate([EarlyRoomId = Early->RoomId, RoomId = Room.SlotId](const auto& Link)
    {
        return Link.InsertKind == EGirlSaviorRoomInsert::Arch
            && ((Link.First.RoomInstanceId == EarlyRoomId && Link.Second.RoomInstanceId == RoomId)
                || (Link.Second.RoomInstanceId == EarlyRoomId && Link.First.RoomInstanceId == RoomId));
    });
}

bool HasRecordedLayoutSources(const FGirlSaviorExpeditionLayoutRecord& Record)
{
    const auto HasSource = [&Record](FName RoomId, FName Kind, FName SourceId = NAME_None)
    {
        return Record.Sources.ContainsByPredicate([RoomId, Kind, SourceId](const auto& Source)
        {
            return Source.RoomId == RoomId && Source.Kind == Kind && !Source.SourceId.IsNone()
                && (SourceId.IsNone() || Source.SourceId == SourceId);
        });
    };
    for (const auto& Puzzle : Record.Layout.Puzzles)
    {
        if (!HasSource(Puzzle.RoomId, TEXT("Puzzle"), Puzzle.PuzzleId)
            || !HasSource(Puzzle.RoomId, TEXT("Cache"), Puzzle.CacheId)) { return false; }
    }
    const auto HasCampfire = [&Record, &HasSource](FName SourceId = NAME_None)
    {
        return Record.Layout.Rooms.ContainsByPredicate([&](const auto& Room)
            { return IsExpectedGeneratedHearthRoom(Record, Room) && HasSource(Room.SlotId, TEXT("Campfire"), SourceId); });
    };
    if (Record.Layout.Request.Budget.Profile == EGirlSaviorExpeditionSelectionProfile::Reconnaissance)
    {
        const auto FindRoom = [&Record](FName RoleId, FName ObjectiveId = NAME_None)
        {
            return Record.Layout.Rooms.FindByPredicate([RoleId, ObjectiveId](const auto& Room)
            {
                return Room.RoleId == RoleId && Room.ObjectiveId == ObjectiveId;
            });
        };
        const auto* Early = FindRoom(TEXT("EarlyExit"));
        const auto* First = FindRoom(ReconnaissanceLandmarkRole, ReconnaissanceFirstLandmarkId);
        const auto* Second = FindRoom(ReconnaissanceLandmarkRole, ReconnaissanceSecondLandmarkId);
        const auto* Final = FindRoom(TEXT("FinalExit"));
        const int32 LandmarkCount = Record.Sources.FilterByPredicate([](const auto& Source)
        {
            return Source.Kind == ReconnaissanceLandmarkSourceKind || Source.SourceId == ReconnaissanceFirstLandmarkId
                || Source.SourceId == ReconnaissanceSecondLandmarkId;
        }).Num();
        return Early && First && Second && Final && LandmarkCount == 2
            && HasSource(Early->SlotId, TEXT("EarlyExit")) && HasSource(Final->SlotId, TEXT("FinalExit"))
            && HasSource(First->SlotId, ReconnaissanceLandmarkSourceKind, ReconnaissanceFirstLandmarkId)
            && HasSource(Second->SlotId, ReconnaissanceLandmarkSourceKind, ReconnaissanceSecondLandmarkId);
    }
    if (Record.Layout.Request.Budget.Profile == EGirlSaviorExpeditionSelectionProfile::Hunt)
    {
        const auto FindRole = [&Record](FName Role)
        {
            return Record.Layout.Rooms.FindByPredicate([Role](const auto& Row) { return Row.RoleId == Role; });
        };
        const auto* Early = FindRole(TEXT("EarlyExit"));
        const auto* Arena = FindRole(HuntTargetRole);
        const auto* Final = FindRole(TEXT("FinalExit"));
        const int32 TargetCount = Record.Sources.FilterByPredicate([](const auto& Source)
        {
            return Source.Kind == HuntTargetRole || Source.SourceId == HuntTargetId;
        }).Num();
        return Early && Arena && Final && Arena->ObjectiveId == HuntTargetId && TargetCount == 1
            && HasSource(Arena->SlotId, HuntTargetRole, HuntTargetId)
            && HasSource(Early->SlotId, TEXT("EarlyExit")) && HasSource(Final->SlotId, TEXT("FinalExit"))
            && HasSource(Early->SlotId, TEXT("Cache"), HuntSupplyCacheId)
            && HasSource(Final->SlotId, TEXT("Cache"), HuntFinalCacheId);
    }
    if (Record.Layout.Request.Budget.Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering)
    {
        const auto FindRole = [&Record](FName Role)
        {
            return Record.Layout.Rooms.FindByPredicate([Role](const auto& Row) { return Row.RoleId == Role; });
        };
        const auto* Early = FindRole(TEXT("EarlyExit"));
        const auto* Shared = FindRole(TEXT("ResourceCache"));
        const auto* Final = FindRole(TEXT("FinalExit"));
        return Early && Shared && Final && !Early->ObjectiveId.IsNone() && !Shared->ObjectiveId.IsNone()
            && HasSource(Early->SlotId, TEXT("EarlyExit")) && HasSource(Final->SlotId, TEXT("FinalExit"))
            && HasSource(Early->SlotId, TEXT("Cache"), Early->ObjectiveId)
            && HasSource(Shared->SlotId, TEXT("Cache"), Shared->ObjectiveId)
            && HasSource(Final->SlotId, TEXT("Cache"));
    }
    if (Record.Layout.Request.Budget.Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch)
    {
        const auto* Weapon = FindWeaponRegistration(Record.Layout.Request.MissionId);
        const auto FindRole = [&Record](FName Role)
        {
            return Record.Layout.Rooms.FindByPredicate([Role](const auto& Row) { return Row.RoleId == Role; });
        };
        const auto* Early = FindRole(TEXT("EarlyExit"));
        const auto* Clear = FindRole(TEXT("RequiredEncounter"));
        const auto* Find = FindRole(TEXT("WeaponFind"));
        const auto* Final = FindRole(TEXT("FinalExit"));
        return Weapon && Early && Clear && Find && Final && !Clear->ObjectiveId.IsNone()
            && Find->ObjectiveId == Weapon->WeaponId && HasSource(Early->SlotId, TEXT("EarlyExit"))
            && HasSource(Clear->SlotId, TEXT("RequiredEncounter"), Clear->ObjectiveId)
            && HasSource(Find->SlotId, TEXT("WeaponPickup"), Weapon->PickupSourceId)
            && HasSource(Final->SlotId, TEXT("FinalExit")) && HasSource(Final->SlotId, TEXT("Cache"), Weapon->FinalCacheId)
            && (Weapon->WeaponId != TEXT("Shotgun")
                || (HasCampfire(TEXT("SupplyVault.Campfire"))
                    && HasSource(Find->SlotId, TEXT("Cache"), TEXT("SupplyVault.TrainingCache"))));
    }
    // Both Table rescues and fixed puzzle fixtures require these bindings.
    if (!HasCampfire())
    {
        return false;
    }
    for (const FName Kind : {FName(TEXT("EarlyExit")), FName(TEXT("FinalExit")), FName(TEXT("RescuePortal"))})
    {
        const FName Role = Kind == TEXT("RescuePortal") ? FName(TEXT("RescueArena")) : Kind;
        const auto* Room = Record.Layout.Rooms.FindByPredicate([Role](const auto& Row) { return Row.RoleId == Role; });
        if (!Room || !HasSource(Room->SlotId, Kind))
        {
            return false;
        }
    }
    return true;
}

FGirlSaviorExpeditionLayoutRecord ReadCheckpointRecord(const FGirlSaviorExpeditionCheckpoint& Checkpoint, FName AssemblyObjectiveId)
{
    const auto& Route = Checkpoint.Route;
    const auto& Assembly = Route.Assembly;
    FGirlSaviorExpeditionLayoutRecord Record;
    Record.RunId = Checkpoint.RunId;
    Record.Destination = Checkpoint.DestinationMap;
    Record.Catalog = Assembly.Catalog;
    Record.bFixedPuzzleFixture = Assembly.bAuthoredFallback;
    Record.FixtureReason = Assembly.FallbackReason;
    Record.RequestedPathLength = Assembly.RequestedPathLength;
    Record.EntryRoomId = Assembly.EntryOpening.RoomInstanceId;
    Record.EntryMarkerId = Assembly.EntryMarkerId;
    Record.EntryConnectionId = Assembly.EntryConnectionId;
    Record.EntryOpening = Assembly.EntryOpening;

    // The runtime reader restores the complete plan once, after catalog admission.
    if (!Route.IsRuntimeGenerated())
    {
        Record.Layout = RestoreRoomLayout(Checkpoint, AssemblyObjectiveId);
    }
    Record.Sources.Reserve(Route.Sources.Num());
    for (const auto& Source : Route.Sources)
    {
        // The route verifies placed enemy identities separately when restoring combat state.
        if (Assembly.Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch && Source.Kind == TEXT("RequiredEnemy"))
        {
            continue;
        }
        Record.Sources.Add({Source.RoomId, Source.Kind, Source.SourceId});
    }
    const auto& Puzzle = Route.Puzzle;
    if (!Route.IsRuntimeGenerated() && !Puzzle.PuzzleId.IsNone())
    {
        Record.Layout.Puzzles.Add(FGirlSaviorResolvedExpeditionPuzzle{Puzzle.RoomId, Puzzle.PuzzleId, Puzzle.FamilyId, Puzzle.VariantId,
            Puzzle.GateConnectionId, Puzzle.CacheId, Puzzle.Role, Puzzle.Tier, Puzzle.Definition, Puzzle.InputOrder, Puzzle.Awards});
    }
    return Record;
}
}

bool IsSupportedGeneratedCatalogPath(const FGirlSaviorExpeditionSpec& Spec, const FSoftObjectPath& Path)
{
    return !Path.IsNull() && Path == GetMissionCatalogSaveKey(Spec.MissionId)
        && (IsSupportedReconnaissanceSpec(Spec) || IsSupportedHuntSpec(Spec)
            || IsSupportedGatheringSpec(Spec) || FindWeaponRegistration(Spec) || IsSupportedLioraSpec(Spec)
            || (Spec.Mode == EGirlSaviorExpeditionMode::HeroineRescue
                && Spec.RouteTopology == EGirlSaviorExpeditionRouteTopology::FixedTwoBranchRescue
                && ((Spec.MissionId == TEXT("Rescue.Ida") && Spec.RescuedHeroineId == TEXT("Ida"))
                    || (Spec.MissionId == TEXT("Rescue.Saira") && Spec.RescuedHeroineId == TEXT("Saira")))));
}

FName GetGeneratedExpeditionObjectiveId(const FGirlSaviorExpeditionSpec& Spec)
{
    if (Spec.Mode == EGirlSaviorExpeditionMode::Reconnaissance)
    {
        return Spec.Reconnaissance.ObjectiveId;
    }
    if (Spec.Mode == EGirlSaviorExpeditionMode::Hunt)
    {
        return Spec.Hunt.TargetInstanceId;
    }
    if (Spec.Mode == EGirlSaviorExpeditionMode::WeaponSearch)
    {
        return Spec.RewardWeaponId;
    }
    return Spec.Mode == EGirlSaviorExpeditionMode::ResourceGathering ? Spec.ResourceGathering.ObjectiveId : Spec.RescuedHeroineId;
}

static EGirlSaviorExpeditionResultRunType GetGeneratedCheckpointRunType(const FGirlSaviorExpeditionLaunch& Launch)
{
    using ERunType = EGirlSaviorExpeditionResultRunType;
    switch (Launch.MissionSpec.Mode)
    {
    case EGirlSaviorExpeditionMode::WeaponSearch: return Launch.bReplayForResources ? ERunType::ResourceReplay : ERunType::Weapon;
    case EGirlSaviorExpeditionMode::ResourceGathering: return ERunType::ResourceGathering;
    case EGirlSaviorExpeditionMode::Hunt: return ERunType::Hunt;
    case EGirlSaviorExpeditionMode::Reconnaissance: return ERunType::Reconnaissance;
    default: return ERunType::HeroineRescue;
    }
}

bool TryCaptureGeneratedCheckpointLayout(const FGirlSaviorExpeditionLaunch& Launch,
    FGirlSaviorExpeditionCheckpoint& Checkpoint, FString& OutReason)
{
    const auto* Record = Launch.AssemblyRecord.Get();
    if (!Record || !Launch.RunId.IsValid() || Record->RunId != Launch.RunId || Record->RunId != Checkpoint.RunId
        || Record->Layout.Request.MissionId != Checkpoint.MissionId
        || Record->Layout.Request.ObjectiveId != GetGeneratedExpeditionObjectiveId(Launch.MissionSpec)
        || !MatchesCheckpointObjective(Launch, Checkpoint)
        || Record->Destination != Checkpoint.DestinationMap || !IsValid(Launch.AssemblyCatalog)
        || Record->Catalog != GirlSavior::ExpeditionAssembly::GetCatalogSaveKey(Launch.AssemblyCatalog) || !MatchesCanonicalEntry(*Record) || !HasRecordedLayoutSources(*Record))
    {
        OutReason = TEXT("The ready assembly record does not match the checkpoint run, destination or admitted sources.");
        return false;
    }

    const auto& Layout = Record->Layout;
    auto& Route = Checkpoint.Route;
    FGirlSaviorExpeditionCheckpointMarker Entry;
    Entry.RoomId = Record->EntryRoomId;
    Entry.MarkerId = Record->EntryMarkerId;
    Entry.ConnectionId = Record->EntryConnectionId;
    Entry.OpeningId = Record->EntryOpening.OpeningId;

    // Runtime binding below writes the assembly, rooms and connections directly from the plan.
    if (Record->bFixedPuzzleFixture)
    {
        Route.Assembly = CaptureAssembly(Layout, Record->Catalog, Entry);
        Route.Assembly.bAuthoredFallback = true;
        Route.Assembly.FallbackReason = Record->FixtureReason;
        Route.Assembly.RequestedPathLength = Record->RequestedPathLength;
        WriteCheckpointPlacements(Layout, Route);
    }

    Route.Sources.Reset(Record->Sources.Num());
    for (const auto& Source : Record->Sources)
    {
        auto& Row = Route.Sources.AddDefaulted_GetRef();
        Row.RoomId = Source.RoomId;
        Row.Kind = Source.Kind;
        Row.SourceId = Source.SourceId;
    }
    Route.Puzzle = {};
    Route.Runtime.Puzzles.Reset();
    for (const auto& Puzzle : Layout.Puzzles)
    {
        auto& Row = Record->bFixedPuzzleFixture ? Route.Puzzle : Route.Runtime.Puzzles.AddDefaulted_GetRef();
        Row.RoomId = Puzzle.RoomId;
        Row.PuzzleId = Puzzle.PuzzleId;
        Row.FamilyId = Puzzle.FamilyId;
        Row.VariantId = Puzzle.VariantId;
        Row.GateConnectionId = Puzzle.GateConnectionId;
        Row.CacheId = Puzzle.CacheId;
        Row.Role = Puzzle.Role;
        Row.Tier = Puzzle.Tier;
        Row.Definition = Puzzle.Definition;
        Row.InputOrder = Puzzle.InputOrder;
        Row.Awards = Puzzle.Awards;
    }

    if (Record->bFixedPuzzleFixture) { return true; }
    if (!Record->RuntimePlan || !Record->RuntimeContent)
    {
        OutReason = TEXT("The admitted runtime plan has no compatible content snapshot.");
        return false;
    }
    Checkpoint.RunType = GetGeneratedCheckpointRunType(Launch);
    Checkpoint.Launch.RewardWeaponId = Launch.MissionSpec.RewardWeaponId;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!TryBindRuntimeExpeditionCheckpointRoute(*Record->RuntimePlan, *Record->RuntimeContent, Entry, Checkpoint, Diagnostics, Launch.MissionSpec.TableSideRewardBasis))
    {
        OutReason = MoveTemp(Diagnostics.Reason);
        return false;
    }
    if (Launch.ResumeCheckpoint)
    {
        GirlSavior::Puzzles::PreserveLegacyMirrorAward(Launch.ResumeCheckpoint->Route, Checkpoint.Route);
    }
    return true;
}

bool TryPrepareGeneratedCheckpointLaunch(const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    FGirlSaviorExpeditionLaunch& Launch, FText& OutError)
{
    const auto Reject = [&Checkpoint, &OutError](const FString& Reason)
    {
        UE_LOG(LogGirlSaviorGeneratedExpedition, Display, TEXT("Generated checkpoint rejected run=%s: %s"),
            *Checkpoint.RunId.ToString(), *Reason);
        OutError = LOCTEXT("CheckpointLayoutUnavailable", "Записанный маршрут вылазки недоступен или несовместим.");
        return false;
    };
    const bool bWeaponSearch = Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::WeaponSearch;
    const auto ExpectedRunType = GetGeneratedCheckpointRunType(Launch);
    if (!Checkpoint.RunId.IsValid() || Checkpoint.RunId != Launch.RunId || Checkpoint.MissionId != Launch.MissionId
        || Checkpoint.RunType != ExpectedRunType || Launch.MissionSpec.MissionId != Launch.MissionId
        || !MatchesCheckpointObjective(Launch, Checkpoint))
    {
        return Reject(TEXT("The checkpoint does not match the trusted run and objective."));
    }
    if (bWeaponSearch && Checkpoint.Launch.RewardWeaponId != Launch.MissionSpec.RewardWeaponId)
    {
        return Reject(TEXT("The saved weapon reward does not match the card."));
    }
    auto Record = ReadCheckpointRecord(Checkpoint, GetGeneratedExpeditionObjectiveId(Launch.MissionSpec));
    if (!IsSupportedGeneratedCatalogPath(Launch.MissionSpec, Record.Catalog))
    {
        return Reject(TEXT("The assembly catalog is not registered for this mission."));
    }
    auto* Catalog = LoadSavedGeneration(Record.Catalog);
    if (Checkpoint.Route.IsRuntimeGenerated())
    {
        if (!Catalog || !MatchesGeneratedCatalog(*Catalog, Launch.MissionSpec)
            || (Checkpoint.Route.Runtime.ProfileRevision < 4
                && (Checkpoint.Route.Runtime.Puzzles.Num() > 1 || !Checkpoint.Route.Runtime.SideContent.IsEmpty())))
        {
            return Reject(TEXT("The saved runtime shell or compact catalog is incompatible."));
        }
        auto Content = MakeShared<FGirlSaviorRuntimeExpeditionContent>();
        auto Plan = MakeShared<FGirlSaviorRuntimeExpeditionPlan>();
        FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
        if (!TryReadRuntimeExpeditionContent(*Catalog, Checkpoint, *Content, Diagnostics)
            || !TryRestoreRuntimeExpeditionRoute(Checkpoint, Catalog->DestinationMap.ToSoftObjectPath(), *Content, *Plan, Diagnostics))
        {
            return Reject(Diagnostics.Reason.IsEmpty() ? TEXT("Saved runtime dependencies failed admission.") : Diagnostics.Reason);
        }
        Record.Layout = Plan->Layout;
        if (Plan->ProfileRevision >= 4)
        {
            Plan->Load = MeasureTableRouteLoad(*Plan, *Catalog, Launch.bReplayForResources ? Catalog->ReplaySettings : Catalog->TableSettings);
        }
        Record.RuntimePlan = Plan;
        for (const auto& Puzzle : Checkpoint.Route.Runtime.Puzzles)
        {
            const auto* Variant = Catalog->Variants.FindByPredicate([&](const auto& Row) { return Row.VariantId == Puzzle.VariantId; });
            if (!Variant || Variant->PuzzleRole == EGirlSaviorExpeditionPuzzleRole::None) { continue; }
            Record.Layout.Puzzles.Add(FGirlSaviorResolvedExpeditionPuzzle{Puzzle.RoomId, Puzzle.PuzzleId, Puzzle.FamilyId, Puzzle.VariantId,
                Puzzle.GateConnectionId, Puzzle.CacheId, Puzzle.Role, Puzzle.Tier, Puzzle.Definition, Puzzle.InputOrder, Puzzle.Awards});
        }
        FGirlSaviorExpeditionLaunch Candidate = Launch;
        Candidate.AssemblyDependencies.Reset();
        Candidate.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::None;
        if (!MatchesCanonicalEntry(Record) || !HasRecordedLayoutSources(Record)
            || !PreparePuzzleSpec(Record.Layout, Candidate, EPuzzleAssignment::RestoreTableRun, &Checkpoint)
            || !PrepareGeneratedSpec(*Catalog, Record.Layout, Candidate, Plan.Get()))
        {
            return Reject(TEXT("The saved runtime entry, mission bindings or puzzle definition is incompatible."));
        }
        Record.RuntimeContent = MoveTemp(Content);
        Candidate.AssemblyCatalog = Catalog;
        Candidate.TypeSnapshot = Record.Layout.Request.Budget.TypeSnapshot;
        Candidate.AssemblyRecord = MakeShared<FGirlSaviorExpeditionLayoutRecord>(MoveTemp(Record));
        UE_LOG(LogGirlSaviorGeneratedExpedition, Display, TEXT("Runtime checkpoint admitted run=%s mission=%s rooms=%d marker=%s"),
            *Checkpoint.RunId.ToString(), *Checkpoint.MissionId.ToString(), Checkpoint.Route.Rooms.Num(), *Checkpoint.Marker.MarkerId.ToString());
        Launch = MoveTemp(Candidate);
        return true;
    }
    // Only the isolated Development puzzle fixture owns an authored assembly record.
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (!Catalog || !IsSupportedLioraSpec(Launch.MissionSpec) || !MatchesGeneratedCatalog(*Catalog, Launch.MissionSpec)
        || !Record.bFixedPuzzleFixture || Record.FixtureReason != FixedWitnessReason || Record.Layout.Puzzles.Num() != 1
        || Record.Layout.Request.Seed != 0 || Record.RequestedPathLength != Record.Layout.PathLength
        || Record.Layout.CatalogRevision != Catalog->Revision || !MatchesRecordedBudget(*Catalog, Record.Layout.Request)
        || !MatchesCanonicalEntry(Record) || !HasRecordedLayoutSources(Record))
    {
        return Reject(TEXT("The saved catalog revision, launch budget, path, entry or source bindings are incompatible."));
    }

    FGirlSaviorExpeditionLaunch Candidate = Launch;
    Candidate.AssemblyDependencies.Reset();
    Candidate.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::None;
    {
        FString Reason;
        FGirlSaviorExpeditionLayoutRecord Actual;
        if (!TryReadRecordedPuzzleFixture(*Catalog, Record, Actual, Candidate, Reason)
            || !MatchesPuzzleFixture(Actual, Record))
        {
            return Reject(Reason.IsEmpty() ? TEXT("The saved puzzle fixture differs from its current layout or sources.") : Reason);
        }
        Candidate.MissionSpec.FixedPuzzleAwards = Record.Layout.Puzzles[0].Awards;
    }
    if (Candidate.ExpeditionMap.ToSoftObjectPath() != Record.Destination || Candidate.MissionSpec.DestinationMap != Candidate.ExpeditionMap)
    {
        return Reject(TEXT("The admitted destination does not match the saved world."));
    }
    Candidate.AssemblyCatalog = Catalog;
    Candidate.TypeSnapshot = Record.Layout.Request.Budget.TypeSnapshot;
    Candidate.AssemblyRecord = MakeShared<FGirlSaviorExpeditionLayoutRecord>(MoveTemp(Record));
    Launch = MoveTemp(Candidate);
    return true;
#else
    return Reject(TEXT("A Table checkpoint requires a runtime plan."));
#endif
}

bool TryRecordFixedPuzzleWitness(const UGirlSaviorExpeditionDefinition& Definition, const FGirlSaviorExpeditionLaunchBudget& Budget,
    FGirlSaviorExpeditionLaunch& Launch, FText& OutError)
{
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    auto* Catalog = Launch.MissionSpec.LaunchPolicy.Generation.Get();
    if (!Catalog)
    {
        OutError = LOCTEXT("WitnessCatalog", "Каталог раскладок загадок недоступен.");
        return false;
    }
    const int32 Tier = Launch.MissionSpec.FixedPlatesDefinition ? Launch.MissionSpec.FixedPlatesDefinition->Tier : 1;
    const auto* Variant = Catalog->Variants.FindByPredicate([&Launch, Tier](const auto& Row)
        { return Row.PuzzleId == Launch.MissionSpec.FixedPuzzleId && Row.Tier == Tier; });
    auto Record = MakeShared<FGirlSaviorExpeditionLayoutRecord>();
    Record->RunId = Launch.RunId;
    Record->Catalog = GirlSavior::ExpeditionAssembly::GetCatalogSaveKey(Catalog);
    Record->FixtureReason = FixedWitnessReason;
    FGirlSaviorExpeditionAssemblyRequest Request;
    Request.MissionId = Launch.MissionId;
    Request.ObjectiveId = Launch.MissionSpec.RescuedHeroineId;
    Request.Budget = Budget;
    FString Reason;
    if (!Variant || !ReadFixedPuzzleFixture(*Catalog, Launch.MissionSpec, Request, *Record, Reason, &Definition, Variant)
        || !PreparePuzzleSpec(Record->Layout, Launch, EPuzzleAssignment::Authored))
    {
        UE_LOG(LogGirlSaviorGeneratedExpedition, Warning, TEXT("Authored puzzle record rejected: %s"), *Reason);
        OutError = LOCTEXT("WitnessRecord", "Не удалось записать раскладку тестовой загадки.");
        return false;
    }
    Record->RequestedPathLength = Record->Layout.PathLength;
    Launch.AssemblyCatalog = Catalog;
    Launch.AssemblyRecord = MoveTemp(Record);
    return true;
#else
    return false;
#endif
}

bool TryCaptureGeneratedLayoutSources(const AGirlSaviorExpeditionRoute& Route, const AGirlSaviorRoomConnectionLayout& Manifest,
    FGirlSaviorExpeditionLayoutRecord& Record, FString& OutReason)
{
    using EKind = EGirlSaviorExpeditionInteractionKind;
    TArray<FGirlSaviorExpeditionLayoutSource> Sources;
    const bool bGathering = Record.Layout.Request.Budget.Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering;
    const bool bWeaponSearch = Record.Layout.Request.Budget.Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch;
    const bool bHunt = Record.Layout.Request.Budget.Profile == EGirlSaviorExpeditionSelectionProfile::Hunt;
    const bool bReconnaissance = Record.Layout.Request.Budget.Profile == EGirlSaviorExpeditionSelectionProfile::Reconnaissance;
    const auto FindRoom = [&Manifest](const AActor& Actor) -> const AGirlSaviorCombatRoom*
    {
        const auto* Module = Manifest.Rooms.FindByPredicate([&Actor](const auto& Candidate)
        {
            return Candidate && Candidate->CombatRoom && Candidate->CombatRoom->ContainsPoint(Actor.GetActorLocation());
        });
        return Module ? (*Module)->CombatRoom.Get() : nullptr;
    };
    const auto AddPoint = [&FindRoom, &Sources, &Record](const AGirlSaviorExpeditionInteractionPoint* Point,
        EKind ExpectedKind, FName Kind, FName ExpectedRole)
    {
        if (!Point || !Point->InteractionVolume || Point->InteractionKind != ExpectedKind
            || (Point->SourceId.IsNone() && ExpectedKind != EKind::EarlyExtraction && ExpectedKind != EKind::FinalExtraction))
        {
            return false;
        }
        const auto* Room = FindRoom(*Point);
        const auto* Row = Room ? Record.Layout.Rooms.FindByPredicate([Room](const auto& Entry) { return Entry.SlotId == Room->RoomId; }) : nullptr;
        if (!Row || (ExpectedKind == EKind::Campfire ? !IsExpectedGeneratedHearthRoom(Record, *Row) : Row->RoleId != ExpectedRole))
        {
            return false;
        }
        Sources.Add({ Row->SlotId, Kind, Point->SourceId.IsNone() ? Row->SlotId : Point->SourceId });
        return true;
    };
    if (!AddPoint(Route.EarlyExtraction, EKind::EarlyExtraction, TEXT("EarlyExit"), TEXT("EarlyExit"))
        || !AddPoint(Route.FinalExtraction, EKind::FinalExtraction, TEXT("FinalExit"), TEXT("FinalExit"))
        || (bWeaponSearch && !AddPoint(Route.WeaponPickup, EKind::WeaponPickup, TEXT("WeaponPickup"), TEXT("WeaponFind")))
        || (!bGathering && !bWeaponSearch && !bHunt && !bReconnaissance && !AddPoint(Route.RescuePortal, EKind::RescuePortal, TEXT("RescuePortal"), TEXT("RescueArena"))))
    {
        OutReason = TEXT("The expedition interaction points no longer match their recorded room roles.");
        return false;
    }
    for (const auto* Hearth : Route.GetCampfires())
    {
        if (!AddPoint(Hearth, EKind::Campfire, TEXT("Campfire"), TEXT("EarlyExit")))
        {
            OutReason = TEXT("A hearth lost its quiet room binding.");
            return false;
        }
    }
    if (bReconnaissance)
    {
        const auto& Binding = Route.FixedReconnaissanceRoute;
        if (Binding.Layout != &Manifest || Binding.FinalGateConnectionId != ReconnaissanceGateId
            || !IsValid(Binding.FirstLandmark) || Binding.FirstLandmark->SourceId != ReconnaissanceFirstLandmarkId
            || !IsValid(Binding.SecondLandmark) || Binding.SecondLandmark->SourceId != ReconnaissanceSecondLandmarkId
            || !AddPoint(Binding.FirstLandmark, EKind::ReconnaissanceLandmark,
                ReconnaissanceLandmarkSourceKind, ReconnaissanceLandmarkRole)
            || !AddPoint(Binding.SecondLandmark, EKind::ReconnaissanceLandmark,
                ReconnaissanceLandmarkSourceKind, ReconnaissanceLandmarkRole))
        {
            OutReason = TEXT("The assembled Reconnaissance landmarks or gate differ from their admitted bindings.");
            return false;
        }
    }
    if (bWeaponSearch)
    {
        const auto* Clear = Record.Layout.Rooms.FindByPredicate([](const auto& Room)
        {
            return Room.RoleId == TEXT("RequiredEncounter");
        });
        if (!Clear || Clear->ObjectiveId.IsNone())
        {
            OutReason = TEXT("The required weapon encounter has no admitted objective ID.");
            return false;
        }
        Sources.Add({Clear->SlotId, TEXT("RequiredEncounter"), Clear->ObjectiveId});
    }
    if (bHunt)
    {
        const auto* Target = Route.MarkedHuntTarget.Get();
        const auto* Room = Target ? FindRoom(*Target) : nullptr;
        const auto* Arena = Room ? Record.Layout.Rooms.FindByPredicate([Room](const auto& Row)
        {
            return Row.SlotId == Room->RoomId && Row.RoleId == HuntTargetRole && Row.ObjectiveId == HuntTargetId;
        }) : nullptr;
        if (!Arena || !Target->ActorHasTag(HuntTargetId) || !IsValid(Target->Definition)
            || Target->Definition->Role != EGirlSaviorEnemyRole::Stonebreaker)
        {
            OutReason = TEXT("The marked Hunt target is missing or does not match the admitted arena.");
            return false;
        }
        Sources.Add({Arena->SlotId, HuntTargetRole, HuntTargetId});
    }
    for (const auto& Cache : Route.LootCaches)
    {
        const auto* Room = Cache ? FindRoom(*Cache) : nullptr;
        if (!Room || Room->RoomId != Cache->RequiredRoomId || Cache->CacheId.IsNone() || Cache->SourceId.IsNone()
            || Cache->InteractionKind != EKind::LootCache || !Cache->CacheDefinition)
        {
            OutReason = TEXT("The loot cache is missing its stable identity, definition or admitted room.");
            return false;
        }
        Sources.Add({ Room->RoomId, TEXT("Cache"), Cache->CacheId });
        Sources.Add({ Room->RoomId, TEXT("CacheInteraction"), Cache->SourceId });
    }
    if (const auto* Floor = Route.RuntimeFloor.Get())
    {
        const auto State = Floor->Capture();
        Sources.Add({State.RoomId, TEXT("Trap"), State.SourceId});
    }
    if (const auto* Slime = Route.RuntimeSlime.Get())
    {
        const auto State = Slime->Capture();
        Sources.Add({State.RoomId, TEXT("Trap"), State.SourceId});
    }
    if (const auto* SlipperyFloor = Route.RuntimeSlipperyFloor.Get())
    {
        const auto State = SlipperyFloor->Capture();
        Sources.Add({State.RoomId, TEXT("Trap"), State.SourceId});
    }
    if (const auto* DuckCurse = Route.RuntimeDuckCurse.Get())
    {
        const auto State = DuckCurse->Capture();
        Sources.Add({State.RoomId, TEXT("Trap"), State.SourceId});
    }
    if (const auto* Boulder = Route.RuntimeRollingBoulder.Get())
    {
        const auto State = Boulder->Capture();
        Sources.Add({State.RoomId, TEXT("Trap"), State.SourceId});
    }
    for (const auto& Challenge : Route.SideChallenges)
    {
        Sources.Add({Challenge.RoomId, Challenge.IsBattle() ? FName(TEXT("OptionalEncounter")) : FName(TEXT("Puzzle")),
            FGirlSaviorSideChallenge::Source(Challenge.RoomId)});
        for (const auto& Action : Challenge.Actions)
        {
            const auto* Room = Action.IsValid() ? FindRoom(*Action.Get()) : nullptr;
            if (!Room || Room->RoomId != Challenge.RoomId) { return false; }
            const FGirlSaviorExpeditionLayoutSource Source{Challenge.RoomId, TEXT("PuzzleAction"), Action->SourceId};
            // Old tier I routes signed only the two pivots. Reset is derived and owns no saved progress.
            const bool bLegacyReset = Challenge.MirrorTier == 1 && Challenge.Actions.Num() == 3
                && Action == Challenge.Actions.Last() && !Record.Sources.IsEmpty() && !Record.Sources.Contains(Source);
            if (!bLegacyReset) { Sources.Add(Source); }
        }
    }
    for (const auto& Module : Manifest.Rooms)
    {
        if (!Module || !Module->CombatRoom)
        {
            OutReason = TEXT("The room supplying the reinforcement entrance IDs is missing.");
            return false;
        }
        for (const auto& Entrance : Module->CombatRoom->Entrances)
        {
            if (Entrance.EntranceId.IsNone())
            {
                OutReason = TEXT("A reinforcement entrance has no stable ID.");
                return false;
            }
            Sources.Add({ Module->RoomInstanceId, TEXT("WaveEntrance"), Entrance.EntranceId });
        }
    }
    for (const auto& Puzzle : Record.Layout.Puzzles)
    {
        const bool bBlocking = Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Blocking;
        const auto* Gate = Route.FixedPuzzle.Get();
        const auto* Side = Route.FixedSidePuzzle.Get();
        if ((bBlocking && (!Gate || Gate->PuzzleId != Puzzle.PuzzleId || Gate->RoomId != Puzzle.RoomId
                || Gate->GateConnectionId != Puzzle.GateConnectionId || FSoftObjectPath(Gate->Definition) != Puzzle.Definition))
            || (!bBlocking && (!Side || Side->PuzzleId != Puzzle.PuzzleId || Side->RoomId != Puzzle.RoomId)))
        {
            OutReason = TEXT("The bound puzzle actor differs from its admitted room, type or definition.");
            return false;
        }
        const auto* Cache = bBlocking ? Gate->RewardCache.Get() : Side->RewardCache.Get();
        const AGirlSaviorExpeditionInteractionPoint* Actions[] = {
            bBlocking ? static_cast<const AGirlSaviorExpeditionInteractionPoint*>(Gate->RequestPoint.Get()) : Side->ShowPoint.Get(),
            bBlocking ? static_cast<const AGirlSaviorExpeditionInteractionPoint*>(Gate->GetSecondaryPoint()) : Side->HintPoint.Get()
        };
        if (!Cache || !Route.LootCaches.Contains(Cache) || Cache->CacheId != Puzzle.CacheId || Actions[0] == Actions[1])
        {
            OutReason = TEXT("The generated puzzle cache or action identity changed.");
            return false;
        }
        for (const auto* Point : Actions)
        {
            const auto* Room = Point ? FindRoom(*Point) : nullptr;
            if (!Room || Room->RoomId != Puzzle.RoomId || !Point->InteractionVolume || Point->InteractionKind != EKind::PuzzleAction
                || Point->SourceId.IsNone())
            {
                OutReason = TEXT("A puzzle action is missing or outside its admitted room.");
                return false;
            }
            Sources.Add({ Puzzle.RoomId, TEXT("PuzzleAction"), Point->SourceId });
        }
        Sources.Add({ Puzzle.RoomId, TEXT("Puzzle"), Puzzle.PuzzleId });
    }
    if (!Record.Sources.IsEmpty() && !HaveMatchingReplayRecords(Sources, Record.Sources))
    {
        OutReason = TEXT("The replayed source identities no longer match the assembled route.");
        return false;
    }
    Record.Sources = MoveTemp(Sources);
    if (!HasRecordedLayoutSources(Record))
    {
        OutReason = TEXT("One or more required expedition sources are missing.");
        return false;
    }
    return true;
}

bool TryPrepareGeneratedExpeditionLaunch(const UGirlSaviorExpeditionCatalog* Table,
    const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed, FGirlSaviorExpeditionLaunch& Launch, FText& OutError
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    , EGirlSaviorGeneratedLaunchFault Fault
#endif
    , FExpeditionPlanningPoll* Poll
)
{
    if (Poll) Poll->bPending = false;
    const double StartedAt = FPlatformTime::Seconds();
    auto* Modules = Launch.MissionSpec.LaunchPolicy.Generation.Get();
    FGirlSaviorExpeditionAssemblyRequest Request;
    FGirlSaviorExpeditionProgressInputs Progress;
    if (!Table || !Modules || Launch.MissionSpec.MissionId != Launch.MissionId || !MatchesGeneratedCatalog(*Modules, Launch.MissionSpec)
        || !Launch.TypeSnapshot.IsValid()
        || Launch.TypeSnapshot.Tuning.Type != Modules->Profile
        || !GirlSavior::ExpeditionSelection::TryCaptureExpeditionProgress(
            VerifiedCampaignState, Launch.PermanentBuild.ExperienceRules, Progress))
    {
        OutError = LOCTEXT("RuntimeTableCatalogUnavailable", "Эта карточка не поддерживает построение нового маршрута.");
        return false;
    }
    Request.MissionId = Launch.MissionId;
    Request.ObjectiveId = Modules->ObjectiveId;
    Request.Seed = Seed;
    Request.Budget = GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Launch.TypeSnapshot, Progress);
    Request.Eligibility.UnlockIds.Append(VerifiedCampaignState.UnlockedWeaponIds);
    if (VerifiedCampaignState.CompletedExpeditionTeachingMissionIds.Contains(LioraTeachingMissionId))
    {
        Request.Eligibility.KnownThreatIds = { TEXT("Pursuer"), TEXT("Shooter"), TEXT("Charger") };
    }
    const auto* Previous = VerifiedCampaignState.FindLatestGeneratedDeparture(Launch.MissionId, Modules->RegionId);
    FGirlSaviorRuntimeExpeditionPlan BuiltPlan;
    FGirlSaviorRuntimeExpeditionContent BuiltContent;
    TArray<FGirlSaviorResolvedExpeditionPuzzle> Puzzle;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    auto Candidate = Launch;
    const auto Reject = [&](const FString& Reason)
    {
        UE_LOG(LogGirlSaviorGeneratedExpedition, Warning,
            TEXT("Runtime Table departure rejected mission=%s seed=%d attempts=%d subject=%s reason=%s"),
            *Launch.MissionId.ToString(), Seed, Diagnostics.Attempts, *Diagnostics.SubjectId.ToString(), *Reason);
        OutError = LOCTEXT("RuntimeTableAssemblyUnavailable", "Не удалось собрать маршрут вылазки.");
        return false;
    };
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    using EFault = EGirlSaviorGeneratedLaunchFault;
    if (Fault == EFault::FailReadiness) { Candidate.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::Fail; }
    else if (Fault == EFault::TimeoutReadiness) { Candidate.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::RemainPending; }
    else if (Fault == EFault::MissingGateRegistration) { Candidate.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::RemoveGeneratedGate; }
    else if (Fault != EFault::None) { return Reject(TEXT("Development fixture rejected placement.")); }
#endif
    if (Poll)
    {
        const auto Status = PollMissionRoute(Poll->Job, *Modules, *Table, Request,
            Launch.PermanentBuild.ExperienceRules.MaximumLevel, Launch.bReplayForResources,
            Previous ? &Previous->Geometry : nullptr, BuiltPlan, BuiltContent, Puzzle, Diagnostics);
        Poll->bPending = Status == EExpeditionPlanningStatus::Pending;
        if (Poll->bPending) return false;
        if (Status != EExpeditionPlanningStatus::Ready) return Reject(Diagnostics.Reason);
    }
    else if (!TryBuildMissionRoute(*Modules, *Table, Request, Launch.PermanentBuild.ExperienceRules.MaximumLevel,
        Launch.bReplayForResources, Previous ? &Previous->Geometry : nullptr, BuiltPlan, BuiltContent, Puzzle, Diagnostics))
    {
        return Reject(Diagnostics.Reason);
    }
    FGirlSaviorExpeditionLayoutRecord Record;
    Record.RunId = Launch.RunId;
    Record.Catalog = BuiltPlan.Catalog;
    Record.Destination = Modules->DestinationMap.ToSoftObjectPath();
    Record.RequestedPathLength = BuiltPlan.PrimaryPath.Num();
    Record.Layout = BuiltPlan.Layout;
    Record.Layout.Puzzles = MoveTemp(Puzzle);
    if (!ReadEntry(Record.Layout, Record) || !PreparePuzzleSpec(Record.Layout, Candidate, EPuzzleAssignment::NewTableRun)
        || !PrepareGeneratedSpec(*Modules, Record.Layout, Candidate, BuiltPlan))
    {
        return Reject(TEXT("Entry, puzzle or mission payload failed admission."));
    }
    const auto Plan = MakeShared<FGirlSaviorRuntimeExpeditionPlan>(MoveTemp(BuiltPlan));
    Record.RuntimePlan = Plan;
    Record.RuntimeContent = MakeShared<FGirlSaviorRuntimeExpeditionContent>(MoveTemp(BuiltContent));
    Candidate.AssemblyCatalog = Modules;
    Candidate.AssemblyRecord = MakeShared<FGirlSaviorExpeditionLayoutRecord>(MoveTemp(Record));
    Candidate.bRememberGeneratedDeparture = true;
    Launch = MoveTemp(Candidate);
    const auto& Load = Plan->Load;
    const auto Turns = MeasureTableRouteTurns(*Plan);
    const auto Density = MeasureTableCombatDensity(*Plan, *Modules);
    UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
        TEXT("Table encounters mission=%s seed=%d large=%d combat=%d ordinary=%d trials=%d"),
        *Launch.MissionId.ToString(), Seed, Density.LargeRooms, Density.CombatRooms, Density.OrdinaryRooms, Density.Challenges);
    UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
        TEXT("Table load mission=%s seed=%d early=%d primary=%d optional=%d detours=%d alternate=%d optionalAlt=%d detoursAlt=%d map=%d straight=%d repeats=%d"),
        *Launch.MissionId.ToString(), Seed, Load.Early.Mandatory, Load.Primary.Mandatory, Load.Primary.Optional,
        Load.Primary.Detours, Load.Alternate.Mandatory, Load.Alternate.Optional, Load.Alternate.Detours, Load.WholeMap,
        Turns.LongestStraight, Turns.LongestRepeat);
    for (const auto& Room : Plan->Layout.Rooms)
    {
        if (Room.VariantId.ToString().StartsWith(TEXT("Runtime.Transit.")) || (Room.bRiskBranch && Room.RoleId == TEXT("SpurHost")))
        {
            UE_LOG(LogGirlSaviorGeneratedExpedition, Log, TEXT("Table variety seed=%d room=%s role=%s risk=%d"),
                Seed, *Room.SlotId.ToString(), *Room.RoleId.ToString(), Room.bRiskBranch);
        }
    }
    UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
        TEXT("Runtime Table departure admitted run=%s mission=%s profile=%s revision=%d primary=%d alternate=%d rooms=%d spurs=%d seed=%d attempts=%d placements=%d limitedVariety=%d preflightMs=%.3f"),
        *Launch.RunId.ToString(), *Launch.MissionId.ToString(), *Plan->ProfileId.ToString(), Plan->ProfileRevision,
        Plan->PrimaryPath.Num(), Plan->AlternatePath.Num(), Plan->Layout.Rooms.Num(), Plan->Spurs.Num(), Seed,
        Diagnostics.Attempts, Diagnostics.ExaminedPlacements, Diagnostics.bLimitedVariety, (FPlatformTime::Seconds() - StartedAt) * 1000.0);
    return true;
}

}

#undef LOCTEXT_NAMESPACE
