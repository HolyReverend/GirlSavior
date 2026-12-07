#include "Camp/GirlSaviorCampPlayerController.h"

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampUpgradeWidget.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Engine/DataTable.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Save/GirlSaviorCampaignSaveGame.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampProgression"

void AGirlSaviorCampPlayerController::OpenProgressionStation(EGirlSaviorCampProgressionStation Station)
{
    const auto* Catalog = ResolveAuthoredCampCatalog();
    if (Page != EGirlSaviorCampPage::Walking || !CanUseGameplayInput() || IsLaunchInProgress()
        || !Catalog || !Catalog->ProgressionWidgetClass)
    {
        return;
    }
    auto* Widget = CreateWidget<UGirlSaviorCampUpgradeWidget>(this, Catalog->ProgressionWidgetClass);
    if (PresentModal(Widget, EGirlSaviorCampPage::Progression))
    {
        CurrentStation = Station;
        RefreshProgressionStation();
        Widget->FocusAvailableAction();
    }
}

void AGirlSaviorCampPlayerController::RefreshProgressionStation(const FText& Status)
{
    auto* Widget = Cast<UGirlSaviorCampUpgradeWidget>(ModalWidget);
    if (Page != EGirlSaviorCampPage::Progression || !Widget)
    {
        return;
    }
    PresentedPurchase.Reset();
    const bool bCampfire = CurrentStation == EGirlSaviorCampProgressionStation::Campfire;
    const auto Upgrade = bCampfire ? EGirlSaviorProgressionUpgrade::MaximumHealth : EGirlSaviorProgressionUpgrade::WeaponDamage;
    const FName WeaponId = bCampfire ? NAME_None : GirlSavior::Weapons::GetStarterWeaponId();
    auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Catalog = ResolveAuthoredCampCatalog();
    const auto* Rules = Catalog ? Catalog->ProgressionRules.Get() : nullptr;

    FGirlSaviorCampUpgradeView View;
    View.Station = bCampfire ? LOCTEXT("Hero", "Костёр · Герой") : LOCTEXT("Weapons", "Мастерская · Оружие");
    View.Attribute = bCampfire ? LOCTEXT("Health", "Максимальное здоровье") : LOCTEXT("Damage", "Урон пистолета");
    View.Action = LOCTEXT("Purchase", "Купить ранг I");
    View.Status = Status;
    if (bCampfire)
    {
        RefreshCampfireStoryOffer(View);
    }
    FText CatalogError;
    if (!State || !Rules || !Rules->ValidatePurchaseCatalog(CatalogError) || !Catalog->WeaponTable
        || Catalog->WeaponTable->GetRowStruct() != FGirlSaviorWeaponRow::StaticStruct())
    {
        View.Status = CatalogError.IsEmpty()
            ? LOCTEXT("Unavailable", "Данные кампании или улучшения недоступны.") : CatalogError;
        Widget->Refresh(View);
        return;
    }
    if (State->GetActiveExpeditionCheckpoint())
    {
        View.Status = LOCTEXT("ActiveExpedition", "Улучшения будут доступны после завершения вылазки.");
        Widget->Refresh(View);
        return;
    }
    const auto* Offer = Rules->FindPurchaseOffer(Upgrade, WeaponId);

    const auto CampaignId = Save->GetCampaignId();
    if (PendingPurchase && PendingPurchase->CampaignId != CampaignId)
    {
        PendingPurchase.Reset();
    }
    const auto& Progression = State->Progression;
    const int32 Rank = bCampfire ? Progression.PassiveRanks.FindRef(EGirlSaviorHeroPassiveProgressionLine::MaximumHealth)
        : Progression.WeaponRanks.FindRef(WeaponId).DamageRank;
    const auto Level = Rules->ExperienceRules.ProjectHeroLevel(Progression.BankedExperience);
    View.Experience = Level.bIsMaxLevel
        ? FText::Format(LOCTEXT("MaxLevel", "Уровень {0} · максимум · всего опыта {1}"), Level.Level, FText::AsNumber(Progression.BankedExperience))
        : FText::Format(LOCTEXT("Level", "Уровень {0} · опыт {1} / {2}"), Level.Level, Level.ExperienceIntoLevel, Level.ExperienceForNextLevel);
    const auto* Hero = Cast<AGirlSaviorCharacter>(GetPawn());
    const auto* Weapon = bCampfire ? nullptr : Catalog->WeaponTable->FindRow<FGirlSaviorWeaponRow>(WeaponId, TEXT("CampUpgrade"));
    const double Base = bCampfire && Hero && Hero->CombatVitals ? Hero->CombatVitals->MaxHealth : Weapon ? Weapon->DamagePerProjectile : 0.;
    const FText BaseValue = Base > 0. ? FText::AsNumber(Base) : FText::AsPercent(1.);
    const FText RankedValue = Base > 0. ? FText::AsNumber(Base * Offer->EffectMultiplier) : FText::AsPercent(Offer->EffectMultiplier);
    const auto Bonus = FText::AsPercent(Offer->EffectMultiplier - 1.);
    View.Effect = Rank == 0 ? FText::Format(LOCTEXT("Preview", "{0} → {1}  (+{2})"), BaseValue, RankedValue, Bonus)
        : FText::Format(LOCTEXT("Applied", "{0}  (+{1})"), RankedValue, Bonus);
    View.Requirement = Rank == 0
        ? FText::Format(LOCTEXT("NextRank", "Ранг 0 → I · доступен с уровня {0}"), Offer->RequiredHeroLevel)
        : LOCTEXT("Capped", "Ранг I · максимальный ранг улучшения");

    const bool bRetry = PendingPurchase && PendingPurchase->Upgrade == Upgrade && PendingPurchase->WeaponId == WeaponId;
    const auto& Costs = bRetry ? PendingPurchase->ShownCost : Offer->Cost;
    for (const auto& Cost : Costs)
    {
        const auto* Row = Rules->PurchaseMaterialTable->FindRow<FGirlSaviorMaterialRow>(Cost.MaterialId, TEXT("CampUpgrade"));
        if (Row)
        {
            View.Materials.Add({Row->DisplayName, Row->Icon, Cost.Count, State->Warehouse.FindRef(Cost.MaterialId)});
        }
    }

    const auto Reason = Save->GetProgressionPurchaseBlockReason(*Rules, Upgrade, WeaponId);
    if (PendingConstruction && PendingConstruction->CampaignId == CampaignId)
    {
        View.Status = LOCTEXT("CheckConstruction", "Откройте «Постройки» на Столе экспедиций и повторите проверку покупки.");
    }
    else if (PendingPurchase && !bRetry)
    {
        View.Status = bCampfire ? LOCTEXT("CheckWorkshop", "Сначала проверьте покупку в мастерской.")
            : LOCTEXT("CheckCampfire", "Сначала проверьте покупку у костра.");
    }
    else if (bRetry)
    {
        View.Action = LOCTEXT("Retry", "Повторить проверку");
        if (View.Status.IsEmpty())
        {
            View.Status = LOCTEXT("NeedsRetry", "Покупка ожидает подтверждения.");
        }
        View.bCanPurchase = !bPurchasing;
        PresentedPurchase = PendingPurchase;
    }
    else if (Reason.IsEmpty() && Rank == 0)
    {
        auto& Request = PresentedPurchase.Emplace();
        Request.CampaignId = CampaignId;
        Request.OperationId = FGuid::NewGuid();
        Request.Upgrade = Upgrade;
        Request.WeaponId = WeaponId;
        Request.ExpectedPriorRank = Rank;
        Request.ShownCost = Costs;
        View.bCanPurchase = true;
    }
    else if (View.Status.IsEmpty() && Rank == 0)
    {
        View.Status = Reason;
    }
    if (Rank > 0 && !bRetry)
    {
        View.Action = LOCTEXT("Owned", "Ранг приобретён");
    }
    if (bCampfire && PendingStoryAction.IsSet())
    {
        View.bCanPurchase = false;
    }
    Widget->Refresh(View);
}

void AGirlSaviorCampPlayerController::ConfirmProgressionPurchase()
{
    auto* Widget = Cast<UGirlSaviorCampUpgradeWidget>(ModalWidget);
    const auto* Catalog = ResolveAuthoredCampCatalog();
    auto* Save = GetCampaignSave();
    if ((Save && PendingConstruction && PendingConstruction->CampaignId == Save->GetCampaignId()) || bPurchasing
        || PendingStoryAction.IsSet() || Page != EGirlSaviorCampPage::Progression || !Widget || !PresentedPurchase || !Save
        || !Catalog || !Catalog->WeaponTable || !Catalog->ProgressionRules)
    {
        return;
    }
    PendingPurchase = PresentedPurchase;
    FText Status;
    {
        TGuardValue<bool> InFlight(bPurchasing, true);
        RefreshProgressionStation(LOCTEXT("Saving", "Проверяем покупку…"));
        if (!PendingPurchase)
        {
            return;
        }
        const auto Result = Save->TryCommitProgressionPurchase(*Catalog->WeaponTable, *Catalog->ProgressionRules, *PendingPurchase, Status);
        if (Result == EGirlSaviorCampaignCommitResult::Applied || Result == EGirlSaviorCampaignCommitResult::AlreadyApplied)
        {
            PendingPurchase.Reset();
            Status = LOCTEXT("Purchased", "Ранг I приобретён.");
        }
        else if (Result != EGirlSaviorCampaignCommitResult::FailedUnchanged && Result != EGirlSaviorCampaignCommitResult::Uncertain)
        {
            PendingPurchase.Reset();
        }
    }
    RefreshProgressionStation(Status);
    Widget->FocusAvailableAction();
}

#undef LOCTEXT_NAMESPACE
