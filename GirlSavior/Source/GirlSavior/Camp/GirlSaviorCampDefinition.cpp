#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampConstruction.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Camp/GirlSaviorCampUpgradeWidget.h"

#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorFixedTestExpedition.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportValidation.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"

#if WITH_EDITOR
#include "Camp/GirlSaviorCampPlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "GirlSaviorCampDefinition"

using GirlSavior::SupportValidation::Fail;

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorCampDefinition, Log, All);

bool UGirlSaviorCampDefinition::ValidateLegacyMissionText(FText& OutError) const
{
    if (MissionId.IsNone())
    {
        return Fail(*this, TEXT("MissionId"), LOCTEXT("MissionIdRequired", "The mission needs a stable ID."), OutError);
    }
    if (MissionName.IsEmptyOrWhitespace())
    {
        return Fail(*this, TEXT("MissionName"), LOCTEXT("MissionNameRequired", "The mission needs a title."), OutError);
    }
    if (MissionDescription.IsEmptyOrWhitespace())
    {
        return Fail(*this, TEXT("MissionDescription"), LOCTEXT("MissionDescriptionRequired", "The mission needs a description."), OutError);
    }
    return true;
}

bool UGirlSaviorCampDefinition::ValidateTablePrerequisites(FText& OutError) const
{
    return (ExpeditionCatalog || ValidateLegacyMissionText(OutError)) && ValidateSupportRoster(OutError);
}

bool UGirlSaviorCampDefinition::ValidateConstructionMaterialTable(FText& OutError) const
{
    if (!IsValid(ConstructionMaterialTable) || ConstructionMaterialTable->GetRowStruct() != FGirlSaviorMaterialRow::StaticStruct())
    {
        OutError = LOCTEXT("MissingConstructionMaterialTable", "Данные о стройматериалах недоступны.");
        return false;
    }

    for (const auto& Offer : GirlSavior::CampConstruction::GetCampConstructionOffers())
    {
        for (const FGirlSaviorMaterialAward& Cost : Offer.Cost)
        {
            const auto* Material = ConstructionMaterialTable->FindRow<FGirlSaviorMaterialRow>(
                Cost.MaterialId, TEXT("Camp construction catalog"), /*bWarnIfRowMissing=*/false);
            if (!Material || Material->Group != EGirlSaviorMaterialGroup::Construction || Material->DisplayName.IsEmptyOrWhitespace())
            {
                OutError = FText::Format(LOCTEXT("InvalidConstructionMaterial", "Данные строительного ресурса {0} недоступны."),
                    FText::FromName(Cost.MaterialId));
                return false;
            }
        }
    }
    OutError = FText::GetEmpty();
    return true;
}

// Resolve the complete authored roster before looking at the subset advertised by Camp.
bool UGirlSaviorCampDefinition::ValidateSupportRoster(FText& OutError) const
{
    if (AvailableAbilityIds.Num() != 3 || Roster.Num() != 3)
    {
        return Fail(*this, TEXT("Roster / AvailableAbilityIds"),
            LOCTEXT("FixtureSize", "Camp requires three heroines and three offered abilities."), OutError);
    }

    TSet<FName> HeroineIds;
    TMap<FName, FGirlSaviorSupportOffer> OwnedOffers;
    TArray<const UGirlSaviorSupportAbilityDefinition*> SelectedAbilities;
    for (int32 Index = 0; Index < Roster.Num(); ++Index)
    {
        const UGirlSaviorHeroineDefinition* Heroine = Roster[Index];
        const FString Field = FString::Printf(TEXT("Roster[%d]"), Index);
        if (!IsValid(Heroine))
        {
            return Fail(*this, Field, LOCTEXT("MissingHeroine", "Assign a heroine asset."), OutError);
        }
        if (!Heroine->Validate(OutError))
        {
            return false;
        }
        if (HeroineIds.Contains(Heroine->HeroineId))
        {
            return Fail(*Heroine, TEXT("HeroineId"), LOCTEXT("RepeatedHeroine", "Each roster entry needs a unique heroine ID."), OutError);
        }
        HeroineIds.Add(Heroine->HeroineId);
        if (Heroine->ActiveAbility && Heroine->PassiveAbility)
        {
            SelectedAbilities.Add(Heroine->ActiveAbility.Get());
            SelectedAbilities.Add(Heroine->PassiveAbility.Get());
        }

        for (const UGirlSaviorSupportAbilityDefinition* Ability : Heroine->Abilities)
        {
            if (OwnedOffers.Contains(Ability->AbilityId))
            {
                return Fail(*Heroine, TEXT("Abilities"),
                    FText::Format(LOCTEXT("SharedOwnership", "Ability ID {0} already has a roster owner."),
                        FText::FromName(Ability->AbilityId)), OutError);
            }
            OwnedOffers.Add(Ability->AbilityId, FGirlSaviorSupportOffer{Heroine, Ability});
        }
    }

    // One offered card per heroine also rejects repeated IDs in the offer list.
    TSet<const UGirlSaviorHeroineDefinition*> OfferedHeroines;
    TArray<const UGirlSaviorSupportAbilityDefinition*, TInlineAllocator<3>> OfferedAbilities;
    for (int32 Index = 0; Index < AvailableAbilityIds.Num(); ++Index)
    {
        const FName AbilityId = AvailableAbilityIds[Index];
        const FGirlSaviorSupportOffer* Offer = OwnedOffers.Find(AbilityId);
        const FString Field = FString::Printf(TEXT("AvailableAbilityIds[%d]"), Index);
        if (!Offer)
        {
            return Fail(*this, Field, LOCTEXT("UnownedOffer", "The offer must resolve to an ability owned by a roster heroine."), OutError);
        }
        if (OfferedHeroines.Contains(Offer->Heroine))
        {
            return Fail(*this, Field, LOCTEXT("RepeatedOfferOwner", "Each heroine can offer only one ability in this fixture."), OutError);
        }
        OfferedHeroines.Add(Offer->Heroine);
        OfferedAbilities.Add(Offer->Ability);
    }

    // Validate every advertised pair, including the ability and mechanic data in each.
    for (int32 First = 0; First < OfferedAbilities.Num(); ++First)
    {
        for (int32 Second = First + 1; Second < OfferedAbilities.Num(); ++Second)
        {
            if (!UGirlSaviorSupportAbilityDefinition::ValidatePair(*OfferedAbilities[First], *OfferedAbilities[Second], OutError))
            {
                return false;
            }
        }
    }
    for (int32 First = 0; First < SelectedAbilities.Num(); ++First)
    {
        for (int32 Second = First + 1; Second < SelectedAbilities.Num(); ++Second)
        {
            if (!UGirlSaviorSupportAbilityDefinition::ValidatePair(*SelectedAbilities[First], *SelectedAbilities[Second], OutError))
            {
                return false;
            }
        }
    }
    OutError = FText::GetEmpty();
    return true;
}

bool UGirlSaviorCampDefinition::ValidateLaunchSettings(FText& OutError) const
{
    if (ProgressionRules && !ProgressionRules->ExperienceRules.IsValid())
    {
        return Fail(*this, TEXT("ProgressionRules"), LOCTEXT("InvalidProgressionRules", "Проверьте правила опыта."), OutError);
    }
    if (!IsValid(WeaponTable))
    {
        return Fail(*this, TEXT("WeaponTable"), LOCTEXT("MissingWeaponTable", "Таблица оружия недоступна."), OutError);
    }
    TArray<FGirlSaviorResolvedWeaponSlot> StarterSlots;
    return ResolveWeaponLoadout(*WeaponTable, FGirlSaviorWeaponLoadout{}, StarterSlots, OutError)
        && GirlSavior::ExpeditionValidation::ValidateSavedWorldReference(*this, TEXT("CampMap"), CampMap, OutError);
}

bool UGirlSaviorCampDefinition::Validate(FText& OutError) const
{
    if (!ValidateSupportRoster(OutError) || !ValidateLaunchSettings(OutError))
    {
        return false;
    }
    const TArray<FText> Errors = GatherExpeditionValidationErrors();
    OutError = Errors.IsEmpty() ? FText::GetEmpty() : Errors[0];
    return Errors.IsEmpty();
}

TArray<FName> UGirlSaviorCampDefinition::GetListedMissionIds() const
{
    if (!ExpeditionCatalog)
    {
        return MissionId.IsNone() ? TArray<FName>{} : TArray<FName>{MissionId};
    }
    TArray<FName> ListedMissionIds;
    if (IsValid(ExpeditionCatalog))
    {
        TArray<FText> IdentityErrors;
        ExpeditionCatalog->InspectMissionIds(ListedMissionIds, IdentityErrors);
        for (const FText& Error : IdentityErrors)
        {
            UE_LOG(LogGirlSaviorCampDefinition, Log, TEXT("%s"), *Error.ToString());
        }
    }
    return ListedMissionIds;
}

bool UGirlSaviorCampDefinition::ResolveExpedition(FName RequestedMissionId, FGirlSaviorExpeditionSpec& OutSpec,
    FText& OutError) const
{
    FGirlSaviorExpeditionSpec ResolvedSpec;
    if (!ExpeditionCatalog)
    {
        if (GirlSavior::FixedTestExpedition::IsMission(RequestedMissionId))
        {
            return Fail(*this, TEXT("MissionId"), LOCTEXT("UnavailableMission", "Вылазка недоступна."), OutError);
        }
        if (!ValidateLegacyMissionText(OutError))
        {
            return false;
        }
        if (RequestedMissionId != MissionId)
        {
            return Fail(*this, TEXT("MissionId"), LOCTEXT("UnavailableMission", "Вылазка недоступна."), OutError);
        }
        if (!GirlSavior::ExpeditionValidation::ValidateSavedWorldReference(*this, TEXT("ExpeditionMap"), ExpeditionMap, OutError))
        {
            return false;
        }
        ResolvedSpec.MissionId = MissionId;
        ResolvedSpec.RegionId = UGirlSaviorExpeditionCatalog::GetStartingRegionId();
        ResolvedSpec.DisplayName = MissionName;
        ResolvedSpec.Description = MissionDescription;
        ResolvedSpec.DestinationMap = ExpeditionMap;
    }
    else
    {
        if (!IsValid(ExpeditionCatalog))
        {
            return Fail(*this, TEXT("ExpeditionCatalog"), LOCTEXT("InvalidCatalog", "The expedition catalog is unavailable."), OutError);
        }
        const auto* Definition = ExpeditionCatalog->FindUniqueExpedition(RequestedMissionId, OutError);
        if (!Definition || !Definition->ValidateDefinition(OutError) || !ExpeditionCatalog->ValidateMissionRegions(*Definition, OutError))
        {
            return false;
        }
        if (Definition->Mode == EGirlSaviorExpeditionMode::WeaponSearch)
        {
            const auto* RewardRow = IsValid(WeaponTable) && WeaponTable->GetRowStruct() == FGirlSaviorWeaponRow::StaticStruct()
                ? WeaponTable->FindRow<FGirlSaviorWeaponRow>(Definition->RewardWeaponId, TEXT("ExpeditionReward"), false)
                : nullptr;
            const FString RewardField = FString::Printf(TEXT("RewardWeaponId [%s]"), *RequestedMissionId.ToString());
            if (!RewardRow)
            {
                return Fail(*Definition, RewardField, FText::Format(
                    LOCTEXT("MissingRewardRow", "The shared weapon table must provide row {0}."),
                    FText::FromName(Definition->RewardWeaponId)), OutError);
            }
            FText RewardError;
            if (!RewardRow->Validate(RewardError))
            {
                return Fail(*Definition, RewardField, RewardError, OutError);
            }
        }
        ResolvedSpec = Definition->MakeSpec();
        if (Definition->Mode == EGirlSaviorExpeditionMode::HeroineRescue)
        {
            const auto* Heroine = FindUniqueRosterHeroine(Definition->RescuedHeroineId);
            if (!Heroine || Heroine->DisplayName.IsEmptyOrWhitespace())
            {
                return Fail(*Definition, TEXT("RescuedHeroineId"),
                    LOCTEXT("UnknownRescueHeroine", "The rescue target must resolve to one named heroine in the Camp roster."), OutError);
            }
            ResolvedSpec.RescueHeroineDisplayName = Heroine->DisplayName;
        }
        else if (Definition->Mode == EGirlSaviorExpeditionMode::Hunt)
        {
            const auto* Heroine = FindUniqueRosterHeroine(Definition->Hunt.RequiredRescuedHeroineId);
            if (!Heroine || Heroine->DisplayName.IsEmptyOrWhitespace())
            {
                return Fail(*Definition, TEXT("Hunt.RequiredRescuedHeroineId"),
                    LOCTEXT("UnknownHuntPrerequisite", "The Hunt prerequisite must resolve to one named heroine in the Camp roster."),
                    OutError);
            }
        }
    }

    if (ResolvedSpec.DestinationMap.ToSoftObjectPath().GetLongPackageFName() == CampMap.ToSoftObjectPath().GetLongPackageFName())
    {
        const FString DestinationField = FString::Printf(TEXT("CampMap / DestinationMap [%s]"), *RequestedMissionId.ToString());
        return Fail(*this, DestinationField, LOCTEXT("SameMap", "Camp and expedition must use different map packages."), OutError);
    }
    OutSpec = MoveTemp(ResolvedSpec);
    OutError = FText::GetEmpty();
    return true;
}

const UGirlSaviorHeroineDefinition* UGirlSaviorCampDefinition::FindUniqueRosterHeroine(FName HeroineId) const
{
    if (HeroineId.IsNone())
    {
        return nullptr;
    }

    const UGirlSaviorHeroineDefinition* Match = nullptr;
    for (const UGirlSaviorHeroineDefinition* Heroine : Roster)
    {
        if (IsValid(Heroine) && Heroine->HeroineId == HeroineId)
        {
            if (Match)
            {
                return nullptr;
            }
            Match = Heroine;
        }
    }
    return Match;
}

TArray<FText> UGirlSaviorCampDefinition::GatherExpeditionValidationErrors() const
{
    TArray<FText> Errors;
    TArray<FName> ListedMissionIds;
    if (!ExpeditionCatalog)
    {
        ListedMissionIds.Add(MissionId);
    }
    else if (IsValid(ExpeditionCatalog))
    {
        ExpeditionCatalog->InspectMissionIds(ListedMissionIds, Errors);
    }
    else
    {
        Fail(*this, TEXT("ExpeditionCatalog"), LOCTEXT("MissingCatalog", "Assign a valid expedition catalog."),
            Errors.AddDefaulted_GetRef());
    }
    for (const FName ListedMissionId : ListedMissionIds)
    {
        FGirlSaviorExpeditionSpec Spec;
        FText Error;
        if (!ResolveExpedition(ListedMissionId, Spec, Error))
        {
            Errors.Add(MoveTemp(Error));
        }
    }
    return Errors;
}

// Look up the card by stable ID in the authored owner list.
FGirlSaviorSupportOffer UGirlSaviorCampDefinition::FindOffer(FName AbilityId) const
{
    if (AbilityId.IsNone() || !AvailableAbilityIds.Contains(AbilityId))
    {
        return {};
    }

    for (const UGirlSaviorHeroineDefinition* Heroine : Roster)
    {
        if (!IsValid(Heroine))
        {
            continue;
        }
        for (const UGirlSaviorSupportAbilityDefinition* Ability : Heroine->Abilities)
        {
            if (IsValid(Ability) && Ability->AbilityId == AbilityId)
            {
                return {Heroine, Ability};
            }
        }
    }
    return {};
}

// Reject invalid selections before writing either result, preserving the caller's draft on failure.
bool UGirlSaviorCampDefinition::ResolveLaunchPair(FName FirstId, FName SecondId,
    FGirlSaviorSupportOffer& OutFirst, FGirlSaviorSupportOffer& OutSecond, FText& OutError) const
{
    if (!ValidateSupportRoster(OutError))
    {
        return false;
    }

    const FGirlSaviorSupportOffer First = FindOffer(FirstId);
    const FGirlSaviorSupportOffer Second = FindOffer(SecondId);
    if (!First.Ability || !Second.Ability || FirstId == SecondId)
    {
        return Fail(*this, TEXT("AvailableAbilityIds"),
            LOCTEXT("InvalidSelection", "Select two different offered abilities."), OutError);
    }

    OutFirst = First;
    OutSecond = Second;
    return true;
}

#if WITH_EDITOR
EDataValidationResult UGirlSaviorCampDefinition::IsDataValid(FDataValidationContext& Context) const
{
    TArray<FText> Errors = GatherExpeditionValidationErrors();
    if (ProgressionRules && (!ProgressionWidgetClass || ProgressionWidgetClass->HasAnyClassFlags(CLASS_Abstract)))
    {
        Errors.Add(LOCTEXT("MissingProgressionWidget", "Назначьте экран покупки рангов лагеря."));
    }
    FText Error;
    if (!ValidateConstructionMaterialTable(Error))
    {
        Errors.Add(Error);
    }
    if (!ValidateSupportRoster(Error))
    {
        Errors.Add(Error);
    }
    if (!ValidateLaunchSettings(Error))
    {
        Errors.Add(Error);
    }
    else if (IsValid(ExpeditionCatalog))
    {
        const UWorld* World = CampMap.LoadSynchronous();
        const auto* Settings = World ? World->GetWorldSettings(/*bCheckStreamingPersistent=*/false, /*bChecked=*/false) : nullptr;
        const auto* Defaults = Settings && Settings->DefaultGameMode ? GetDefault<AGameModeBase>(Settings->DefaultGameMode) : nullptr;
        if (!Defaults || !Defaults->PlayerControllerClass || !Defaults->DefaultPawnClass
            || !Defaults->PlayerControllerClass->IsChildOf(AGirlSaviorCampPlayerController::StaticClass())
            || !Defaults->DefaultPawnClass->IsChildOf(ACharacter::StaticClass()))
        {
            Errors.Add(FText::Format(LOCTEXT("MissingCampReceiver", "{0}: Camp requires a Camp player controller possessing a character."),
                FText::FromString(CampMap.ToString())));
        }
    }
    bool bValidDestinations = true;
    if (IsValid(ExpeditionCatalog))
    {
        for (const UGirlSaviorExpeditionDefinition* Expedition : ExpeditionCatalog->Expeditions)
        {
            if (IsValid(Expedition) && Expedition->IsDataValid(Context) == EDataValidationResult::Invalid)
            {
                bValidDestinations = false;
            }
        }
    }
    for (const FText& ValidationError : Errors)
    {
        Context.AddError(ValidationError);
    }
    return Errors.IsEmpty() && bValidDestinations ? EDataValidationResult::Valid : EDataValidationResult::Invalid;
}
#endif

#undef LOCTEXT_NAMESPACE
