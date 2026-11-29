#include "Expeditions/GirlSaviorExpeditionDefinition.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Misc/PackageName.h"
#include "Support/GirlSaviorSupportValidation.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionDefinition"

using GirlSavior::SupportValidation::Fail;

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
        if (Role > EGirlSaviorEnemyRole::Charger || ListedRoles.Contains(Role))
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
    if (!bWeaponSearch && Mode != EGirlSaviorExpeditionMode::CombatClear && Mode != EGirlSaviorExpeditionMode::HeroineRescue)
    {
        return Reject(TEXT("Mode"), LOCTEXT("InvalidMode", "Choose a supported authored mission mode."));
    }
    if (bWeaponSearch ? (RewardWeaponId.IsNone() || RewardWeaponId == FName(TEXT("Pistol"))) : !RewardWeaponId.IsNone())
    {
        return Reject(TEXT("RewardWeaponId"), LOCTEXT("InvalidReward", "Assign a weapon reward for a weapon search only."));
    }

    if ((Mode == EGirlSaviorExpeditionMode::HeroineRescue) != !RescuedHeroineId.IsNone())
    {
        return Reject(TEXT("RescuedHeroineId"), LOCTEXT("InvalidRescueHeroine", "Assign a heroine ID to a rescue mission only."));
    }

    const auto FinalRule = bWeaponSearch ? EGirlSaviorExpeditionRoomRule::RewardRoom
        : EGirlSaviorExpeditionRoomRule::PassThrough;
    if (Rooms.IsEmpty() || Rooms.Last().Rule != FinalRule)
    {
        return Reject(TEXT("Rooms"), LOCTEXT("MissingFinalRoom", "End with the room rule required by the mission mode."));
    }
    TSet<FName> RoomIds;
    bool bHasMandatoryCombat = false;
    for (int32 Index = 0; Index < Rooms.Num(); ++Index)
    {
        const FGirlSaviorExpeditionRoomStep& Room = Rooms[Index];
        if (Room.RoomId.IsNone() || RoomIds.Contains(Room.RoomId))
        {
            return Reject(FString::Printf(TEXT("Rooms[%d].RoomId"), Index),
                LOCTEXT("InvalidRoomId", "Assign a different room ID to each step."));
        }
        RoomIds.Add(Room.RoomId);
        if (Room.Rule > EGirlSaviorExpeditionRoomRule::RewardRoom
            || (Room.Rule == EGirlSaviorExpeditionRoomRule::RewardRoom && Index != Rooms.Num() - 1))
        {
            return Reject(FString::Printf(TEXT("Rooms[%d].Rule"), Index),
                LOCTEXT("InvalidRoomRule", "Choose a supported rule. Only the final step can be the reward room."));
        }
        bHasMandatoryCombat |= Room.Rule == EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies;
    }
    if (!bHasMandatoryCombat)
    {
        return Reject(TEXT("Rooms"), LOCTEXT("MissingCombat", "Place a mandatory combat step before the reward room."));
    }
    if (CombatLootProfile && !CombatLootProfile->ValidateProfile(OutError))
    {
        return false;
    }
    OutError = FText::GetEmpty();
    return true;
}

FGirlSaviorExpeditionSpec UGirlSaviorExpeditionDefinition::MakeSpec() const
{
    FGirlSaviorExpeditionSpec Spec;
    Spec.Mode = Mode;
    Spec.MissionId = MissionId;
    Spec.DisplayName = DisplayName;
    Spec.Description = Description;
    Spec.LocationIcon = LocationIcon;
    Spec.EnemyRoles = EnemyRoles;
    Spec.DestinationMap = DestinationMap;
    Spec.RewardWeaponId = RewardWeaponId;
    Spec.Rooms = Rooms;
    Spec.RescuedHeroineId = RescuedHeroineId;
    Spec.CombatLootProfile = CombatLootProfile;
    return Spec;
}

#if WITH_EDITOR
EDataValidationResult UGirlSaviorExpeditionDefinition::IsDataValid(FDataValidationContext& Context) const
{
    FText Error;
    if (!ValidateDefinition(Error))
    {
        Context.AddError(Error);
        return EDataValidationResult::Invalid;
    }
    return EDataValidationResult::Valid;
}
#endif

#undef LOCTEXT_NAMESPACE
