#pragma once

#include "CoreMinimal.h"

class UGirlSaviorCampDefinition;
class UGirlSaviorExpeditionSessionSubsystem;
class UWorld;
struct FGirlSaviorExpeditionSpec;
struct FGirlSaviorSupportOffer;

enum class EGirlSaviorCampSelectionChange : uint8
{
    Selected,
    Removed,
    Full,
    Unavailable
};

// One table visit owns one ordered draft. The session owns any previously confirmed pair.
struct GIRLSAVIOR_API FGirlSaviorCampPreparation
{
    static constexpr int32 SlotCount = 2;

    void Begin(const UGirlSaviorCampDefinition& Catalog, TConstArrayView<FName> ConfirmedIds = {});
    bool SelectMission(FName RequestedMissionId, const UGirlSaviorCampDefinition& Catalog, FText& OutError);
    EGirlSaviorCampSelectionChange ToggleAbility(const UGirlSaviorCampDefinition& Catalog, FName AbilityId);
    bool TryAssignSupportSlot(const UGirlSaviorCampDefinition& Catalog, int32 SlotIndex, FName AbilityId);
    void RestoreSupportSlots(const UGirlSaviorCampDefinition& Catalog, TConstArrayView<FName> ConfirmedIds,
        const TSet<FName>& RescuedHeroineIds);
    bool ResolveForLaunch(const UGirlSaviorCampDefinition& Catalog, FGirlSaviorSupportOffer& OutFirst,
        FGirlSaviorSupportOffer& OutSecond, FText& OutError, FGirlSaviorExpeditionSpec* OutExpedition = nullptr) const;

    bool RequestExpeditionLaunch(UWorld& World, const UGirlSaviorCampDefinition& Catalog,
        UGirlSaviorExpeditionSessionSubsystem& Session, FText& OutError, TOptional<FGuid> ExpectedCampaignId = {}) const;

    bool bSearchForLioraRing = false;
    FName HuntTargetId;
    bool bKeepGatheringPreference = false;
    FName GetMissionId() const { return MissionId; }
    TConstArrayView<FName> GetAbilityIds() const { return AbilityIds; }

private:
    FName MissionId;
    TArray<FName, TInlineAllocator<SlotCount>> AbilityIds;
};
