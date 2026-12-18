#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchAssembly.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeCatalog.h"
#include "Progression/GirlSaviorRescueObjectiveReceipt.h"
#include "Misc/PackageName.h"
#include "Support/GirlSaviorSupportValidation.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"

#if WITH_EDITOR
#include "Characters/GirlSaviorCharacter.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Engine/Level.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionDefinition"

using GirlSavior::SupportValidation::Fail;

namespace
{
bool ValidateFixedRescueRoomRules(TConstArrayView<FGirlSaviorExpeditionRoomStep> Rooms, FText& OutError)
{
    using ERoomRule = EGirlSaviorExpeditionRoomRule;
    TSet<FName> RoomIds;
    int32 RescueRooms = 0;
    int32 FinalRooms = 0;
    for (const FGirlSaviorExpeditionRoomStep& Room : Rooms)
    {
        if (Room.RoomId.IsNone() || RoomIds.Contains(Room.RoomId)
            || (Room.Rule != ERoomRule::PassThrough && Room.Rule != ERoomRule::EvacuateHeroine
                && Room.Rule != ERoomRule::RewardRoom))
        {
            OutError = FText::Format(LOCTEXT("InvalidFixedRescueRoom", "Invalid ID or fixed rescue rule for room {0}."),
                FText::FromName(Room.RoomId));
            return false;
        }
        RoomIds.Add(Room.RoomId);
        RescueRooms += Room.Rule == ERoomRule::EvacuateHeroine;
        FinalRooms += Room.Rule == ERoomRule::RewardRoom;
    }
    if (RescueRooms != 1 || FinalRooms != 1)
    {
        OutError = LOCTEXT("FixedRescueRoomRules", "A fixed rescue requires exactly one evacuation room and one final room.");
        return false;
    }
    return true;
}

bool ValidateFixedResourceGatheringRoomRules(TConstArrayView<FGirlSaviorExpeditionRoomStep> Rooms, FText& OutError)
{
    using ERoomRule = EGirlSaviorExpeditionRoomRule;
    TSet<FName> RoomIds;
    int32 RewardRooms = 0;
    for (const FGirlSaviorExpeditionRoomStep& Room : Rooms)
    {
        if (!GirlSavior::ExpeditionUpgrades::IsStableUpgradeId(Room.RoomId) || RoomIds.Contains(Room.RoomId)
            || (Room.Rule != ERoomRule::PassThrough && Room.Rule != ERoomRule::RewardRoom))
        {
            OutError = FText::Format(LOCTEXT("InvalidGatheringRoom", "Invalid ID or resource gathering rule for room {0}."),
                FText::FromName(Room.RoomId));
            return false;
        }
        RoomIds.Add(Room.RoomId);
        RewardRooms += Room.Rule == ERoomRule::RewardRoom;
    }
    if (RewardRooms != 1)
    {
        OutError = LOCTEXT("GatheringRewardRoom", "Resource gathering requires exactly one reward room.");
        return false;
    }
    return true;
}
}

bool GirlSavior::ExpeditionValidation::ValidateRoomRules(EGirlSaviorExpeditionMode Mode,
    EGirlSaviorExpeditionRouteTopology Topology, TConstArrayView<FGirlSaviorExpeditionRoomStep> Rooms, FText& OutError)
{
    if (Mode == EGirlSaviorExpeditionMode::ResourceGathering)
    {
        if (Topology != EGirlSaviorExpeditionRouteTopology::FixedTwoBranchResourceGathering)
        {
            OutError = LOCTEXT("GatheringTopology", "Resource gathering requires a fixed two-branch route.");
            return false;
        }
        return ValidateFixedResourceGatheringRoomRules(Rooms, OutError);
    }
    if (Topology != EGirlSaviorExpeditionRouteTopology::Linear)
    {
        if (Topology != EGirlSaviorExpeditionRouteTopology::FixedTwoBranchRescue
            || Mode != EGirlSaviorExpeditionMode::HeroineRescue)
        {
            OutError = LOCTEXT("UnsupportedRouteTopology", "The route topology is not supported by this expedition mode.");
            return false;
        }
        return ValidateFixedRescueRoomRules(Rooms, OutError);
    }

    const auto FinalRule = Mode == EGirlSaviorExpeditionMode::WeaponSearch ? EGirlSaviorExpeditionRoomRule::RewardRoom
        : EGirlSaviorExpeditionRoomRule::PassThrough;
    if (Rooms.Num() < 2 || Rooms.Last().Rule != FinalRule)
    {
        OutError = LOCTEXT("MissingFinalRoom", "End with the room rule required by the mission mode.");
        return false;
    }
    if (Mode == EGirlSaviorExpeditionMode::Reconnaissance)
    {
        for (const FGirlSaviorExpeditionRoomStep& Room : Rooms)
        {
            if (Room.Rule != EGirlSaviorExpeditionRoomRule::PassThrough)
            {
                OutError = LOCTEXT("ReconnaissanceRoomRule", "Use pass-through rooms for Reconnaissance. The landmarks control the final gate.");
                return false;
            }
        }
        return true;
    }

    int32 EvacuationSteps = 0;
    int32 MarkedEliteSteps = 0;
    bool bHasMandatoryCombat = false;
    for (int32 Index = 0; Index < Rooms.Num(); ++Index)
    {
        const auto Rule = Rooms[Index].Rule;
        if (Rule > EGirlSaviorExpeditionRoomRule::DefeatMarkedElite
            || (Rule == EGirlSaviorExpeditionRoomRule::RewardRoom && Index != Rooms.Num() - 1)
            || (Rule == EGirlSaviorExpeditionRoomRule::EvacuateHeroine && Index == 0)
            || (Rule == EGirlSaviorExpeditionRoomRule::DefeatMarkedElite
                && (Mode != EGirlSaviorExpeditionMode::Hunt || Index == 0)))
        {
            OutError = FText::Format(LOCTEXT("InvalidRoomRule", "Invalid room rule for {0}."),
                FText::FromName(Rooms[Index].RoomId));
            return false;
        }
        EvacuationSteps += Rule == EGirlSaviorExpeditionRoomRule::EvacuateHeroine;
        MarkedEliteSteps += Rule == EGirlSaviorExpeditionRoomRule::DefeatMarkedElite;
        bHasMandatoryCombat |= Rule == EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies;
    }
    if (Mode == EGirlSaviorExpeditionMode::Hunt)
    {
        if (EvacuationSteps == 0 && MarkedEliteSteps == 1)
        {
            return true;
        }
        OutError = LOCTEXT("MissingHuntGateRule", "A Hunt requires one marked elite gate between entry and exit.");
        return false;
    }
    if (Mode == EGirlSaviorExpeditionMode::HeroineRescue ? EvacuationSteps != 1 : EvacuationSteps != 0 || !bHasMandatoryCombat)
    {
        OutError = LOCTEXT("MissingGateRule", "A rescue requires one evacuation gate. Other expedition modes require a combat gate.");
        return false;
    }
    return true;
}

FSoftObjectPath FGirlSaviorExpeditionLaunchPolicySpec::GetCatalogSaveKey() const
{
    return GirlSavior::ExpeditionAssembly::GetCatalogSaveKey(Generation.Get());
}

bool GirlSavior::ExpeditionValidation::ValidateSavedWorldReference(const UObject& Owner, const FString& Field,
    const TSoftObjectPtr<UWorld>& Map, FText& OutError)
{
    const FSoftObjectPath& Path = Map.ToSoftObjectPath();
    const FString PackageName = Path.GetLongPackageName();
    if (!Path.GetSubPathString().IsEmpty() || !FPackageName::IsValidLongPackageName(PackageName)
        || Path.GetAssetName() != FPackageName::GetShortName(PackageName))
    {
        return Fail(Owner, Field, LOCTEXT("RequiredMap", "Assign a top-level map asset."), OutError);
    }

    // The asset registry verifies the object type without loading a destination world in Camp.
    const IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
    const FAssetData MapAsset = AssetRegistry.GetAssetByObjectPath(Path, /*bIncludeOnlyOnDiskAssets=*/true);
    if (MapAsset.AssetClassPath != UWorld::StaticClass()->GetClassPathName() || !FPackageName::DoesPackageExist(PackageName))
    {
        return Fail(Owner, Field, LOCTEXT("MissingMap", "The reference must point to a saved world asset."), OutError);
    }
    return true;
}

bool UGirlSaviorExpeditionDefinition::ValidateDefinition(FText& OutError) const
{
    const auto Reject = [this, &OutError](const FString& Field, const FText& Reason)
    {
        return Fail(*this, Field, FText::Format(LOCTEXT("MissionReason", "[{0}] {1}"),
            FText::FromName(MissionId), Reason), OutError);
    };
    if (MissionId.IsNone())
    {
        return Reject(TEXT("MissionId"), LOCTEXT("MissingMissionId", "Assign a stable mission ID."));
    }
    if (DisplayName.IsEmptyOrWhitespace())
    {
        return Reject(TEXT("DisplayName"), LOCTEXT("MissingName", "Assign a title for the card."));
    }
    if (Description.IsEmptyOrWhitespace())
    {
        return Reject(TEXT("Description"), LOCTEXT("MissingDescription", "Assign a summary for the card."));
    }
    if (!IsValid(LocationIcon))
    {
        return Reject(TEXT("LocationIcon"), LOCTEXT("MissingIcon", "Assign a location icon."));
    }
    TSet<EGirlSaviorEnemyRole> ListedRoles;
    for (const EGirlSaviorEnemyRole Role : EnemyRoles)
    {
        if (Role > EGirlSaviorEnemyRole::Stonebreaker || ListedRoles.Contains(Role))
        {
            return Reject(TEXT("EnemyRoles"), LOCTEXT("InvalidRoles", "List each supported enemy role at most once."));
        }
        ListedRoles.Add(Role);
    }
    if (ListedRoles.IsEmpty())
    {
        return Reject(TEXT("EnemyRoles"), LOCTEXT("MissingRoles", "List the enemy roles found on the route."));
    }
    const FString DestinationField = FString::Printf(TEXT("DestinationMap [%s]"), *MissionId.ToString());
    if (!GirlSavior::ExpeditionValidation::ValidateSavedWorldReference(*this, DestinationField, DestinationMap, OutError))
    {
        return false;
    }
    const bool bWeaponSearch = Mode == EGirlSaviorExpeditionMode::WeaponSearch;
    if (!bWeaponSearch && Mode != EGirlSaviorExpeditionMode::CombatClear && Mode != EGirlSaviorExpeditionMode::HeroineRescue
        && Mode != EGirlSaviorExpeditionMode::Hunt && Mode != EGirlSaviorExpeditionMode::ResourceGathering
        && Mode != EGirlSaviorExpeditionMode::Reconnaissance)
    {
        return Reject(TEXT("Mode"), LOCTEXT("InvalidMode", "Choose a supported authored mission mode."));
    }
    if (bWeaponSearch ? (RewardWeaponId.IsNone() || RewardWeaponId == GirlSavior::Weapons::GetStarterWeaponId()) : !RewardWeaponId.IsNone())
    {
        return Reject(TEXT("RewardWeaponId"), LOCTEXT("InvalidReward", "Assign a weapon reward for a weapon search only."));
    }

    if ((Mode == EGirlSaviorExpeditionMode::HeroineRescue) != !RescuedHeroineId.IsNone())
    {
        return Reject(TEXT("RescuedHeroineId"), LOCTEXT("InvalidRescueHeroine", "Assign a heroine ID to a rescue mission only."));
    }

    if (Mode == EGirlSaviorExpeditionMode::HeroineRescue
        && (!FMath::IsFinite(RescueChargeDurationSeconds) || RescueChargeDurationSeconds <= 0.f))
    {
        return Reject(TEXT("RescueChargeDurationSeconds"), LOCTEXT("InvalidChargeDuration", "Use a finite positive charge duration."));
    }

    FText RoomRuleError;
    if (!GirlSavior::ExpeditionValidation::ValidateRoomRules(Mode, RouteTopology, Rooms, RoomRuleError))
    {
        return Reject(TEXT("Rooms"), RoomRuleError);
    }
    TSet<FName> RoomIds;
    for (int32 Index = 0; Index < Rooms.Num(); ++Index)
    {
        const FGirlSaviorExpeditionRoomStep& Room = Rooms[Index];
        if (Room.RoomId.IsNone() || RoomIds.Contains(Room.RoomId))
        {
            return Reject(FString::Printf(TEXT("Rooms[%d].RoomId"), Index),
                LOCTEXT("InvalidRoomId", "Assign a different room ID to each step."));
        }
        RoomIds.Add(Room.RoomId);
    }
    if (Mode != EGirlSaviorExpeditionMode::ResourceGathering && CombatLootProfile && !CombatLootProfile->ValidateProfile(OutError))
    {
        return false;
    }
    const FGirlSaviorExpeditionSpec Spec = MakeSpec();
    FText AwardsError;
    if (!Spec.ValidateRescueObjectiveAwards(AwardsError))
    {
        return Reject(TEXT("RescueObjectiveAwards"), AwardsError);
    }
    if (!Spec.ValidateHunt(AwardsError))
    {
        return Reject(TEXT("Hunt"), AwardsError);
    }
    if (!Spec.ValidateResourceGathering(AwardsError))
    {
        return Reject(TEXT("ResourceGathering"), AwardsError);
    }
    if (!Spec.ValidateReconnaissance(AwardsError))
    {
        return Reject(TEXT("Reconnaissance"), AwardsError);
    }
    OutError = FText::GetEmpty();
    return true;
}

FGirlSaviorExpeditionSpec UGirlSaviorExpeditionDefinition::MakeSpec() const
{
    FGirlSaviorExpeditionSpec Spec;
    Spec.Mode = Mode;
    Spec.RouteTopology = RouteTopology;
    Spec.MissionId = MissionId;
    Spec.RegionId = RegionId.IsNone() ? UGirlSaviorExpeditionCatalog::GetStartingRegionId() : RegionId;
    Spec.DisplayName = DisplayName;
    Spec.Description = Description;
    Spec.LocationIcon = LocationIcon;
    Spec.EnemyRoles = EnemyRoles;
    Spec.DestinationMap = DestinationMap;
    Spec.LaunchPolicy = LaunchPolicy;
    Spec.RewardWeaponId = RewardWeaponId;
    Spec.Rooms = Rooms;
    Spec.RescuedHeroineId = RescuedHeroineId;
    Spec.RescueChargeDurationSeconds = RescueChargeDurationSeconds;
    Spec.RescueObjectiveAwards = RescueObjectiveAwards;
    Spec.RescueObjectiveAwards.Sort([](const auto& A, const auto& B)
    {
        return A.MaterialId.LexicalLess(B.MaterialId);
    });
    Spec.CombatLootProfile = CombatLootProfile;
    Spec.Hunt = Hunt;
    Spec.ResourceGathering = ResourceGathering;
    Spec.Reconnaissance = Reconnaissance;
    const auto SortByMaterialId = [](const FGirlSaviorMaterialAward& A, const FGirlSaviorMaterialAward& B)
    {
        return A.MaterialId.LexicalLess(B.MaterialId);
    };
    Spec.Hunt.EliteKillAwards.Sort(SortByMaterialId);
    Spec.Hunt.ObjectiveAwards.Sort(SortByMaterialId);
    Spec.ResourceGathering.ObjectiveAwards.Sort(SortByMaterialId);
    return Spec;
}

bool FGirlSaviorExpeditionSpec::ValidateLaunchPolicy(FText& OutError) const
{
    using EPolicy = EGirlSaviorExpeditionLaunchPolicy;
    if (LaunchPolicy.Policy == EPolicy::Authored)
    {
        return true;
    }
    if ((LaunchPolicy.Policy != EPolicy::Generated && LaunchPolicy.Policy != EPolicy::AuthoredTeachingThenGenerated)
        || (LaunchPolicy.Policy == EPolicy::AuthoredTeachingThenGenerated && Mode != EGirlSaviorExpeditionMode::HeroineRescue)
        || !GirlSavior::ExpeditionAssembly::IsSupportedGeneratedCatalogPath(*this, LaunchPolicy.GetCatalogSaveKey()))
    {
        OutError = LOCTEXT("InvalidLaunchPolicy", "Для этой вылазки не настроен подбор маршрута.");
        return false;
    }
    if (LaunchPolicy.Policy == EPolicy::AuthoredTeachingThenGenerated)
    {
        TSet<FName> LessonRooms;
        for (const FName RoomId : LaunchPolicy.TeachingRoomIds)
        {
            if (RoomId.IsNone() || LessonRooms.Contains(RoomId)
                || !Rooms.ContainsByPredicate([RoomId](const auto& Room) { return Room.RoomId == RoomId; }))
            {
                OutError = LOCTEXT("InvalidTeachingRooms", "Проверьте список учебных комнат этой вылазки.");
                return false;
            }
            LessonRooms.Add(RoomId);
        }
        if (LessonRooms.IsEmpty())
        {
            OutError = LOCTEXT("MissingTeachingRooms", "Для этой вылазки не заданы учебные комнаты.");
            return false;
        }
    }
    return true;
}

FGirlSaviorRunFind FGirlSaviorReconnaissanceSpec::MakeRegionMapFind(FGuid RunId) const
{
    const FString FindPath = RunId.ToString(EGuidFormats::Digits) + TEXT("/") + MapFindInstanceId.ToString().ToLower();
    return {FGuid::NewDeterministicGuid(FindPath), EGirlSaviorRunFindKind::RegionMap, TargetRegionId, SecondLandmarkId};
}

bool FGirlSaviorExpeditionSpec::ValidateReconnaissance(FText& OutError) const
{
    if (Mode != EGirlSaviorExpeditionMode::Reconnaissance)
    {
        if (Reconnaissance == FGirlSaviorReconnaissanceSpec{})
        {
            return true;
        }
        OutError = LOCTEXT("UnexpectedReconnaissanceSpec", "Only Reconnaissance can define landmarks and a region map.");
        return false;
    }
    if (Reconnaissance.TargetRegionId.IsNone() != Reconnaissance.MapFindInstanceId.IsNone()
        || MissionId.IsNone() || RegionId.IsNone() || Reconnaissance.ObjectiveId.IsNone()
        || Reconnaissance.FirstLandmarkId.IsNone() || Reconnaissance.SecondLandmarkId.IsNone()
        || Reconnaissance.TargetRegionId == UGirlSaviorExpeditionCatalog::GetStartingRegionId()
        || !RewardWeaponId.IsNone() || !RescuedHeroineId.IsNone())
    {
        OutError = LOCTEXT("InvalidReconnaissanceReward", "Reconnaissance must target a new region and use its map as the objective find.");
        return false;
    }
    TSet<FName> SeenIds;
    for (const FName Id : {MissionId, RegionId, Reconnaissance.TargetRegionId, Reconnaissance.ObjectiveId,
        Reconnaissance.FirstLandmarkId, Reconnaissance.SecondLandmarkId, Reconnaissance.MapFindInstanceId})
    {
        if (Id.IsNone() && Reconnaissance.TargetRegionId.IsNone()) continue;
        if (!GirlSavior::ExpeditionUpgrades::IsStableUpgradeId(Id) || SeenIds.Contains(Id))
        {
            OutError = LOCTEXT("InvalidReconnaissanceIdentity", "Use distinct stable IDs for the mission, regions, objective, landmarks and map.");
            return false;
        }
        SeenIds.Add(Id);
    }
    return GirlSavior::ExpeditionValidation::ValidateRoomRules(Mode, RouteTopology, Rooms, OutError);
}

bool FGirlSaviorResourceGatheringSpec::IsEmpty() const
{
    return ObjectiveId.IsNone() && EarlyTargetCacheId.IsNone() && SharedTargetCacheId.IsNone() && ObjectiveAwards.IsEmpty();
}

bool FGirlSaviorResourceGatheringSpec::Validate(const UGirlSaviorCombatLootProfile* CombatLootProfile, FText& OutError) const
{
    using GirlSavior::ExpeditionUpgrades::IsStableUpgradeId;
    if (!IsStableUpgradeId(ObjectiveId) || !IsStableUpgradeId(EarlyTargetCacheId) || !IsStableUpgradeId(SharedTargetCacheId)
        || ObjectiveId == EarlyTargetCacheId || ObjectiveId == SharedTargetCacheId || EarlyTargetCacheId == SharedTargetCacheId)
    {
        OutError = LOCTEXT("InvalidGatheringTargetIds", "Assign distinct stable IDs to the gathering objective and its two marked caches.");
        return false;
    }
    if (!IsValid(CombatLootProfile) || !GirlSavior::Rescue::AreCanonicalAwards(ObjectiveAwards))
    {
        OutError = LOCTEXT("InvalidGatheringAwards", "Resource gathering needs a loot profile and distinct material awards with positive counts.");
        return false;
    }
    if (!CombatLootProfile->ValidateProfile(OutError))
    {
        return false;
    }
    const UDataTable& Materials = *CombatLootProfile->MaterialTable;
    const auto* OrdinaryMaterial = Materials.FindRow<FGirlSaviorMaterialRow>(
        CombatLootProfile->OrdinaryMaterialId, TEXT("Resource gathering profile"), false);
    if (!OrdinaryMaterial || (OrdinaryMaterial->Group != EGirlSaviorMaterialGroup::Weapon
        && OrdinaryMaterial->Group != EGirlSaviorMaterialGroup::Support))
    {
        OutError = LOCTEXT("InvalidGatheringProfileGroup", "Resource gathering needs a Weapon or Support material profile.");
        return false;
    }
    for (const FGirlSaviorMaterialAward& Award : ObjectiveAwards)
    {
        const auto* Material = Materials.FindRow<FGirlSaviorMaterialRow>(Award.MaterialId, TEXT("Resource gathering objective"), false);
        if (!Material || (Material->Group != OrdinaryMaterial->Group && Material->Group != EGirlSaviorMaterialGroup::Construction))
        {
            OutError = FText::Format(LOCTEXT("InvalidGatheringAwardGroup",
                "Material {0} must belong to the gathering profile's group or the Construction group."),
                FText::FromName(Award.MaterialId));
            return false;
        }
    }
    OutError = FText::GetEmpty();
    return true;
}

bool FGirlSaviorExpeditionSpec::ValidateResourceGathering(FText& OutError) const
{
    if (Mode != EGirlSaviorExpeditionMode::ResourceGathering)
    {
        if (ResourceGathering.IsEmpty())
        {
            return true;
        }
        OutError = LOCTEXT("UnexpectedGatheringObjective", "The marked cache objective is available only in Resource Gathering mode.");
        return false;
    }
    if (!GirlSavior::ExpeditionValidation::ValidateRoomRules(Mode, RouteTopology, Rooms, OutError)
        || !ResourceGathering.Validate(CombatLootProfile, OutError))
    {
        return false;
    }
    if (!GirlSavior::ExpeditionUpgrades::IsStableUpgradeId(MissionId) || !RewardWeaponId.IsNone() || !RescuedHeroineId.IsNone()
        || !RescueHeroineDisplayName.IsEmpty() || !RescueObjectiveAwards.IsEmpty()
        || ((FixedPlatesDefinition || bHasGeneratedPuzzleGate) ? FixedPuzzleId.IsNone() || FixedPuzzleAwards.IsEmpty()
            : !FixedPuzzleId.IsNone() || !FixedPuzzleAwards.IsEmpty()))
    {
        OutError = LOCTEXT("InvalidGatheringMission", "Resource gathering needs a stable mission ID and settings for the gathering objective only.");
        return false;
    }
    for (const FName GatheringId : {MissionId, ResourceGathering.ObjectiveId, ResourceGathering.EarlyTargetCacheId,
        ResourceGathering.SharedTargetCacheId})
    {
        if (Rooms.ContainsByPredicate([GatheringId](const FGirlSaviorExpeditionRoomStep& Room)
            { return Room.RoomId == GatheringId; }))
        {
            OutError = LOCTEXT("GatheringIdentityCollision", "Use different IDs for the mission, rooms, objective and marked caches.");
            return false;
        }
    }
    if (MissionId == ResourceGathering.ObjectiveId || MissionId == ResourceGathering.EarlyTargetCacheId
        || MissionId == ResourceGathering.SharedTargetCacheId)
    {
        OutError = LOCTEXT("GatheringMissionIdentityCollision", "Use a different ID for the mission, objective and marked caches.");
        return false;
    }
    return true;
}

bool FGirlSaviorExpeditionSpec::ValidateHunt(FText& OutError) const
{
    if (Mode != EGirlSaviorExpeditionMode::Hunt)
    {
        if (Hunt.RequiredRescuedHeroineId.IsNone() && Hunt.TargetInstanceId.IsNone()
            && Hunt.TargetRole == EGirlSaviorEnemyRole::Pursuer && Hunt.TargetDisplayName.IsEmpty()
            && Hunt.EliteKillAwards.IsEmpty() && Hunt.ObjectiveAwards.IsEmpty())
        {
            return true;
        }
        OutError = LOCTEXT("UnexpectedHunt", "Hunt settings are available only in Hunt mode.");
        return false;
    }
    if (!GirlSavior::ExpeditionValidation::ValidateRoomRules(Mode, RouteTopology, Rooms, OutError))
    {
        return false;
    }
    if (!GirlSavior::ExpeditionUpgrades::IsStableUpgradeId(Hunt.TargetInstanceId))
    {
        OutError = LOCTEXT("InvalidHuntRewardSourceId", "The Hunt target key needs ASCII letters, digits, periods, underscores or hyphens.");
        return false;
    }
    TSet<FName> StableIds{MissionId, Hunt.RequiredRescuedHeroineId, Hunt.TargetInstanceId};
    if (StableIds.Contains(NAME_None) || StableIds.Num() != 3 || !RewardWeaponId.IsNone()
        || !RescuedHeroineId.IsNone() || Hunt.TargetDisplayName.IsEmptyOrWhitespace()
        || Hunt.TargetRole != EGirlSaviorEnemyRole::Stonebreaker || !EnemyRoles.Contains(Hunt.TargetRole))
    {
        OutError = LOCTEXT("InvalidHuntTarget", "A Hunt needs a distinct mission, prerequisite heroine and named Stonebreaker target.");
        return false;
    }
    for (const FGirlSaviorExpeditionRoomStep& Room : Rooms)
    {
        if (Room.RoomId.IsNone() || StableIds.Contains(Room.RoomId))
        {
            OutError = LOCTEXT("InvalidHuntRoomIds", "A Hunt needs distinct room IDs that differ from its mission, heroine and target IDs.");
            return false;
        }
        StableIds.Add(Room.RoomId);
    }
    const UDataTable* Materials = IsValid(CombatLootProfile) ? CombatLootProfile->MaterialTable.Get() : nullptr;
    if (!IsValid(Materials) || Materials->GetRowStruct() != FGirlSaviorMaterialRow::StaticStruct()
        || !GirlSavior::Rescue::AreCanonicalAwards(Hunt.EliteKillAwards)
        || !GirlSavior::Rescue::AreCanonicalAwards(Hunt.ObjectiveAwards))
    {
        OutError = LOCTEXT("InvalidHuntAwards", "A Hunt needs a combat loot profile and separate, nonempty material awards with positive counts.");
        return false;
    }
    for (const TArray<FGirlSaviorMaterialAward>* Awards : {&Hunt.EliteKillAwards, &Hunt.ObjectiveAwards})
    {
        for (const FGirlSaviorMaterialAward& Award : *Awards)
        {
            if (!Materials->FindRow<FGirlSaviorMaterialRow>(Award.MaterialId, TEXT("Hunt award"), false))
            {
                OutError = FText::Format(LOCTEXT("UnknownHuntAward", "Hunt award material {0} is missing from the catalog."),
                    FText::FromName(Award.MaterialId));
                return false;
            }
        }
    }
    OutError = FText::GetEmpty();
    return true;
}

bool FGirlSaviorExpeditionSpec::ValidateRescueObjectiveAwards(FText& OutError) const
{
    if (Mode != EGirlSaviorExpeditionMode::HeroineRescue)
    {
        if (RescueObjectiveAwards.IsEmpty())
        {
            return true;
        }
        OutError = LOCTEXT("UnexpectedRescueAwards", "Награды за эвакуацию доступны только в спасательной вылазке.");
        return false;
    }

    const UDataTable* Materials = IsValid(CombatLootProfile) ? CombatLootProfile->MaterialTable.Get() : nullptr;
    if (!IsValid(Materials) || Materials->GetRowStruct() != FGirlSaviorMaterialRow::StaticStruct()
        || !GirlSavior::Rescue::AreCanonicalAwards(RescueObjectiveAwards))
    {
        OutError = LOCTEXT("InvalidRescueAwards", "Задайте профиль добычи и уникальные материалы награды с положительным количеством.");
        return false;
    }
    for (const auto& Award : RescueObjectiveAwards)
    {
        if (!Materials->FindRow<FGirlSaviorMaterialRow>(Award.MaterialId, TEXT("Rescue objective"), false))
        {
            OutError = FText::Format(LOCTEXT("UnknownRescueAward", "Материал награды «{0}» отсутствует в каталоге."),
                FText::FromName(Award.MaterialId));
            return false;
        }
    }
    return true;
}

#if WITH_EDITOR
EDataValidationResult UGirlSaviorExpeditionDefinition::IsDataValid(FDataValidationContext& Context) const
{
    FText Error;
    const auto Spec = MakeSpec();
    if (!ValidateDefinition(Error) || !Spec.ValidateLaunchPolicy(Error))
    {
        Context.AddError(Error);
        return EDataValidationResult::Invalid;
    }
    if (LaunchPolicy.Policy != EGirlSaviorExpeditionLaunchPolicy::Authored)
    {
        const auto* Catalog = LaunchPolicy.Generation.Get();
        const auto ExpectedProfile = UGirlSaviorExpeditionCatalog::GetExpeditionType(Mode);
        if (!IsValid(Catalog) || !ExpectedProfile.IsSet() || Catalog->Profile != *ExpectedProfile
            || Catalog->MissionId != MissionId
            || Catalog->ObjectiveId != GirlSavior::ExpeditionAssembly::GetGeneratedExpeditionObjectiveId(Spec)
            || (Mode == EGirlSaviorExpeditionMode::ResourceGathering && Catalog->RegionId != Spec.RegionId))
        {
            Context.AddError(LOCTEXT("InvalidLaunchCatalog", "Каталог сборки не соответствует цели этой вылазки."));
            return EDataValidationResult::Invalid;
        }
        const auto CatalogErrors = Catalog->GetAssemblyValidationErrors();
        if (!CatalogErrors.IsEmpty())
        {
            for (const FString& CatalogError : CatalogErrors)
            {
                Context.AddError(FText::FromString(CatalogError));
            }
            return EDataValidationResult::Invalid;
        }
    }
    const UWorld* World = DestinationMap.LoadSynchronous();
    const auto* Settings = World ? World->GetWorldSettings(/*bCheckStreamingPersistent=*/false, /*bChecked=*/false) : nullptr;
    const auto* ModeDefaults = Settings && Settings->DefaultGameMode ? GetDefault<AGameModeBase>(Settings->DefaultGameMode) : nullptr;
    const AGirlSaviorCombatEncounter* Receiver = nullptr;
    int32 ReceiverCount = 0;
    if (World && World->PersistentLevel)
    {
        for (const AActor* Actor : World->PersistentLevel->Actors)
        {
            if (const auto* Encounter = Cast<AGirlSaviorCombatEncounter>(Actor))
            {
                Receiver = Encounter;
                ++ReceiverCount;
            }
        }
    }
    if (ReceiverCount != 1 || !IsValid(Receiver->ExpeditionRoute) || Receiver->ExpeditionRoute->GetWorld() != World
        || Receiver->ExpeditionRoute->MissionId != MissionId || !ModeDefaults
        || !ModeDefaults->DefaultPawnClass || !ModeDefaults->DefaultPawnClass->IsChildOf(AGirlSaviorCharacter::StaticClass()))
    {
        Context.AddError(FText::Format(LOCTEXT("MissingMissionReceiver",
            "{0}: {1} must spawn a GirlSavior character and contain one encounter bound to this mission's route."),
            FText::FromName(MissionId), FText::FromString(DestinationMap.ToString())));
        return EDataValidationResult::Invalid;
    }
    return EDataValidationResult::Valid;
}
#endif

#undef LOCTEXT_NAMESPACE
