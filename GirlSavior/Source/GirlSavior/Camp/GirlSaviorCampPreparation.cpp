#include "Camp/GirlSaviorCampPreparation.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Engine/DataTable.h"
#include "Progression/GirlSaviorProgressionItems.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"

#include "Camp/GirlSaviorCampDefinition.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorFixedTestExpedition.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Support/GirlSaviorHeroineDefinition.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampPreparation"

// Seed the draft only when the entire remembered pair is still available and valid.
void FGirlSaviorCampPreparation::Begin(const UGirlSaviorCampDefinition& Catalog, TConstArrayView<FName> ConfirmedIds)
{
    HuntTargetId = NAME_None;
    bSearchForLioraRing = false;
    MissionId = Catalog.ExpeditionCatalog ? NAME_None : Catalog.MissionId;
    AbilityIds.Reset();
    if (ConfirmedIds.Num() == SlotCount)
    {
        FGirlSaviorSupportOffer First;
        FGirlSaviorSupportOffer Second;
        FText Error;
        if (Catalog.ResolveLaunchPair(ConfirmedIds[0], ConfirmedIds[1], First, Second, Error))
        {
            AbilityIds.Append(ConfirmedIds.GetData(), ConfirmedIds.Num());
        }
    }
}

bool FGirlSaviorCampPreparation::SelectMission(FName RequestedMissionId, const UGirlSaviorCampDefinition& Catalog, FText& OutError)
{
    FGirlSaviorExpeditionSpec SelectedExpedition;
    if (!Catalog.ResolveExpedition(RequestedMissionId, SelectedExpedition, OutError))
    {
        return false;
    }
    if (!bKeepGatheringPreference && MissionId != SelectedExpedition.MissionId)
    {
        bSearchForLioraRing = false;
    }
    MissionId = SelectedExpedition.MissionId;
    return true;
}

EGirlSaviorCampSelectionChange FGirlSaviorCampPreparation::ToggleAbility(
    const UGirlSaviorCampDefinition& Catalog, FName AbilityId)
{
    if (GirlSavior::FixedTestExpedition::IsMission(MissionId) || AbilityId.IsNone())
    {
        return EGirlSaviorCampSelectionChange::Unavailable;
    }
    const int32 SelectedSlot = AbilityIds.IndexOfByKey(AbilityId);
    if (SelectedSlot != INDEX_NONE)
    {
        TryAssignSupportSlot(Catalog, SelectedSlot, NAME_None);
        return EGirlSaviorCampSelectionChange::Removed;
    }
    for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
    {
        if (!AbilityIds.IsValidIndex(SlotIndex) || AbilityIds[SlotIndex].IsNone())
        {
            return TryAssignSupportSlot(Catalog, SlotIndex, AbilityId)
                ? EGirlSaviorCampSelectionChange::Selected : EGirlSaviorCampSelectionChange::Unavailable;
        }
    }
    return Catalog.FindOffer(AbilityId).Ability ? EGirlSaviorCampSelectionChange::Full : EGirlSaviorCampSelectionChange::Unavailable;
}

bool FGirlSaviorCampPreparation::TryAssignSupportSlot(const UGirlSaviorCampDefinition& Catalog,
    int32 SlotIndex, FName AbilityId)
{
    if (GirlSavior::FixedTestExpedition::IsMission(MissionId) || SlotIndex < 0 || SlotIndex >= SlotCount || (!AbilityId.IsNone() && !Catalog.FindOffer(AbilityId).Heroine))
    {
        return false;
    }
    const int32 OtherIndex = 1 - SlotIndex;
    if (!AbilityId.IsNone() && AbilityIds.IsValidIndex(OtherIndex) && AbilityIds[OtherIndex] == AbilityId)
    {
        return false;
    }
    AbilityIds.SetNum(SlotCount);
    AbilityIds[SlotIndex] = AbilityId;
    while (!AbilityIds.IsEmpty() && AbilityIds.Last().IsNone())
    {
        AbilityIds.Pop();
    }
    return true;
}

void FGirlSaviorCampPreparation::RestoreSupportSlots(const UGirlSaviorCampDefinition& Catalog,
    TConstArrayView<FName> ConfirmedIds, const TSet<FName>& RescuedHeroineIds)
{
    AbilityIds.Reset();
    for (int32 Index = 0; Index < ConfirmedIds.Num() && Index < SlotCount; ++Index)
    {
        const auto Offer = Catalog.FindOffer(ConfirmedIds[Index]);
        if (Offer.Heroine && RescuedHeroineIds.Contains(Offer.Heroine->HeroineId))
        {
            TryAssignSupportSlot(Catalog, Index, ConfirmedIds[Index]);
        }
    }
}

// Both the live button state and the action itself use the same launch checks.
bool FGirlSaviorCampPreparation::ResolveForLaunch(const UGirlSaviorCampDefinition& Catalog,
    FGirlSaviorSupportOffer& OutFirst, FGirlSaviorSupportOffer& OutSecond, FText& OutError,
    FGirlSaviorExpeditionSpec* OutExpedition) const
{
    if (MissionId.IsNone())
    {
        OutError = LOCTEXT("UnavailableMission", "Вылазка недоступна.");
        return false;
    }
    OutFirst = {};
    OutSecond = {};
    FGirlSaviorExpeditionSpec ResolvedExpedition;
    if (!Catalog.ResolveExpedition(MissionId, ResolvedExpedition, OutError)
        || !Catalog.ValidateLaunchSettings(OutError))
    {
        return false;
    }
    FGirlSaviorSupportOffer* Offers[] = { &OutFirst, &OutSecond };
    const int32 SupportSlotCount = GirlSavior::FixedTestExpedition::IsMission(MissionId) ? 0 : AbilityIds.Num();
    for (int32 Index = 0; Index < SupportSlotCount; ++Index)
    {
        if (AbilityIds[Index].IsNone())
        {
            continue;
        }
        *Offers[Index] = Catalog.FindOffer(AbilityIds[Index]);
        if (!Offers[Index]->Heroine || (Index == 1 && OutFirst.Heroine == OutSecond.Heroine))
        {
            OutError = LOCTEXT("InvalidTeam", "Выберите разных доступных героинь.");
            return false;
        }
    }
    if (OutExpedition)
    {
        *OutExpedition = MoveTemp(ResolvedExpedition);
    }
    return true;
}

#undef LOCTEXT_NAMESPACE

bool FGirlSaviorCampPreparation::RequestExpeditionLaunch(UWorld& World, const UGirlSaviorCampDefinition& Catalog,
    UGirlSaviorExpeditionSessionSubsystem& Session, FText& OutError, TOptional<FGuid> ExpectedCampaignId) const
{
    return Session.RequestIsolatedMapLaunch(World, Catalog,
        [this, &Catalog](FGirlSaviorExpeditionSelection& Selection, FText& Error)
        {
            FGirlSaviorSupportOffer First;
            FGirlSaviorSupportOffer Second;
            if (!ResolveForLaunch(Catalog, First, Second, Error, &Selection.Mission))
            {
                return false;
            }
            if (Catalog.ExpeditionCatalog)
            {
                const auto* Definition = Catalog.ExpeditionCatalog->FindUniqueExpedition(Selection.Mission.MissionId, Error);
                if (!Definition) return false;
                Selection.MissionDefinition = FSoftObjectPath(Definition);
            }
            if (bSearchForLioraRing && (Selection.Mission.Mode == EGirlSaviorExpeditionMode::WeaponSearch
                || Selection.Mission.Mode == EGirlSaviorExpeditionMode::ResourceGathering))
            {
                Selection.PersonalRequestId = GirlSavior::ExpeditionRequests::LioraCopperRingId;
            }
            Selection.SupportHeroines[0] = First.Heroine;
            Selection.SupportHeroines[1] = Second.Heroine;
            Selection.ProgressionRules = Catalog.ProgressionRules.Get();
            if (!IsValid(Selection.ProgressionRules) && Selection.Mission.Mode != EGirlSaviorExpeditionMode::LegacyCombat)
            {
                Error = NSLOCTEXT("GirlSaviorCampPreparation", "MissingProgressionRules", "Назначьте правила опыта в данных лагеря.");
                return false;
            }
            return true;
        }, OutError, ExpectedCampaignId);
}
