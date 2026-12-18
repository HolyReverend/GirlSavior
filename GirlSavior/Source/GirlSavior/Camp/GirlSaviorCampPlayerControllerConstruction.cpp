#include "Camp/GirlSaviorCampPlayerController.h"

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPaths.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Save/GirlSaviorCampaignSaveGame.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampConstructionPage"

void AGirlSaviorCampPlayerController::RefreshCampConstructionPresentation()
{
    const auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    if (PendingConstruction && State && (PendingConstruction->CampaignId != Save->GetCampaignId()
        || State->CampConstructionPurchaseReceipts.ContainsByPredicate([this](const auto& Receipt)
            { return Receipt.HasSameIntent(*PendingConstruction); })))
    {
        PendingConstruction.Reset();
    }
    if (auto* Table = ExpeditionTable.Get())
    {
        Table->ApplyConstructionLevels(State ? State->CampBuildings : FGirlSaviorCampBuildingLevels{});
    }
}

void AGirlSaviorCampPlayerController::OpenBuildingsPage()
{
    if (Page != EGirlSaviorCampPage::Missions || !TableWidget || TableWidget.Get() != ModalWidget.Get()
        || IsLaunchInProgress() || bConfirmingConstruction)
    {
        return;
    }
    RefreshCampConstructionPresentation();
    if (PendingConstruction)
    {
        SelectedBuilding = PendingConstruction->Building;
    }
    Page = EGirlSaviorCampPage::Buildings;
    RefreshBuildings();
    TableWidget->FocusBuilding(SelectedBuilding);
}

void AGirlSaviorCampPlayerController::OpenMissionsPage()
{
    if (Page != EGirlSaviorCampPage::Buildings || !TableWidget || bConfirmingConstruction)
    {
        return;
    }
    PresentedConstruction.Reset();
    Page = EGirlSaviorCampPage::Missions;
    RefreshPreparation();
    TableWidget->FocusMissionSelection();
}

void AGirlSaviorCampPlayerController::SelectCampBuilding(EGirlSaviorCampBuilding Building)
{
    if (Page == EGirlSaviorCampPage::Buildings && !bConfirmingConstruction
        && GirlSavior::CampConstruction::FindCampConstructionOffer(Building))
    {
        SelectedBuilding = Building;
        RefreshBuildings();
        TableWidget->FocusBuilding(Building);
    }
}

void AGirlSaviorCampPlayerController::RefreshBuildings(const FText& Status)
{
    if (Page != EGirlSaviorCampPage::Buildings || !TableWidget || TableWidget.Get() != ModalWidget.Get())
    {
        return;
    }
    PresentedConstruction.Reset();
    const auto* Catalog = ActiveCatalog.Get();
    const auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    FGirlSaviorCampConstructionOfferView TableView;
    FGirlSaviorCampConstructionOfferView ShelterView;
    FText Feedback = Status;
    const bool bSameCampaign = State && TableVisitCampaignId == Save->GetCampaignId();
    if (bSameCampaign && Catalog)
    {
        using namespace GirlSavior::CampConstruction;
        TableView = EvaluateCampConstructionOffer(*State, *Catalog, EGirlSaviorCampBuilding::ExpeditionTable);
        ShelterView = EvaluateCampConstructionOffer(*State, *Catalog, EGirlSaviorCampBuilding::LivingShelter);
    }
    const auto& Selected = SelectedBuilding == EGirlSaviorCampBuilding::ExpeditionTable ? TableView : ShelterView;
    ConstructionNextAction = Selected.NextAction;
    bool bRetry = false;
    const auto* Table = ExpeditionTable.Get();
    if (!bSameCampaign)
    {
        Feedback = LOCTEXT("CampaignChanged", "Откройте стол заново после загрузки кампании.");
    }
    else if (!Table || Table->GetWorld() != GetWorld() || Table->GetCatalog() != Catalog || !Table->HasConstructionPresentation())
    {
        Feedback = LOCTEXT("SiteMissing", "Место строительства в лагере недоступно.");
    }
    else if (State->GetActiveExpeditionCheckpoint() || State->PendingExpeditionResultRunId.IsValid()
        || State->ResumeDestination != EGirlSaviorResumeDestination::Camp)
    {
        Feedback = LOCTEXT("ReturnToCamp", "Завершите вылазку и закройте её итоги.");
    }
    else if (PendingConstruction)
    {
        bRetry = PendingConstruction->Building == SelectedBuilding;
        if (bRetry)
        {
            PresentedConstruction = PendingConstruction;
        }
        if (Feedback.IsEmpty())
        {
            Feedback = bRetry ? LOCTEXT("Pending", "Покупка ожидает проверки.")
                : LOCTEXT("OtherPending", "Выберите предыдущую постройку и повторите проверку.");
        }
    }
    else if (Save->HasUncertainWrite() || PendingWeaponLoadout || PendingPurchase)
    {
        Feedback = LOCTEXT("OtherWrite", "Сначала проверьте предыдущую покупку или сохранение набора оружия.");
    }
    else if (Selected.State == EGirlSaviorCampConstructionOfferState::Available)
    {
        auto& Quote = PresentedConstruction.Emplace();
        Quote.CampaignId = TableVisitCampaignId;
        Quote.Building = SelectedBuilding;
        Quote.ExpectedCurrentLevel = Selected.CurrentLevel;
        Quote.TargetLevel = Selected.TargetLevel;
        for (const auto& Line : Selected.Materials)
        {
            Quote.ShownCost.Add(Line.Cost);
        }
    }
    TableWidget->ShowBuildings(SelectedBuilding, TableView, ShelterView, Feedback,
        PresentedConstruction.IsSet() && !bConfirmingConstruction, bRetry);
}

void AGirlSaviorCampPlayerController::ConfirmCampConstructionPurchase()
{
    auto* Save = GetCampaignSave();
    const auto* Catalog = ActiveCatalog.Get();
    if (Page != EGirlSaviorCampPage::Buildings || !PresentedConstruction || bConfirmingConstruction
        || !TableWidget || TableWidget.Get() != ModalWidget.Get() || !Save || !Catalog)
    {
        return;
    }
    const auto* Table = ExpeditionTable.Get();
    if (!Table || !GetWorld() || GetWorld()->bIsTearingDown || Table->GetWorld() != GetWorld()
        || Table->GetCatalog() != Catalog || !Table->HasConstructionPresentation()
        || TableVisitCampaignId != Save->GetCampaignId()
        || (!PendingConstruction && (Save->HasUncertainWrite() || PendingWeaponLoadout || PendingPurchase)))
    {
        RefreshBuildings();
        return;
    }
    FText Feedback;
    {
        TGuardValue<bool> InFlight(bConfirmingConstruction, true);
        if (!PendingConstruction)
        {
            PendingConstruction = PresentedConstruction;
            PendingConstruction->OperationId = FGuid::NewGuid();
        }
        RefreshBuildings(LOCTEXT("Verifying", "Проверяем покупку…"));
        const auto Result = Save->TryCommitCampConstructionPurchase(*Catalog, *PendingConstruction, Feedback);
        if (Result == EGirlSaviorCampaignCommitResult::Applied)
        {
            Feedback = LOCTEXT("Purchased", "Постройка завершена.");
        }
        if (Result != EGirlSaviorCampaignCommitResult::FailedUnchanged && Result != EGirlSaviorCampaignCommitResult::Uncertain)
        {
            PendingConstruction.Reset();
        }
        RefreshCampConstructionPresentation();
    }
    RefreshBuildings(Feedback);
    TableWidget->FocusBuilding(SelectedBuilding);
}

void AGirlSaviorCampPlayerController::FollowConstructionNextAction()
{
    if (Page != EGirlSaviorCampPage::Buildings || bConfirmingConstruction || !ActiveCatalog.IsValid())
    {
        return;
    }
    using EAction = EGirlSaviorCampConstructionNextAction;
    const auto Action = ConstructionNextAction;
    if (Action == EAction::None)
    {
        return;
    }
    if (Action == EAction::VisitLivingShelter)
    {
        RequestBack();
        return;
    }
    OpenMissionsPage();
    if (Action == EAction::Expeditions)
    {
        return;
    }
    const auto WantedMode = Action == EAction::Rescue ? EGirlSaviorExpeditionMode::HeroineRescue
        : EGirlSaviorExpeditionMode::ResourceGathering;
    FText Error;
    const auto* Save = GetCampaignSave();
    const auto Missions = IsSeamlessWorld()
        ? GirlSavior::CampPaths::Missions(*ActiveCatalog.Get(), Save ? Save->GetCommittedCampaignState() : nullptr)
        : ActiveCatalog->GetListedMissionIds();
    for (const FName MissionId : Missions)
    {
        FGirlSaviorExpeditionSpec Spec;
        if (ActiveCatalog->ResolveExpedition(MissionId, Spec, Error) && (Spec.Mode == WantedMode
                || (IsSeamlessWorld() && Action == EAction::ResourceGathering && Spec.Mode == EGirlSaviorExpeditionMode::WeaponSearch))
            && (Action != EAction::Rescue || SelectedBuilding != EGirlSaviorCampBuilding::ExpeditionTable
                || Spec.RescuedHeroineId == TEXT("Liora")))
        {
            TrySelectExpeditionMission(MissionId, Error);
            TableWidget->FocusMissionSelection();
            return;
        }
    }
}

#undef LOCTEXT_NAMESPACE
