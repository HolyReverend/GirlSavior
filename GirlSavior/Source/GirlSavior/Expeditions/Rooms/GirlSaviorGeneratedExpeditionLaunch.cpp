#include "Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.h"

#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/BoxComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Engine/Level.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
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
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyGraph.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Rooms/GirlSaviorFixedResourceGatheringRouteValidation.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Misc/FileHelper.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "UObject/Package.h"

#define LOCTEXT_NAMESPACE "GirlSaviorGeneratedExpedition"
DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorGeneratedExpedition, Log, All);

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
constexpr TCHAR ShellMap[] = TEXT("/Game/Maps/TestMaps/RescueLioraGenerated");
constexpr TCHAR CatalogPath[] =
    TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLiora.DA_ExpeditionAssembly_RescueLiora");
constexpr TCHAR PuzzleCatalogPath[] =
    TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraPuzzles.DA_ExpeditionAssembly_RescueLioraPuzzles");
constexpr TCHAR SideWitnessPath[] =
    TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_Expedition_RescueLioraPuzzleSide.DA_Expedition_RescueLioraPuzzleSide");
constexpr TCHAR FixedWitnessReason[] = TEXT("Development fixed puzzle witness.");

struct FGatheringAssemblyRegistration
{
    FName MissionId;
    FName RegionId;
    const TCHAR* CatalogPath;
    const TCHAR* ShellPackage;
};

const FGatheringAssemblyRegistration GatheringRegistrations[] = {
    {TEXT("ResourceGathering.Weapon"), TEXT("Abyss.Start"),
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_ResourceGathering.DA_ExpeditionAssembly_ResourceGathering"),
        TEXT("/Game/Maps/TestMaps/ResourceGatheringGenerated")},
    {TEXT("ResourceGathering.Borderland"), TEXT("Abyss.Borderland"),
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_ResourceGatheringBorderland.DA_ExpeditionAssembly_ResourceGatheringBorderland"),
        TEXT("/Game/Maps/TestMaps/ResourceGatheringBorderlandGenerated")},
};

const FGatheringAssemblyRegistration* FindGatheringRegistration(const FGirlSaviorExpeditionSpec& Spec)
{
    if (Spec.Mode == EGirlSaviorExpeditionMode::ResourceGathering
        && Spec.RouteTopology == EGirlSaviorExpeditionRouteTopology::FixedTwoBranchResourceGathering)
    {
        for (const auto& Registration : GatheringRegistrations)
        {
            if (Spec.MissionId == Registration.MissionId && Spec.RegionId == Registration.RegionId)
            {
                return &Registration;
            }
        }
    }
    return nullptr;
}

struct FWeaponAssemblyRegistration
{
    FName MissionId;
    FName WeaponId;
    FName PickupSourceId;
    FName FinalCacheId;
    const TCHAR* CatalogPath;
    const TCHAR* ShellPackage;
    const TCHAR* FixedMapPackage;
};

const FWeaponAssemblyRegistration WeaponRegistrations[] = {
    {TEXT("WeaponSearch.Shotgun"), TEXT("Shotgun"), TEXT("SupplyVault.ShotgunPickup"), TEXT("SupplyVault.FinalCache"),
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_SupplyVault.DA_ExpeditionAssembly_SupplyVault"),
        TEXT("/Game/Maps/TestMaps/SupplyVaultGenerated"), TEXT("/Game/Maps/TestMaps/SupplyVault")},
    {TEXT("WeaponSearch.AssaultRifle"), TEXT("AssaultRifle"), TEXT("AbandonedGuardroom.AssaultRiflePickup"),
        TEXT("AbandonedGuardroom.FinalCache"),
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_AbandonedGuardroom.DA_ExpeditionAssembly_AbandonedGuardroom"),
        TEXT("/Game/Maps/TestMaps/AbandonedGuardroomGenerated"), TEXT("/Game/Maps/TestMaps/AbandonedGuardroom")},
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

bool MatchesCheckpointObjective(const FGirlSaviorExpeditionSpec& Spec, const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    if (FindWeaponRegistration(Spec))
    {
        return Checkpoint.Objective.Kind == EGirlSaviorExpeditionObjectiveKind::WeaponPickup
            && Checkpoint.Objective.ObjectiveId == TEXT("FindWeapon");
    }
    return Checkpoint.Objective.ObjectiveId == GetGeneratedExpeditionObjectiveId(Spec);
}

bool MatchesGeneratedCatalog(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionSpec& Spec)
{
    if (!IsSupportedGeneratedCatalogPath(Spec, FSoftObjectPath(&Catalog)) || Catalog.MissionId != Spec.MissionId
        || Catalog.ObjectiveId != GetGeneratedExpeditionObjectiveId(Spec))
    {
        return false;
    }
    const FString Package = Catalog.DestinationMap.ToSoftObjectPath().GetLongPackageName();
    if (const auto* Gathering = FindGatheringRegistration(Spec))
    {
        return Package == Gathering->ShellPackage && Catalog.RegionId == Spec.RegionId
            && Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering;
    }
    if (const auto* Weapon = FindWeaponRegistration(Spec))
    {
        return Package == Weapon->ShellPackage && Catalog.RegionId == TEXT("Abyss.Start")
            && Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch;
    }
    return Package == ShellMap && Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::Rescue;
}

void UpdateColdTransform(const AActor* Actor)
{
    if (auto* Root = Actor ? Actor->GetRootComponent() : nullptr; Root && !Root->IsRegistered())
    {
        Root->UpdateComponentToWorld();
    }
}

bool RequiresGateForLength(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, int32 Length)
{
    return Catalog.Shapes.ContainsByPredicate([Length](const auto& Shape)
    {
        return Shape.PathLength == Length
            && Shape.Slots.ContainsByPredicate([](const auto& Slot) { return Slot.bRequiresBlockingPuzzle; });
    });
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

bool MatchesRecordedPathChoice(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionLayoutRecord& Record)
{
    if (Record.bAuthoredFallback && Record.FallbackReason == FixedWitnessReason)
    {
        return Record.Layout.Puzzle.IsSet() && Record.Layout.Request.Seed == 0 && Record.RequestedPathLength == Record.Layout.PathLength;
    }
    if (!Catalog.Shapes.ContainsByPredicate([&Record](const auto& Shape) { return Shape.PathLength == Record.RequestedPathLength; }))
    {
        return false;
    }
    if (Record.Layout.Request.Budget.TypeSnapshot.IsSet()
        && Record.RequestedPathLength != ResolveRequestedExpeditionPathLength(Catalog, Record.Layout.Request))
    {
        return false;
    }
    if (!Record.bAuthoredFallback)
    {
        return Record.Layout.PathLength == Record.RequestedPathLength;
    }
    return RequiresGateForLength(Catalog, Record.RequestedPathLength)
        == (Record.Layout.Puzzle.IsSet() && Record.Layout.Puzzle->Role == EGirlSaviorExpeditionPuzzleRole::Blocking);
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

bool PreparePuzzleSpec(FGirlSaviorResolvedExpeditionLayout& Layout, FGirlSaviorExpeditionLaunch& Launch, bool bKeepRecordedAwards)
{
    if (!Layout.Puzzle.IsSet())
    {
        return true;
    }
    auto& Puzzle = Layout.Puzzle.GetValue();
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
            || !GirlSavior::Puzzles::TryResolveGateReward(Budget, *Spec.CombatLootProfile, ExpectedAwards))
        {
            return false;
        }
        ExpectedInputs = {Gate->RequestSourceId, Gate->VaseSourceId};
    }
    else if (Puzzle.Role != EGirlSaviorExpeditionPuzzleRole::Side || !Plates || Plates->Tier != Puzzle.Tier
        || !Plates->IsValidDefinition(Error)
        || GirlSavior::ExpeditionSelection::ResolveExpeditionContentTier(Layout.Request.Budget, false) < Puzzle.Tier
        || !GirlSavior::Puzzles::TryResolveSidePuzzleReward(Budget, Puzzle.Tier, *Spec.CombatLootProfile, ExpectedAwards))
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
    if (bKeepRecordedAwards)
    {
        if (Puzzle.InputOrder != ExpectedInputs || Puzzle.Awards.Num() != ExpectedAwards.Num()
            || ExpectedAwards.ContainsByPredicate([&Puzzle](const auto& Row)
            { return !Puzzle.Awards.Contains(Row); }))
        {
            return false;
        }
    }
    else
    {
        Puzzle.Awards = MoveTemp(ExpectedAwards);
        Puzzle.InputOrder = MoveTemp(ExpectedInputs);
    }
    Spec.FixedPuzzleId = Puzzle.PuzzleId;
    Spec.FixedPuzzleAwards = Puzzle.Awards;
    Spec.FixedPlatesDefinition = Plates;
    Launch.AssemblyDependencies.AddUnique(Definition);
    return true;
}

FGirlSaviorResolvedWaveSettings DescribeAuthoredWave(const UGirlSaviorWaveProfile* Profile, const UGirlSaviorWaveSettings* Settings)
{
    return Profile && Settings
        ? FGirlSaviorResolvedWaveSettings{ Profile->TargetCount, Profile->RefillThreshold, Profile->Interval, Settings->MaxGroupSize }
        : FGirlSaviorResolvedWaveSettings{};
}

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

bool HasVerifiedGatheringFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionLaunch& Launch,
    FString& OutReason)
{
    const auto& Selected = Launch.MissionSpec;
    const auto* Definition = Catalog.FallbackDefinition.LoadSynchronous();
    FText Error;
    if (!Definition || (!Launch.MissionDefinition.IsNull() && FSoftObjectPath(Definition) != Launch.MissionDefinition)
        || !Definition->ValidateDefinition(Error))
    {
        OutReason = TEXT("The Gathering fallback must use the selected authored definition.");
        return false;
    }
    const auto Authored = Definition->MakeSpec();
    if (Authored.Mode != Selected.Mode || Authored.RouteTopology != Selected.RouteTopology
        || Authored.MissionId != Selected.MissionId || Authored.RegionId != Selected.RegionId
        || Authored.DestinationMap != Selected.DestinationMap || Authored.CombatLootProfile != Selected.CombatLootProfile
        || Authored.ResourceGathering.ObjectiveId != Selected.ResourceGathering.ObjectiveId
        || Authored.ResourceGathering.EarlyTargetCacheId != Selected.ResourceGathering.EarlyTargetCacheId
        || Authored.ResourceGathering.SharedTargetCacheId != Selected.ResourceGathering.SharedTargetCacheId
        || Authored.ResourceGathering.ObjectiveAwards != Selected.ResourceGathering.ObjectiveAwards)
    {
        OutReason = TEXT("The Gathering fallback does not match the card, region, objective or rewards.");
        return false;
    }
    const auto* World = Definition->DestinationMap.LoadSynchronous();
    if (!World || !World->PersistentLevel)
    {
        OutReason = TEXT("The authored Gathering map is unavailable.");
        return false;
    }
    const AGirlSaviorCombatEncounter* Encounter = nullptr;
    const AGirlSaviorExpeditionRoute* Route = nullptr;
    for (const AActor* Actor : World->PersistentLevel->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorCombatEncounter>(Actor))
        {
            if (Encounter)
            {
                OutReason = TEXT("The authored Gathering fallback has multiple encounters.");
                return false;
            }
            Encounter = Candidate;
        }
        if (const auto* Candidate = Cast<AGirlSaviorExpeditionRoute>(Actor); Candidate && Candidate->MissionId == Selected.MissionId)
        {
            if (Route)
            {
                OutReason = TEXT("The authored Gathering fallback has multiple matching routes.");
                return false;
            }
            Route = Candidate;
        }
    }
    using EKind = EGirlSaviorExpeditionInteractionKind;
    if (!Route || !Encounter || Encounter->ExpeditionRoute != Route
        || !Route->EarlyExtraction || Route->EarlyExtraction->InteractionKind != EKind::EarlyExtraction
        || !Route->FinalExtraction || Route->FinalExtraction->InteractionKind != EKind::FinalExtraction)
    {
        OutReason = TEXT("The Gathering fallback is missing its encounter, matching route or exits.");
        return false;
    }
    for (const AActor* Actor : World->PersistentLevel->Actors)
    {
        UpdateColdTransform(Actor);
    }
    FGirlSaviorResolvedFixedResourceGatheringRoute Resolved;
    if (!TryResolveFixedResourceGatheringRoute(Authored, *Route, *Encounter, Resolved, Error)
        || !Route->ValidateGatheringPayload(Authored, *Encounter, Resolved, Error))
    {
        OutReason = Error.ToString();
        return false;
    }
    for (const auto* Cache : {Resolved.EarlyCache, Resolved.SharedCache, Resolved.FinalCache})
    {
        TArray<FGirlSaviorMaterialAward> Awards;
        if (!Cache->CacheDefinition->TryValidateAwards(*Authored.CombatLootProfile->MaterialTable, Awards, Error))
        {
            OutReason = Error.ToString();
            return false;
        }
    }
    return true;
}

bool TryUseGatheringFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionLaunch& Launch,
    int32 Seed, int32 Attempts, const FString& GenerationError, bool bAllowFallback, FText& OutError)
{
    FString FallbackError;
    const bool bFallbackReady = bAllowFallback && HasVerifiedGatheringFallback(Catalog, Launch, FallbackError);
    UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
        TEXT("Gathering assembly run=%s mission=%s seed=%d attempts=%d fallback=%d reason=%s fallbackError=%s"),
        *Launch.RunId.ToString(), *Launch.MissionId.ToString(), Seed, Attempts, bFallbackReady, *GenerationError, *FallbackError);
    OutError = bFallbackReady ? FText::GetEmpty()
        : LOCTEXT("AssemblyUnavailable", "Не удалось собрать маршрут вылазки. Попробуйте ещё раз со Стола.");
    return bFallbackReady;
}

bool HasVerifiedWeaponFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionLaunch& Launch)
{
    const auto& Selected = Launch.MissionSpec;
    const auto* Weapon = FindWeaponRegistration(Selected);
    const auto* Definition = Catalog.FallbackDefinition.LoadSynchronous();
    FText Error;
    if (!Weapon || !Definition || FSoftObjectPath(Definition) != Launch.MissionDefinition
        || !Definition->ValidateDefinition(Error))
    {
        return false;
    }
    const auto Authored = Definition->MakeSpec();
    if (FindWeaponRegistration(Authored) != Weapon || Authored.DestinationMap != Selected.DestinationMap
        || Authored.DestinationMap.ToSoftObjectPath().GetLongPackageName() != Weapon->FixedMapPackage
        || Authored.CombatLootProfile != Selected.CombatLootProfile || !IsValid(Authored.CombatLootProfile)
        || !IsValid(Authored.CombatLootProfile->MaterialTable))
    {
        return false;
    }
    const auto* World = Definition->DestinationMap.LoadSynchronous();
    if (!World || !World->PersistentLevel)
    {
        return false;
    }
    const AGirlSaviorCombatEncounter* Encounter = nullptr;
    for (const AActor* Actor : World->PersistentLevel->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorCombatEncounter>(Actor))
        {
            if (Encounter)
            {
                return false;
            }
            Encounter = Candidate;
        }
    }
    const auto* Route = Encounter ? Encounter->ExpeditionRoute.Get() : nullptr;
    if (!Route || Route->GetLevel() != World->PersistentLevel || Route->MissionId != Selected.MissionId
        || Encounter->bWavesEnabled || !IsValid(Encounter->SafeArea)
        || Authored.Rooms.Num() != 3 || Encounter->Rooms.Num() != Authored.Rooms.Num())
    {
        return false;
    }
    using EKind = EGirlSaviorExpeditionInteractionKind;
    const auto ValidPoint = [World](const AGirlSaviorExpeditionInteractionPoint* Point, EKind Kind)
    {
        return IsValid(Point) && Point->GetLevel() == World->PersistentLevel && Point->InteractionKind == Kind
            && IsValid(Point->InteractionVolume) && Point->InteractionVolume->IsQueryCollisionEnabled()
            && Point->InteractionVolume->GetScaledBoxExtent().GetMin() > 0.0;
    };
    if (!ValidPoint(Route->WeaponPickup, EKind::WeaponPickup) || Route->WeaponPickup->SourceId != Weapon->PickupSourceId
        || !ValidPoint(Route->EarlyExtraction, EKind::EarlyExtraction)
        || !ValidPoint(Route->FinalExtraction, EKind::FinalExtraction))
    {
        return false;
    }
    for (const AActor* Actor : World->PersistentLevel->Actors)
    {
        UpdateColdTransform(Actor);
    }
    for (const auto* Point : {Route->EarlyExtraction.Get(), Route->FinalExtraction.Get(), Route->WeaponPickup.Get()})
    {
        if (!Point->InteractionVolume->IsRegistered())
        {
            Point->InteractionVolume->UpdateComponentToWorld();
        }
    }
    TArray<AGirlSaviorCombatRoom*> Rooms;
    for (const auto& Step : Authored.Rooms)
    {
        const auto* const Room = Encounter->Rooms.FindByPredicate([&Step](const auto& Candidate)
        {
            return IsValid(Candidate) && Candidate->RoomId == Step.RoomId;
        });
        if (!Room || !(*Room)->Volume || (*Room)->GetLevel() != World->PersistentLevel)
        {
            return false;
        }
        Rooms.Add(Room->Get());
    }
    const AGirlSaviorCombatDoor* ClearGate = nullptr;
    for (int32 Index = 0; Index < Rooms.Num() - 1; ++Index)
    {
        const auto* From = Rooms[Index];
        const auto* To = Rooms[Index + 1];
        const auto* Forward = From->Neighbors.FindByPredicate([To](const auto& Link) { return Link.Room == To; });
        const auto* Back = To->Neighbors.FindByPredicate([From](const auto& Link) { return Link.Room == From; });
        const auto* Door = Forward ? Forward->Door.Get() : nullptr;
        const bool bClosed = Authored.Rooms[Index].Rule == EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies;
        if (!Forward || !Back || Back->Door.Get() != Door || bClosed != (Index == 1)
            || From->Neighbors.Num() != Index + 1 || (Door && Door->GetLevel() != World->PersistentLevel)
            || (bClosed ? (!Door || Door->bStartsOpen || !IsValid(Door->Bounds)) : (Door && !Door->bStartsOpen)))
        {
            return false;
        }
        if (bClosed)
        {
            ClearGate = Door;
        }
    }
    const auto* RewardRoom = Rooms.Last();
    if (!ClearGate || !GirlSavior::ExpeditionValidation::IsWeaponExitOnOpenApproach(Rooms, 1, *ClearGate,
            Route->EarlyExtraction->InteractionVolume->GetComponentLocation())
        || RewardRoom->Neighbors.Num() != 1
        || !RewardRoom->ContainsPoint(Route->WeaponPickup->GetActorLocation())
        || !RewardRoom->ContainsPoint(Route->FinalExtraction->GetActorLocation()))
    {
        return false;
    }

    using ERole = EGirlSaviorEnemyRole;
    const bool bShotgun = Weapon->WeaponId == TEXT("Shotgun");
    TArray<ERole> ExpectedClear = bShotgun ? TArray<ERole>{ERole::Pursuer, ERole::Pursuer, ERole::Shooter}
        : TArray<ERole>{ERole::Pursuer, ERole::Shooter, ERole::Charger};
    int32 IntroCount = 0;
    TSet<const AGirlSaviorEnemyCharacter*> SeenEnemies;
    for (const AGirlSaviorEnemyCharacter* Enemy : Encounter->PlacedEnemies)
    {
        if (!IsValid(Enemy) || Enemy->GetLevel() != World->PersistentLevel || SeenEnemies.Contains(Enemy)
            || !IsValid(Enemy->Definition) || !Enemy->Definition->IsValidForSpawn()
            || !IsValid(Enemy->FixtureRoomBounds) || !Enemy->IsInFixtureRoom(Enemy->GetActorLocation()))
        {
            return false;
        }
        SeenEnemies.Add(Enemy);
        const auto Role = Enemy->Definition->Role;
        const bool bIntro = Rooms[0]->ContainsPoint(Enemy->GetActorLocation());
        const bool bClear = Rooms[1]->ContainsPoint(Enemy->GetActorLocation());
        if (bIntro == bClear || RewardRoom->ContainsPoint(Enemy->GetActorLocation()))
        {
            return false;
        }
        if (bIntro)
        {
            if (Role != (bShotgun ? ERole::Pursuer : ERole::Shooter) || ++IntroCount != 1)
            {
                return false;
            }
        }
        else
        {
            const int32 RoleIndex = ExpectedClear.IndexOfByKey(Role);
            if (RoleIndex == INDEX_NONE)
            {
                return false;
            }
            ExpectedClear.RemoveAtSwap(RoleIndex);
        }
    }
    int32 FinalCacheCount = 0;
    for (const auto& Cache : Route->LootCaches)
    {
        TArray<FGirlSaviorMaterialAward> Awards;
        if (!ValidPoint(Cache, EKind::LootCache) || !Cache->CacheDefinition
            || !Cache->CacheDefinition->TryValidateAwards(*Authored.CombatLootProfile->MaterialTable, Awards, Error))
        {
            return false;
        }
        if (Cache->CacheId == Weapon->FinalCacheId)
        {
            if (!Cache->bRequiresObjective || Cache->RequiredRoomId != RewardRoom->RoomId
                || !RewardRoom->ContainsPoint(Cache->GetActorLocation()))
            {
                return false;
            }
            ++FinalCacheCount;
        }
    }
    return IntroCount == 1 && ExpectedClear.IsEmpty() && FinalCacheCount == 1;
}

bool TryUseWeaponFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionLaunch& Launch,
    int32 Seed, const FString& GenerationError, bool bAllowFallback, FText& OutError)
{
    const bool bFallbackReady = bAllowFallback && HasVerifiedWeaponFallback(Catalog, Launch);
    UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
        TEXT("Weapon assembly run=%s mission=%s seed=%d fallback=%d reason=%s"),
        *Launch.RunId.ToString(), *Launch.MissionId.ToString(), Seed, bFallbackReady, *GenerationError);
    OutError = bFallbackReady ? FText::GetEmpty()
        : LOCTEXT("WeaponAssemblyUnavailable", "Не удалось собрать маршрут или открыть исходную карту поиска оружия.");
    return bFallbackReady;
}

bool ReadVerifiedAuthoredFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionSpec& Selected,
    const FGirlSaviorExpeditionAssemblyRequest& Request, FGirlSaviorExpeditionLayoutRecord& Record, FString& OutReason,
    const UGirlSaviorExpeditionDefinition* Witness = nullptr, const FGirlSaviorExpeditionAssemblyVariant* Variant = nullptr)
{
    const auto* Definition = Witness ? Witness : Catalog.FallbackDefinition.LoadSynchronous();
    FText DefinitionError;
    if (!Definition || Definition->MissionId != Selected.MissionId || Definition->Mode != Selected.Mode
        || Definition->RescuedHeroineId != Selected.RescuedHeroineId || (!Variant && Definition->DestinationMap != Selected.DestinationMap)
        || !Definition->ValidateDefinition(DefinitionError) || (Witness != nullptr) != (Variant != nullptr)
        || Definition->RouteTopology != EGirlSaviorExpeditionRouteTopology::FixedTwoBranchRescue
        || Definition->RescueChargeDurationSeconds != Selected.RescueChargeDurationSeconds
        || Definition->CombatLootProfile != Selected.CombatLootProfile || Definition->RescueObjectiveAwards != Selected.RescueObjectiveAwards)
    {
        OutReason = TEXT("The authored fallback does not match the selected rescue and rewards.");
        return false;
    }
    const auto* FallbackWorld = Definition->DestinationMap.LoadSynchronous();
    const AGirlSaviorExpeditionRoute* Route = nullptr;
    if (FallbackWorld && FallbackWorld->PersistentLevel)
    {
        for (const AActor* Actor : FallbackWorld->PersistentLevel->Actors)
        {
            if (const auto* Candidate = Cast<AGirlSaviorExpeditionRoute>(Actor); Candidate && Candidate->MissionId == Selected.MissionId)
            {
                if (Route)
                {
                    OutReason = TEXT("The fallback contains multiple mission routes.");
                    return false;
                }
                Route = Candidate;
            }
        }
    }
    if (!Route || !Route->RescuePortal || !Route->EarlyExtraction || !Route->FinalExtraction || !Route->FixedRescueRoute.Layout)
    {
        OutReason = TEXT("Fallback room manifest or rescue interaction is missing.");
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
    const bool bBlocking = Variant && Variant->PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Blocking;
    const bool bSide = Variant && Variant->PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Side;
    if (bBlocking != IsValid(Route->FixedPuzzle) || bSide != IsValid(Route->FixedSidePuzzle))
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
            OutReason = TEXT("The authored vase binding does not match the catalog fallback.");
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
        OutReason = TEXT("Fallback room manifest is incompatible. ") + FString::Join(Errors, TEXT(" "));
        return false;
    }

    const AGirlSaviorCombatEncounter* Encounter = nullptr;
    for (const AActor* Actor : FallbackWorld->PersistentLevel->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorCombatEncounter>(Actor); Candidate && Candidate->ExpeditionRoute == Route)
        {
            if (Encounter)
            {
                OutReason = TEXT("The fallback contains multiple encounters for the same route.");
                return false;
            }
            Encounter = Candidate;
        }
    }
    if (!Encounter || (Encounter->bWavesEnabled && (!Encounter->WaveSettings || !Encounter->WaveSettings->IsConfigurationValid())))
    {
        OutReason = TEXT("The fallback encounter or its saved wave settings are unavailable.");
        return false;
    }

    const auto& ExpectedRooms = Variant ? Definition->Rooms : Selected.Rooms;
    const auto* ArenaStep = ExpectedRooms.FindByPredicate([](const auto& Step) { return Step.Rule == EGirlSaviorExpeditionRoomRule::EvacuateHeroine; });
    const auto* FinalStep = ExpectedRooms.FindByPredicate([](const auto& Step) { return Step.Rule == EGirlSaviorExpeditionRoomRule::RewardRoom; });
    if (!ArenaStep || !FinalStep || Manifest.Rooms.Num() != ExpectedRooms.Num())
    {
        OutReason = TEXT("Fallback room identities no longer match the approved mission.");
        return false;
    }

    Record.Layout = {};
    auto& Layout = Record.Layout;
    Layout.Request = Request;
    Layout.CatalogRevision = Catalog.Revision;
    Layout.ShapeId = TEXT("Rescue.Liora.Authored");
    Layout.AlgorithmRevision = Variant ? 2 : 1;
    Layout.GridStepCm = Manifest.Standard->GridStepCm;
    Layout.bHasPocket = Layout.bPocketRequested = bSide;
    if (Variant)
    {
        Layout.Puzzle = ResolveAuthoredPuzzle(*Variant, bBlocking ? Route->FixedPuzzle->RoomId : Route->FixedSidePuzzle->RoomId,
            bBlocking ? Binding.PuzzleGateConnectionId : NAME_None);
    }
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
        OutReason = TEXT("Fallback objective gate no longer connects the arena and final exit.");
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
            OutReason = TEXT("Fallback contains an unrecognized combat room.");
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
        OutReason = TEXT("Fallback has no complete recorded route from entry to final extraction.");
        return false;
    }
    if (bBlocking)
    {
        const auto Shut = FindDistances(EGirlSaviorExpeditionGatePurpose::Puzzle);
        const auto* Connection = Manifest.Connections.FindByPredicate([&Binding](const auto& Row)
            { return Row.ConnectionId == Binding.PuzzleGateConnectionId; });
        const auto* Door = Connection ? Cast<AGirlSaviorCombatDoor>(Connection->InsertActor) : nullptr;
        if (!Door || Door->bStartsOpen || Connection->InsertKind != EGirlSaviorRoomInsert::Gate
            || !Shut.Contains(Layout.Puzzle->RoomId) || !Shut.Contains(Binding.EarlyExitRoomId) || Shut.Contains(ArenaStep->RoomId))
        {
            OutReason = TEXT("The authored puzzle gate does not preserve the approach and retreat.");
            return false;
        }
    }
    Record.Destination = Definition->DestinationMap.ToSoftObjectPath();
    Record.bAuthoredFallback = true;
    return TryCaptureGeneratedLayoutSources(*Route, Manifest, Record, OutReason);
}

bool PrepareGeneratedSpec(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorResolvedExpeditionLayout& Layout,
    FGirlSaviorExpeditionLaunch& Launch)
{
    const bool bGathering = Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering;
    const bool bWeaponSearch = Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch;
    const auto* Shape = Catalog.Shapes.FindByPredicate([&Layout](const auto& Entry) { return Entry.ShapeId == Layout.ShapeId; });
    if (bWeaponSearch && (!Shape || !Shape->AlternatePath.IsEmpty() || Layout.bHasPocket || Layout.Puzzle.IsSet()
        || Launch.bReplayForResources || !Shape->Slots.ContainsByPredicate([](const auto& Slot)
        {
            return Slot.RoleId == TEXT("WeaponIntroduction");
        })))
    {
        return false;
    }
    TArray<EGirlSaviorEnemyRole> GatheringEnemyRoles;
    if (bGathering)
    {
        const auto& Gathering = Launch.MissionSpec.ResourceGathering;
        if (!Shape || !HasGatheringRouteBindings(*Shape, Gathering.EarlyTargetCacheId, Gathering.SharedTargetCacheId)
            || Layout.bHasPocket || Layout.Puzzle.IsSet())
        {
            return false;
        }
        const int32 BranchRoomCount = Shape->PathLength <= 10 ? 1 : 2;
        int32 MergeIndex = 0;
        while (Shape->PrimaryPath[MergeIndex] == Shape->AlternatePath[MergeIndex])
        {
            ++MergeIndex;
        }
        const FName MergeRoomId = Shape->PrimaryPath[MergeIndex + BranchRoomCount];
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
        const auto* Template = Catalog.Templates.FindByPredicate([&Row](const auto& Entry) { return Entry.TemplateId == Row.TemplateId; });
        UClass* ModuleClass = Template ? Template->ModuleClass.LoadSynchronous() : nullptr;
        if (!ModuleClass)
        {
            return false;
        }
        Launch.AssemblyDependencies.AddUnique(ModuleClass);
        for (const auto* Path : { &Row.WaveProfile, &Row.ActiveRescueWaveProfile })
        {
            if (!Path->IsNull())
            {
                if (bWeaponSearch)
                {
                    return false;
                }
                auto* Profile = Cast<UGirlSaviorWaveProfile>(Path->TryLoad());
                if (!Profile || !Profile->IsConfigurationValid())
                {
                    return false;
                }
                Launch.AssemblyDependencies.AddUnique(Profile);
                if (bGathering)
                {
                    if (!Row.ActiveRescueWaveProfile.IsNull())
                    {
                        return false;
                    }
                    if (Profile->bHasIntroduction)
                    {
                        GatheringEnemyRoles.AddUnique(Profile->IntroductionRole);
                    }
                    for (const auto& Recipe : Profile->Recipes)
                    {
                        for (const auto Role : Recipe.Roles)
                        {
                            GatheringEnemyRoles.AddUnique(Role);
                        }
                    }
                }
            }
        }
    }
    TArray<FGirlSaviorExpeditionRoomStep> Rooms;
    if (bWeaponSearch)
    {
        for (const FName RoomId : Shape->PrimaryPath)
        {
            const auto* Room = Layout.Rooms.FindByPredicate([RoomId](const auto& Row) { return Row.SlotId == RoomId; });
            if (!Room)
            {
                return false;
            }
            auto Rule = EGirlSaviorExpeditionRoomRule::PassThrough;
            if (Room->RoleId == TEXT("RequiredEncounter")) { Rule = EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies; }
            if (Room->RoleId == TEXT("FinalExit")) { Rule = EGirlSaviorExpeditionRoomRule::RewardRoom; }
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
    if (bGathering)
    {
        Launch.MissionSpec.EnemyRoles = MoveTemp(GatheringEnemyRoles);
    }
    Launch.MissionSpec.DestinationMap = Catalog.DestinationMap;
    Launch.ExpeditionMap = Catalog.DestinationMap;
    return true;
}

bool TryPrepareRecordedGeneratedSpec(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    FGirlSaviorResolvedExpeditionLayout& Layout, FGirlSaviorExpeditionLaunch& Launch,
    FGirlSaviorExpeditionAssemblyDiagnostics& OutDiagnostics)
{
    return ValidateResolvedExpeditionLayout(Layout, Catalog, OutDiagnostics)
        && PreparePuzzleSpec(Layout, Launch, true) && PrepareGeneratedSpec(Catalog, Layout, Launch);
}

bool TryReadRecordedAuthoredFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionLayoutRecord& Recorded, FGirlSaviorExpeditionLayoutRecord& Actual,
    FGirlSaviorExpeditionLaunch& Launch, FString& OutReason)
{
    const UGirlSaviorExpeditionDefinition* Witness = nullptr;
    const FGirlSaviorExpeditionAssemblyVariant* Variant = nullptr;
    if (Recorded.Layout.Puzzle.IsSet())
    {
        Variant = Catalog.Variants.FindByPredicate([&Recorded](const auto& Row) { return Row.VariantId == Recorded.Layout.Puzzle->VariantId; });
        if (Variant && Variant->VariantId == Catalog.BlockingPuzzleFallbackVariantId
            && Variant->PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Blocking)
        {
            Witness = Catalog.BlockingPuzzleFallbackDefinition.LoadSynchronous();
        }
        else if (Variant && Variant->PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Side
            && Recorded.FallbackReason == FixedWitnessReason)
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
    if (!ReadVerifiedAuthoredFallback(Catalog, Launch.MissionSpec, Recorded.Layout.Request, Actual, OutReason, Witness, Variant)
        || !PreparePuzzleSpec(Actual.Layout, Launch, false))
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

template<typename T>
bool HaveMatchingReplayRecords(const TArray<T>& Actual, const TArray<T>& Expected)
{
    return Actual.Num() == Expected.Num()
        && !Expected.ContainsByPredicate([&Actual](const T& Row) { return !Actual.Contains(Row); })
        && !Actual.ContainsByPredicate([&Expected](const T& Row) { return !Expected.Contains(Row); });
}

bool MatchesAuthoredFallback(const FGirlSaviorExpeditionLayoutRecord& Actual, const FGirlSaviorExpeditionLayoutRecord& Recorded)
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
        || !HaveMatchingReplayRecords(Layout.WallCaps, Expected.WallCaps) || Layout.Puzzle.IsSet() != Expected.Puzzle.IsSet())
    {
        return false;
    }
    if (!Layout.Puzzle.IsSet())
    {
        return true;
    }
    auto Puzzle = Layout.Puzzle.GetValue();
    if (!HaveMatchingReplayRecords(Puzzle.Awards, Expected.Puzzle->Awards))
    {
        return false;
    }
    Puzzle.Awards = Expected.Puzzle->Awards;
    return Puzzle == Expected.Puzzle.GetValue();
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
                || (HasSource(Early->SlotId, TEXT("Campfire"), TEXT("SupplyVault.Campfire"))
                    && HasSource(Find->SlotId, TEXT("Cache"), TEXT("SupplyVault.TrainingCache"))));
    }
    // Every admitted rescue has these bindings, including the authored fallback and puzzle witnesses.
    for (const FName Kind : {FName(TEXT("EarlyExit")), FName(TEXT("FinalExit")), FName(TEXT("RescuePortal")), FName(TEXT("Campfire"))})
    {
        const FName Role = Kind == TEXT("Campfire") ? FName(TEXT("EarlyExit"))
            : Kind == TEXT("RescuePortal") ? FName(TEXT("RescueArena")) : Kind;
        const auto* Room = Record.Layout.Rooms.FindByPredicate([Role](const auto& Row) { return Row.RoleId == Role; });
        if (!Room || !HasSource(Room->SlotId, Kind))
        {
            return false;
        }
    }
    if (!Record.Layout.Puzzle.IsSet())
    {
        return true;
    }

    const auto& Puzzle = Record.Layout.Puzzle.GetValue();
    return HasSource(Puzzle.RoomId, TEXT("Puzzle"), Puzzle.PuzzleId)
        && HasSource(Puzzle.RoomId, TEXT("Cache"), Puzzle.CacheId);
}

FGirlSaviorExpeditionLayoutRecord ReadCheckpointLayout(const FGirlSaviorExpeditionCheckpoint& Checkpoint, FName AssemblyObjectiveId)
{
    const auto& Route = Checkpoint.Route;
    const auto& Assembly = Route.Assembly;
    FGirlSaviorExpeditionLayoutRecord Record;
    Record.RunId = Checkpoint.RunId;
    Record.Destination = Checkpoint.DestinationMap;
    Record.Catalog = Assembly.Catalog;
    Record.bAuthoredFallback = Assembly.bAuthoredFallback;
    Record.FallbackReason = Assembly.FallbackReason;
    Record.RequestedPathLength = Assembly.RequestedPathLength;
    Record.EntryRoomId = Assembly.EntryOpening.RoomInstanceId;
    Record.EntryMarkerId = Assembly.EntryMarkerId;
    Record.EntryConnectionId = Assembly.EntryConnectionId;
    Record.EntryOpening = Assembly.EntryOpening;

    auto& Layout = Record.Layout;
    Layout.CatalogRevision = Assembly.CatalogRevision;
    Layout.AlgorithmRevision = Assembly.AlgorithmRevision;
    Layout.ShapeId = Assembly.ShapeId;
    Layout.GridStepCm = Assembly.GridStepCm;
    Layout.PathLength = Assembly.PathLength;
    Layout.SecondBranchRoomCount = Assembly.SecondBranchRoomCount;
    Layout.bPocketRequested = Assembly.bPocketRequested;
    Layout.bHasPocket = Assembly.bHasPocket;
    Layout.WallCaps = Assembly.WallCaps;

    auto& Request = Layout.Request;
    Request.MissionId = Checkpoint.MissionId;
    Request.ObjectiveId = AssemblyObjectiveId;
    Request.Seed = Assembly.Seed;
    Request.Eligibility = {Assembly.UnlockIds, Assembly.KnownThreatIds};
    auto& Budget = Request.Budget;
    Budget.Profile = Assembly.Profile;
    Budget.Progress = {Assembly.HeroLevel, Assembly.UnlockedWeaponCount, Assembly.RescuedHeroineCount,
        Assembly.WeaponRankSum, Assembly.SupportRankSum, Assembly.PassiveRankSum};
    Budget.MissionMultiplier = Assembly.MissionMultiplier;
    Budget.ProgressFraction = Assembly.ProgressFraction;
    Budget.DifficultyBudget = Assembly.DifficultyBudget;
    Budget.NormalizedDifficulty = Assembly.NormalizedDifficulty;
    Budget.BasePathLength = Assembly.BasePathLength;
    Budget.TypeSnapshot = Checkpoint.TypeSnapshot;

    Layout.Rooms.Reserve(Route.Rooms.Num());
    for (const auto& Row : Route.Rooms)
    {
        auto& Room = Layout.Rooms.AddDefaulted_GetRef();
        Room.SlotId = Row.RoomId;
        Room.TemplateId = Row.TemplateId;
        Room.VariantId = Row.VariantId;
        Room.RoleId = Row.RoleId;
        Room.ObjectiveId = Row.ObjectiveId;
        Room.GridCenter = Row.GridCenter;
        Room.YawQuarterTurns = Row.YawQuarterTurns;
        Room.bRiskBranch = Row.bRiskBranch;
        Room.ActiveOpeningIds = Row.ActiveOpeningIds;
        Room.WaveProfile = Row.WaveProfile;
        Room.ActiveRescueWaveProfile = Row.ActiveRescueWaveProfile;
        const auto& Wave = Row.WaveSettings;
        Room.ClosedGateApproaches = Wave.ClosedGateApproaches;
        Room.WaveSettings = {Wave.TargetCount, Wave.RefillThreshold, Wave.IntervalSeconds, Wave.MaximumGroupSize,
            Wave.ContentTier, Wave.EnemyHealthScale, Wave.EnemyDamageScale};
    }
    Layout.Connections.Reserve(Route.Connections.Num());
    for (const auto& Link : Route.Connections)
    {
        Layout.Connections.Add({Link.ConnectionId, Link.First, Link.Second, Link.InsertKind, Link.GatePurpose});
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
    if (!Puzzle.PuzzleId.IsNone())
    {
        Layout.Puzzle = FGirlSaviorResolvedExpeditionPuzzle{Puzzle.RoomId, Puzzle.PuzzleId, Puzzle.FamilyId, Puzzle.VariantId,
            Puzzle.GateConnectionId, Puzzle.CacheId, Puzzle.Role, Puzzle.Tier, Puzzle.Definition, Puzzle.InputOrder, Puzzle.Awards};
    }
    return Record;
}
}

bool IsSupportedGeneratedCatalogPath(const FGirlSaviorExpeditionSpec& Spec, const FSoftObjectPath& Path)
{
    if (const auto* Gathering = FindGatheringRegistration(Spec))
    {
        return Path == FSoftObjectPath(Gathering->CatalogPath);
    }
    if (const auto* Weapon = FindWeaponRegistration(Spec))
    {
        return Path == FSoftObjectPath(Weapon->CatalogPath);
    }
    return Spec.Mode == EGirlSaviorExpeditionMode::HeroineRescue
        && Spec.RouteTopology == EGirlSaviorExpeditionRouteTopology::FixedTwoBranchRescue && Spec.MissionId == TEXT("Rescue.Liora")
        && (Path == FSoftObjectPath(CatalogPath) || Path == FSoftObjectPath(PuzzleCatalogPath));
}

FName GetGeneratedExpeditionObjectiveId(const FGirlSaviorExpeditionSpec& Spec)
{
    if (Spec.Mode == EGirlSaviorExpeditionMode::WeaponSearch)
    {
        return Spec.RewardWeaponId;
    }
    return Spec.Mode == EGirlSaviorExpeditionMode::ResourceGathering ? Spec.ResourceGathering.ObjectiveId : Spec.RescuedHeroineId;
}

bool IsGeneratedExpeditionShell(const UWorld& World)
{
    const FString Package = UWorld::RemovePIEPrefix(World.GetPackage()->GetName());
    if (Package == ShellMap)
    {
        return true;
    }
    for (const auto& Gathering : GatheringRegistrations)
    {
        if (Package == Gathering.ShellPackage)
        {
            return true;
        }
    }
    for (const auto& Weapon : WeaponRegistrations)
    {
        if (Package == Weapon.ShellPackage)
        {
            return true;
        }
    }
    return false;
}

bool TryCaptureGeneratedCheckpointLayout(const FGirlSaviorExpeditionLaunch& Launch,
    FGirlSaviorExpeditionCheckpoint& Checkpoint, FString& OutReason)
{
    const auto* Record = Launch.AssemblyRecord.Get();
    if (!Record || !Launch.RunId.IsValid() || Record->RunId != Launch.RunId || Record->RunId != Checkpoint.RunId
        || Record->Layout.Request.MissionId != Checkpoint.MissionId
        || Record->Layout.Request.ObjectiveId != GetGeneratedExpeditionObjectiveId(Launch.MissionSpec)
        || !MatchesCheckpointObjective(Launch.MissionSpec, Checkpoint)
        || Record->Destination != Checkpoint.DestinationMap || !IsValid(Launch.AssemblyCatalog)
        || Record->Catalog != FSoftObjectPath(Launch.AssemblyCatalog) || !MatchesCanonicalEntry(*Record) || !HasRecordedLayoutSources(*Record))
    {
        OutReason = TEXT("The ready assembly record does not match the checkpoint run, destination or admitted sources.");
        return false;
    }

    const auto& Layout = Record->Layout;
    auto& Route = Checkpoint.Route;
    auto& Assembly = Route.Assembly;
    Assembly.Catalog = Record->Catalog;
    Assembly.CatalogRevision = Layout.CatalogRevision;
    Assembly.AlgorithmRevision = Layout.AlgorithmRevision;
    Assembly.bAuthoredFallback = Record->bAuthoredFallback;
    Assembly.FallbackReason = Record->FallbackReason;
    Assembly.Seed = Layout.Request.Seed;
    Assembly.ShapeId = Layout.ShapeId;
    Assembly.GridStepCm = Layout.GridStepCm;
    Assembly.RequestedPathLength = Record->RequestedPathLength;
    Assembly.PathLength = Layout.PathLength;
    Assembly.SecondBranchRoomCount = Layout.SecondBranchRoomCount;
    Assembly.bPocketRequested = Layout.bPocketRequested;
    Assembly.bHasPocket = Layout.bHasPocket;
    Assembly.EntryMarkerId = Record->EntryMarkerId;
    Assembly.EntryConnectionId = Record->EntryConnectionId;
    Assembly.EntryOpening = Record->EntryOpening;
    Assembly.WallCaps = Layout.WallCaps;
    Assembly.UnlockIds = Layout.Request.Eligibility.UnlockIds;
    Assembly.KnownThreatIds = Layout.Request.Eligibility.KnownThreatIds;
    const auto& Budget = Layout.Request.Budget;
    Assembly.Profile = Budget.Profile;
    Assembly.HeroLevel = Budget.Progress.HeroLevel;
    Assembly.UnlockedWeaponCount = Budget.Progress.UnlockedWeaponCount;
    Assembly.RescuedHeroineCount = Budget.Progress.RescuedHeroineCount;
    Assembly.WeaponRankSum = Budget.Progress.WeaponRankSum;
    Assembly.SupportRankSum = Budget.Progress.SupportRankSum;
    Assembly.PassiveRankSum = Budget.Progress.PassiveRankSum;
    Assembly.MissionMultiplier = Budget.MissionMultiplier;
    Assembly.ProgressFraction = Budget.ProgressFraction;
    Assembly.DifficultyBudget = Budget.DifficultyBudget;
    Assembly.NormalizedDifficulty = Budget.NormalizedDifficulty;
    Assembly.BasePathLength = Budget.BasePathLength;

    const auto PreviousRooms = MoveTemp(Route.Rooms);
    Route.Rooms.Reset(Layout.Rooms.Num());
    for (const auto& Room : Layout.Rooms)
    {
        const auto* Previous = PreviousRooms.FindByPredicate([&Room](const auto& Row) { return Row.RoomId == Room.SlotId; });
        auto& Row = Route.Rooms.AddDefaulted_GetRef();
        Row.RoomId = Room.SlotId;
        Row.bVisited = Previous && Previous->bVisited;
        Row.bEntryCheckpointHandled = Previous && Previous->bEntryCheckpointHandled;
        Row.bEntryCheckpointSuppressed = Previous && Previous->bEntryCheckpointSuppressed;
        Row.TemplateId = Room.TemplateId;
        Row.VariantId = Room.VariantId;
        Row.RoleId = Room.RoleId;
        Row.ObjectiveId = Room.ObjectiveId;
        Row.GridCenter = Room.GridCenter;
        Row.YawQuarterTurns = Room.YawQuarterTurns;
        Row.bRiskBranch = Room.bRiskBranch;
        Row.ActiveOpeningIds = Room.ActiveOpeningIds;
        Row.WaveProfile = Room.WaveProfile;
        Row.ActiveRescueWaveProfile = Room.ActiveRescueWaveProfile;
        const auto& Wave = Room.WaveSettings;
        Row.WaveSettings.TargetCount = Wave.TargetCount;
        Row.WaveSettings.RefillThreshold = Wave.RefillThreshold;
        Row.WaveSettings.IntervalSeconds = Wave.IntervalSeconds;
        Row.WaveSettings.MaximumGroupSize = Wave.MaximumGroupSize;
        Row.WaveSettings.ContentTier = Wave.ContentTier;
        Row.WaveSettings.EnemyHealthScale = Wave.EnemyHealthScale;
        Row.WaveSettings.EnemyDamageScale = Wave.EnemyDamageScale;
        Row.WaveSettings.ClosedGateApproaches = Room.ClosedGateApproaches;
    }

    const auto PreviousConnections = MoveTemp(Route.Connections);
    Route.Connections.Reset(Layout.Connections.Num());
    for (const auto& Link : Layout.Connections)
    {
        const auto* Previous = PreviousConnections.FindByPredicate([&Link](const auto& Row) { return Row.ConnectionId == Link.ConnectionId; });
        auto& Row = Route.Connections.AddDefaulted_GetRef();
        Row.ConnectionId = Link.ConnectionId;
        Row.First = Link.First;
        Row.Second = Link.Second;
        Row.InsertKind = Link.InsertKind;
        Row.GatePurpose = Link.GatePurpose;
        Row.bGateOpen = Previous && Previous->bGateOpen;
    }

    Route.Sources.Reset(Record->Sources.Num());
    for (const auto& Source : Record->Sources)
    {
        auto& Row = Route.Sources.AddDefaulted_GetRef();
        Row.RoomId = Source.RoomId;
        Row.Kind = Source.Kind;
        Row.SourceId = Source.SourceId;
    }
    if (!Layout.Puzzle.IsSet())
    {
        Route.Puzzle = {};
        return true;
    }

    const auto& Puzzle = Layout.Puzzle.GetValue();
    auto& Row = Route.Puzzle;
    if (Row.PuzzleId != Puzzle.PuzzleId)
    {
        Row = {};
    }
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
    const bool bGathering = Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::ResourceGathering;
    const bool bWeaponSearch = Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::WeaponSearch;
    using ERunType = EGirlSaviorExpeditionResultRunType;
    const auto ExpectedRunType = bWeaponSearch ? ERunType::Weapon
        : bGathering ? ERunType::ResourceGathering : ERunType::HeroineRescue;
    if (!Checkpoint.RunId.IsValid() || Checkpoint.RunId != Launch.RunId || Checkpoint.MissionId != Launch.MissionId
        || Checkpoint.RunType != ExpectedRunType || Launch.MissionSpec.MissionId != Launch.MissionId
        || !MatchesCheckpointObjective(Launch.MissionSpec, Checkpoint))
    {
        return Reject(TEXT("The checkpoint does not match the trusted run and objective."));
    }
    if (bWeaponSearch && (Launch.bReplayForResources || Checkpoint.Launch.RewardWeaponId != Launch.MissionSpec.RewardWeaponId))
    {
        return Reject(TEXT("The saved weapon reward does not match the card."));
    }
    auto Record = ReadCheckpointLayout(Checkpoint, GetGeneratedExpeditionObjectiveId(Launch.MissionSpec));
    if (!IsSupportedGeneratedCatalogPath(Launch.MissionSpec, Record.Catalog))
    {
        return Reject(TEXT("The assembly catalog is not registered for this mission."));
    }
    auto* Catalog = Cast<UGirlSaviorExpeditionAssemblyCatalog>(Record.Catalog.TryLoad());
    const bool bHasFallbackReason = !Record.FallbackReason.TrimStartAndEnd().IsEmpty();
    if (!Catalog || Record.Destination.IsNull() || !MatchesGeneratedCatalog(*Catalog, Launch.MissionSpec)
        || ((bGathering || bWeaponSearch) && Record.bAuthoredFallback)
        || (bWeaponSearch && !Catalog->GetAssemblyMetadataErrors().IsEmpty())
        || Record.Layout.Request.ObjectiveId != Catalog->ObjectiveId
        || Record.Layout.CatalogRevision != Catalog->Revision || !MatchesRecordedBudget(*Catalog, Record.Layout.Request)
        || Record.bAuthoredFallback != bHasFallbackReason
        || !MatchesRecordedPathChoice(*Catalog, Record) || !MatchesCanonicalEntry(Record) || !HasRecordedLayoutSources(Record))
    {
        return Reject(TEXT("The saved catalog revision, launch budget, path, entry or source bindings are incompatible."));
    }

    FGirlSaviorExpeditionLaunch Candidate = Launch;
    Candidate.AssemblyDependencies.Reset();
    Candidate.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::None;
    if (Record.bAuthoredFallback)
    {
        FString Reason;
        FGirlSaviorExpeditionLayoutRecord Actual;
        if (!TryReadRecordedAuthoredFallback(*Catalog, Record, Actual, Candidate, Reason)
            || !MatchesAuthoredFallback(Actual, Record))
        {
            return Reject(Reason.IsEmpty() ? TEXT("The saved authored fallback differs from its current layout or sources.") : Reason);
        }
        if (Record.Layout.Puzzle.IsSet())
        {
            Candidate.MissionSpec.FixedPuzzleAwards = Record.Layout.Puzzle->Awards;
        }
    }
    else
    {
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        if (Record.Destination != Catalog->DestinationMap.ToSoftObjectPath()
            || !TryPrepareRecordedGeneratedSpec(*Catalog, Record.Layout, Candidate, Diagnostics))
        {
            return Reject(Diagnostics.Reason.IsEmpty() ? TEXT("The recorded generated layout or its assets are incompatible.")
                : Diagnostics.Reason);
        }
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
}

bool TryRecordFixedPuzzleWitness(const UGirlSaviorExpeditionDefinition& Definition, const FGirlSaviorExpeditionLaunchBudget& Budget,
    FGirlSaviorExpeditionLaunch& Launch, FText& OutError)
{
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    auto* Catalog = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr, PuzzleCatalogPath);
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
    Record->Catalog = FSoftObjectPath(Catalog);
    Record->FallbackReason = FixedWitnessReason;
    FGirlSaviorExpeditionAssemblyRequest Request;
    Request.MissionId = Launch.MissionId;
    Request.ObjectiveId = Launch.MissionSpec.RescuedHeroineId;
    Request.Budget = Budget;
    FString Reason;
    if (!Variant || !ReadVerifiedAuthoredFallback(*Catalog, Launch.MissionSpec, Request, *Record, Reason, &Definition, Variant)
        || !PreparePuzzleSpec(Record->Layout, Launch, false))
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
        if (!Row || Row->RoleId != ExpectedRole)
        {
            return false;
        }
        Sources.Add({ Row->SlotId, Kind, Point->SourceId.IsNone() ? Row->SlotId : Point->SourceId });
        return true;
    };
    if (!AddPoint(Route.EarlyExtraction, EKind::EarlyExtraction, TEXT("EarlyExit"), TEXT("EarlyExit"))
        || !AddPoint(Route.FinalExtraction, EKind::FinalExtraction, TEXT("FinalExit"), TEXT("FinalExit"))
        || (bWeaponSearch && !AddPoint(Route.WeaponPickup, EKind::WeaponPickup, TEXT("WeaponPickup"), TEXT("WeaponFind")))
        || (bWeaponSearch && Route.Campfire && !AddPoint(Route.Campfire, EKind::Campfire, TEXT("Campfire"), TEXT("EarlyExit")))
        || (!bGathering && !bWeaponSearch && (!AddPoint(Route.RescuePortal, EKind::RescuePortal, TEXT("RescuePortal"), TEXT("RescueArena"))
            || !AddPoint(Route.Campfire, EKind::Campfire, TEXT("Campfire"), TEXT("EarlyExit")))))
    {
        OutReason = TEXT("The expedition interaction points no longer match their recorded room roles.");
        return false;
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
    if (Record.Layout.Puzzle.IsSet())
    {
        const auto& Puzzle = Record.Layout.Puzzle.GetValue();
        const bool bBlocking = Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Blocking;
        const auto* Gate = Route.FixedPuzzle.Get();
        const auto* Side = Route.FixedSidePuzzle.Get();
        if ((bBlocking && (!Gate || Side || Gate->PuzzleId != Puzzle.PuzzleId || Gate->RoomId != Puzzle.RoomId
                || Gate->GateConnectionId != Puzzle.GateConnectionId || FSoftObjectPath(Gate->Definition) != Puzzle.Definition))
            || (!bBlocking && (!Side || Gate || Side->PuzzleId != Puzzle.PuzzleId || Side->RoomId != Puzzle.RoomId)))
        {
            OutReason = TEXT("The bound puzzle actor differs from its admitted room, type or definition.");
            return false;
        }
        const auto* Cache = bBlocking ? Gate->RewardCache.Get() : Side->RewardCache.Get();
        const AGirlSaviorExpeditionInteractionPoint* Actions[] = {
            bBlocking ? static_cast<const AGirlSaviorExpeditionInteractionPoint*>(Gate->RequestPoint.Get()) : Side->ShowPoint.Get(),
            bBlocking ? static_cast<const AGirlSaviorExpeditionInteractionPoint*>(Gate->VasePoint.Get()) : Side->HintPoint.Get()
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

static bool TryPrepareGeneratedExpeditionLaunch(UGirlSaviorExpeditionAssemblyCatalog* Catalog,
    const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed, FGirlSaviorExpeditionLaunch& Launch, FText& OutError
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    , FGuid ReplayRunId = {}, EGirlSaviorGeneratedLaunchFault Fault = EGirlSaviorGeneratedLaunchFault::None,
    bool bUsePuzzleCatalog = false, bool bRaisePuzzleBudget = false
#endif
)
{
    if (!Catalog || Launch.bReplayForResources || Launch.MissionSpec.MissionId != Launch.MissionId
        || !MatchesGeneratedCatalog(*Catalog, Launch.MissionSpec))
    {
        OutError = LOCTEXT("CatalogUnavailable", "Подбор комнат этой вылазки недоступен.");
        return false;
    }
    auto Record = MakeShared<FGirlSaviorExpeditionLayoutRecord>();
    Record->RunId = Launch.RunId;
    Record->Catalog = FSoftObjectPath(Catalog);
    Record->Destination = Catalog->DestinationMap.ToSoftObjectPath();
    const auto* GateFallbackVariant = Catalog->Variants.FindByPredicate([Catalog](const auto& Variant)
    {
        return Variant.VariantId == Catalog->BlockingPuzzleFallbackVariantId
            && Variant.PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Blocking;
    });

    FGirlSaviorExpeditionAssemblyRequest Request;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (!ReplayRunId.IsValid())
#endif
    {
        FGirlSaviorExpeditionProgressInputs Progress;
        if (!GirlSavior::ExpeditionSelection::TryCaptureExpeditionProgress(
            VerifiedCampaignState, Launch.PermanentBuild.ExperienceRules, Progress))
        {
            OutError = LOCTEXT("CatalogUnavailable", "Подбор комнат этой вылазки недоступен.");
            return false;
        }
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
        if (bRaisePuzzleBudget)
        {
            Progress.HeroLevel = FMath::Max(Progress.HeroLevel, 7);
        }
#endif
        Request.MissionId = Launch.MissionId;
        Request.ObjectiveId = Catalog->ObjectiveId;
        Request.Seed = Seed;
        FString TypeReason;
        if (Launch.TypeSnapshot.IsSet() && !ValidateExpeditionTypeForAssembly(Launch.TypeSnapshot, *Catalog, TypeReason))
        {
            UE_LOG(LogGirlSaviorGeneratedExpedition, Warning, TEXT("Type profile rejected mission=%s profile=%s revision=%d: %s"),
                *Launch.MissionId.ToString(), *Launch.TypeSnapshot.ProfileId.ToString(), Launch.TypeSnapshot.Revision, *TypeReason);
            if (Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering
                && Launch.TypeSnapshot.IsValid() && Launch.TypeSnapshot.Tuning.Type == Catalog->Profile)
            {
                return TryUseGatheringFallback(*Catalog, Launch, Seed, 0, TypeReason,
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
                    Fault != EGirlSaviorGeneratedLaunchFault::RejectPreflight
                        && Fault != EGirlSaviorGeneratedLaunchFault::ImpossibleGeometryWithoutFallback,
#else
                    true,
#endif
                    OutError);
            }
            if (Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch
                && Launch.TypeSnapshot.IsValid() && Launch.TypeSnapshot.Tuning.Type == Catalog->Profile)
            {
                return TryUseWeaponFallback(*Catalog, Launch, Seed, TypeReason,
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
                    Fault != EGirlSaviorGeneratedLaunchFault::RejectPreflight
                        && Fault != EGirlSaviorGeneratedLaunchFault::ImpossibleGeometryWithoutFallback,
#else
                    true,
#endif
                    OutError);
            }
            OutError = LOCTEXT("AssemblyTypeMismatch", "Профиль типа не подходит для каталога сборки вылазки.");
            return false;
        }
        Request.Budget = Launch.TypeSnapshot.IsSet()
            ? GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Launch.TypeSnapshot, Progress)
            : GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Catalog->Profile, Progress);
        Request.Eligibility.UnlockIds.Append(VerifiedCampaignState.UnlockedWeaponIds);
        Record->RequestedPathLength = ResolveRequestedExpeditionPathLength(*Catalog, Request);
    }
    auto* PlanningCatalog = Catalog;
    bool bRejectPreflight = false;
    bool bForceFallback = false;
    bool bRemoveFallback = false;
    FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    bRejectPreflight = Fault == EGirlSaviorGeneratedLaunchFault::RejectPreflight;
    bForceFallback = Fault == EGirlSaviorGeneratedLaunchFault::UseFallback;
    bRemoveFallback = Fault == EGirlSaviorGeneratedLaunchFault::ImpossibleGeometryWithoutFallback;
    const bool bImpossibleFixture = Fault == EGirlSaviorGeneratedLaunchFault::ImpossibleGeometry || bRemoveFallback;
    if (bImpossibleFixture || Fault == EGirlSaviorGeneratedLaunchFault::MissingShellPackage)
    {
        // Change only a transient candidate. The fallback and its saved world retain their original identities.
        PlanningCatalog = DuplicateObject(Catalog, GetTransientPackage(),
            MakeUniqueObjectName(GetTransientPackage(), Catalog->GetClass(), TEXT("GeneratedExpeditionFaultCatalog")));
        if (bImpossibleFixture)
        {
            for (auto& Shape : PlanningCatalog->Shapes)
            {
                const FName Start = Shape.PrimaryPath.IsEmpty() ? NAME_None : Shape.PrimaryPath[0];
                for (auto& Slot : Shape.Slots)
                {
                    if (Slot.SlotId == Start)
                    {
                        Slot.GridCenter.X -= 2;
                    }
                }
            }
        }
        else
        {
            PlanningCatalog->DestinationMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(
                TEXT("/Game/Maps/TestMaps/GirlSavior14DMissingPackage.GirlSavior14DMissingPackage")));
        }
    }
    if (ReplayRunId.IsValid())
    {
        FString Json;
        FString Reason;
        FGirlSaviorExpeditionLayoutRecord Replay;
        bool bCanReplay = FFileHelper::LoadFileToString(Json, *GetDevelopmentLayoutRecordPath(ReplayRunId))
            && TryDeserializeLayoutRecord(Json, Replay, Reason) && Replay.RunId == ReplayRunId && Replay.Catalog == Record->Catalog
            && (!bUsePuzzleCatalog || Replay.SchemaVersion >= 2) && Replay.Layout.CatalogRevision == Catalog->Revision
            && MatchesRecordedBudget(*Catalog, Replay.Layout.Request) && MatchesRecordedPathChoice(*Catalog, Replay)
            && (Replay.FallbackReason == FixedWitnessReason
                || Replay.RequestedPathLength == ResolveRequestedExpeditionPathLength(*Catalog, Replay.Layout.Request));
        if (bCanReplay && Replay.bAuthoredFallback)
        {
            FGirlSaviorExpeditionLayoutRecord Actual;
            FString ExpectedJson;
            FString ActualJson;
            bCanReplay = TryReadRecordedAuthoredFallback(*Catalog, Replay, Actual, Launch, Reason)
                && TrySerializeLayoutRecord(Actual, ActualJson, Reason) && TrySerializeLayoutRecord(Replay, ExpectedJson, Reason)
                && ActualJson == ExpectedJson;
        }
        else if (bCanReplay)
        {
            bCanReplay = Replay.Destination == Record->Destination && MatchesCanonicalEntry(Replay)
                && TryPrepareRecordedGeneratedSpec(*Catalog, Replay.Layout, Launch, Diagnostics);
        }
        if (!bCanReplay)
        {
            UE_LOG(LogGirlSaviorGeneratedExpedition, Warning, TEXT("Generated replay rejected %s: %s %s"),
                *ReplayRunId.ToString(), *Reason, *Diagnostics.Reason);
            OutError = LOCTEXT("ReplayUnavailable", "Записанный маршрут вылазки недоступен или несовместим.");
            return false;
        }
        Replay.RunId = Launch.RunId;
        Launch.TypeSnapshot = Replay.Layout.Request.Budget.TypeSnapshot;
        *Record = MoveTemp(Replay);
    }
    else
#endif
    {
        const auto CatalogErrors = PlanningCatalog->GetAssemblyValidationErrors();
        if (!bRejectPreflight && CatalogErrors.IsEmpty()
            && TryBuildExpeditionLayout(Request, *PlanningCatalog, Record->Layout, Diagnostics) && !bForceFallback
            && ReadEntry(Record->Layout, *Record) && PreparePuzzleSpec(Record->Layout, Launch, false)
            && PrepareGeneratedSpec(*Catalog, Record->Layout, Launch))
        {
            Record->RequestedPathLength = Diagnostics.RequestedPathLength;
        }
        else
        {
            Launch.AssemblyDependencies.Reset();
            if (Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering)
            {
                const FString GenerationError = !Diagnostics.Reason.IsEmpty() ? Diagnostics.Reason
                    : CatalogErrors.IsEmpty() ? TEXT("Generated placement or required assets unavailable.")
                    : FString::Join(CatalogErrors, TEXT(" "));
                return TryUseGatheringFallback(*Catalog, Launch, Seed, Diagnostics.Attempts, GenerationError,
                    !bRejectPreflight && !bRemoveFallback, OutError);
            }
            if (Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch)
            {
                const FString GenerationError = !Diagnostics.Reason.IsEmpty() ? Diagnostics.Reason
                    : CatalogErrors.IsEmpty() ? TEXT("Generated placement or required assets unavailable.")
                    : FString::Join(CatalogErrors, TEXT(" "));
                return TryUseWeaponFallback(*Catalog, Launch, Seed, GenerationError, !bRejectPreflight && !bRemoveFallback, OutError);
            }
            Launch.MissionSpec.FixedPuzzleId = NAME_None;
            Launch.MissionSpec.FixedPuzzleAwards.Reset();
            Launch.MissionSpec.FixedPlatesDefinition = nullptr;
            Launch.MissionSpec.DestinationMap = Launch.ExpeditionMap;
            Record->FallbackReason = bForceFallback ? TEXT("Development fixture requested authored fallback.") : Diagnostics.Reason;
            if (Record->FallbackReason.IsEmpty())
            {
                Record->FallbackReason = CatalogErrors.IsEmpty() ? TEXT("Generated placement or required assets unavailable.")
                    : FString::Join(CatalogErrors, TEXT(" "));
            }
            const auto* FallbackCatalog = Catalog;
            if (bRemoveFallback)
            {
                PlanningCatalog->FallbackDefinition.Reset();
                FallbackCatalog = PlanningCatalog;
            }
            const bool bRequiresGate = RequiresGateForLength(*Catalog, Record->RequestedPathLength);
            const auto* RequiredWitness = bRequiresGate && !bRemoveFallback
                ? Catalog->BlockingPuzzleFallbackDefinition.LoadSynchronous() : nullptr;
            FString Reason;
            if (bRejectPreflight
                || (bRequiresGate && (!RequiredWitness || !GateFallbackVariant))
                || !ReadVerifiedAuthoredFallback(*FallbackCatalog, Launch.MissionSpec, Request, *Record, Reason,
                    RequiredWitness, bRequiresGate ? GateFallbackVariant : nullptr)
                || !PreparePuzzleSpec(Record->Layout, Launch, false))
            {
                UE_LOG(LogGirlSaviorGeneratedExpedition, Warning, TEXT("Preflight rejected mission=%s seed=%d shape=%s slot=%s attempts=%d reason=%s fallback=%s"),
                    *Launch.MissionId.ToString(), Seed, *Diagnostics.ShapeId.ToString(), *Diagnostics.SlotId.ToString(), Diagnostics.Attempts,
                    *Record->FallbackReason, *Reason);
                OutError = LOCTEXT("AssemblyUnavailable", "Не удалось собрать маршрут вылазки. Попробуйте ещё раз со Стола.");
                return false;
            }
            if (RequiredWitness)
            {
                Launch.MissionSpec.Rooms = RequiredWitness->Rooms;
                Launch.MissionSpec.DestinationMap = Launch.ExpeditionMap = RequiredWitness->DestinationMap;
            }
        }
    }
    Launch.AssemblyCatalog = Catalog;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (Fault == EGirlSaviorGeneratedLaunchFault::FailReadiness)
    {
        Launch.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::Fail;
    }
    else if (Fault == EGirlSaviorGeneratedLaunchFault::TimeoutReadiness)
    {
        Launch.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::RemainPending;
    }
    else if (Fault == EGirlSaviorGeneratedLaunchFault::MissingGateRegistration)
    {
        Launch.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::RemoveGeneratedGate;
    }
#endif
    Launch.AssemblyRecord = MoveTemp(Record);
    UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
        TEXT("Assembly prepared run=%s seed=%d length=%d rooms=%d fallback=%d catalog=%s reason=%s"),
        *Launch.RunId.ToString(), Launch.AssemblyRecord->Layout.Request.Seed, Launch.AssemblyRecord->Layout.PathLength,
        Launch.AssemblyRecord->Layout.Rooms.Num(), Launch.AssemblyRecord->bAuthoredFallback,
        *Launch.AssemblyRecord->Catalog.ToString(), *Launch.AssemblyRecord->FallbackReason);
    return true;
}

bool TryPrepareGeneratedExpeditionLaunch(const TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog>& Catalog,
    const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed, FGirlSaviorExpeditionLaunch& Launch, FText& OutError)
{
    if (!IsSupportedGeneratedCatalogPath(Launch.MissionSpec, Catalog.ToSoftObjectPath()))
    {
        OutError = LOCTEXT("CatalogNotRegistered", "Карта вылазки не поддерживает выбранный каталог комнат.");
        return false;
    }
    return TryPrepareGeneratedExpeditionLaunch(Catalog.LoadSynchronous(), VerifiedCampaignState, Seed, Launch, OutError);
}

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
bool TryPrepareGeneratedExpeditionLaunch(const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed,
    FGuid ReplayRunId, EGirlSaviorGeneratedLaunchFault Fault, FGirlSaviorExpeditionLaunch& Launch, FText& OutError,
    bool bUsePuzzleCatalog, bool bRaisePuzzleBudget)
{
    return TryPrepareGeneratedExpeditionLaunch(
        LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr, bUsePuzzleCatalog ? PuzzleCatalogPath : CatalogPath),
        VerifiedCampaignState, Seed, Launch, OutError, ReplayRunId, Fault, bUsePuzzleCatalog, bRaisePuzzleBudget);
}
#endif
}

#undef LOCTEXT_NAMESPACE
