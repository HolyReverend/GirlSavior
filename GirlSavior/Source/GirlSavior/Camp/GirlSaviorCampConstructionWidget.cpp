#include "Camp/GirlSaviorCampWidgets.h"

#include "Blueprint/WidgetTree.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampBuildingsWidget"

namespace
{
using EBuilding = EGirlSaviorCampBuilding;
using EOfferState = EGirlSaviorCampConstructionOfferState;
using EAction = EGirlSaviorCampConstructionNextAction;

FText BuildingName(EBuilding Building)
{
    return Building == EBuilding::ExpeditionTable ? LOCTEXT("Table", "Стол экспедиций") : LOCTEXT("Shelter", "Жилой навес");
}

FText OfferStateText(EBuilding Building, const FGirlSaviorCampConstructionOfferView& View)
{
    switch (View.State)
    {
    case EOfferState::Built: return LOCTEXT("Built", "Построено");
    case EOfferState::Available: return LOCTEXT("Ready", "Можно построить");
    case EOfferState::Unaffordable: return LOCTEXT("Short", "Не хватает материалов");
    case EOfferState::RescueRequired: return Building == EBuilding::ExpeditionTable
        ? LOCTEXT("RescueLiora", "Спасите Лиору") : LOCTEXT("RescueHeroine", "Спасите героиню");
    default: return LOCTEXT("Unavailable", "Недоступно");
    }
}

FText NextActionLabel(EAction Action)
{
    switch (Action)
    {
    case EAction::Rescue: return LOCTEXT("RescueMission", "К вылазке спасения");
    case EAction::ResourceGathering: return LOCTEXT("GatheringMission", "К пути за оружием и ресурсами");
    case EAction::Expeditions: return LOCTEXT("Expeditions", "Выбрать вылазку");
    case EAction::VisitLivingShelter: return LOCTEXT("Visit", "Осмотреть навес в лагере");
    default: return FText::GetEmpty();
    }
}

UBorder* WithFocusOutline(UWidgetTree& Tree, UButton& Button)
{
    using namespace GirlSavior::CampUI;
    auto* Outline = Border(Tree, FMargin(2.f), FLinearColor::Transparent);
    Outline->SetContent(&Button);
    Button.OnReceivedFocus.BindWeakLambda(Outline, [Outline] { Outline->SetBrushColor(Ink); });
    Button.OnLostFocus.BindWeakLambda(Outline, [Outline] { Outline->SetBrushColor(FLinearColor::Transparent); });
    return Outline;
}

AGirlSaviorCampPlayerController* ActiveController(const UUserWidget& Widget)
{
    auto* Controller = Widget.GetOwningPlayer<AGirlSaviorCampPlayerController>();
    return Controller && Controller->GetModalWidget() == &Widget ? Controller : nullptr;
}
}

void UGirlSaviorCampPreparationWidget::AddTableTabs(UWidgetTree& Tree, UVerticalBox& Column, bool bBuildings)
{
    using namespace GirlSavior::CampUI;
    auto* Header = Tree.ConstructWidget<UHorizontalBox>();
    Column.AddChildToVerticalBox(Header);
    auto* Title = Header->AddChildToHorizontalBox(Text(Tree, LOCTEXT("TableTitle", "Стол экспедиций"), 27, Ink, true));
    Title->SetPadding(FMargin(0.f, 0.f, 22.f, 0.f));
    Title->SetVerticalAlignment(VAlign_Center);
    const auto Missions = LOCTEXT("MissionsTab", "Вылазки");
    const auto Buildings = LOCTEXT("BuildingsTab", "Постройки");
    auto AddTab = [&](FName Name, const FText& Label, bool bActive, bool bMissionAction)
    {
        if (bActive)
        {
            auto* ActiveTab = Border(Tree, FMargin(14.f, 8.f), Selected);
            ActiveTab->SetContent(Text(Tree, Label, 15, Accent, true));
            Header->AddChildToHorizontalBox(ActiveTab)->SetPadding(FMargin(0.f, 0.f, 5.f, 0.f));
            return;
        }
        auto* Tab = ActionButton(Tree, Name, Label);
        if (bMissionAction)
        {
            Tab->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestMissions);
        }
        else
        {
            Tab->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestBuildings);
        }
        Header->AddChildToHorizontalBox(WithFocusOutline(Tree, *Tab))->SetPadding(FMargin(0.f, 0.f, 5.f, 0.f));
    };
    AddTab(TEXT("MissionsTabButton"), Missions, !bBuildings, true);
    AddTab(TEXT("BuildingsTabButton"), Buildings, bBuildings, false);
}

void UGirlSaviorCampPreparationWidget::BuildConstructionPage(UWidgetTree& Tree)
{
    using namespace GirlSavior::CampUI;
    UVerticalBox* Page = nullptr;
    PageSwitcher->AddChild(MakePage(Tree, 940.f, Page));
    AddTableTabs(Tree, *Page, true);
    auto* Body = Tree.ConstructWidget<UHorizontalBox>();
    Page->AddChildToVerticalBox(Body)->SetPadding(FMargin(0.f, 18.f, 0.f, 16.f));
    auto* Offers = Tree.ConstructWidget<UVerticalBox>();
    Body->AddChildToHorizontalBox(Offers)->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
    auto MakeOffer = [&](FName ButtonName, FName LabelName, TObjectPtr<UTextBlock>& Label)
    {
        auto* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), ButtonName);
        auto* Inset = Border(Tree, FMargin(14.f, 13.f), FLinearColor::Transparent);
        Label = Text(Tree, FText::GetEmpty(), 17, Ink, true, 222.f, LabelName);
        Inset->SetContent(Label);
        Button->SetContent(Inset);
        Offers->AddChildToVerticalBox(WithFocusOutline(Tree, *Button))->SetPadding(FMargin(0.f, 0.f, 0.f, 7.f));
        return Button;
    };
    ExpeditionTableOfferButton = MakeOffer(TEXT("ExpeditionTableOfferButton"), TEXT("ExpeditionTableOfferLabel"), ExpeditionTableOfferLabel);
    LivingShelterOfferButton = MakeOffer(TEXT("LivingShelterOfferButton"), TEXT("LivingShelterOfferLabel"), LivingShelterOfferLabel);
    ExpeditionTableOfferButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectTableOffer);
    LivingShelterOfferButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectShelterOffer);

    auto* DetailPanel = Border(Tree, FMargin(18.f, 14.f), Field);
    Body->AddChildToHorizontalBox(DetailPanel)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* Details = Tree.ConstructWidget<UVerticalBox>();
    DetailPanel->SetContent(Details);
    ConstructionDetails = Text(Tree, FText::GetEmpty(), 18, Ink, true, 555.f, TEXT("ConstructionDetails"));
    Details->AddChildToVerticalBox(ConstructionDetails);
    ConstructionMaterialIcons.Reset();
    ConstructionMaterialLabels.Reset();
    auto* ConstructionMaterials = Tree.ConstructWidget<UVerticalBox>();
    Details->AddChildToVerticalBox(ConstructionMaterials)->SetPadding(FMargin(0.f, 9.f, 0.f, 0.f));
    for (int32 Index = 0; Index < 2; ++Index)
    {
        auto* Row = Tree.ConstructWidget<UHorizontalBox>();
        ConstructionMaterials->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 4.f));
        ConstructionMaterialIcons.Add(AddImage(Tree, *Row, 26.f));
        auto* Label = Text(Tree, FText::GetEmpty(), 15, Ink, false, 505.f,
            FName(*FString::Printf(TEXT("ConstructionMaterial%d"), Index)));
        ConstructionMaterialLabels.Add(Label);
        auto* LabelSlot = Row->AddChildToHorizontalBox(Label);
        LabelSlot->SetPadding(FMargin(7.f, 0.f, 0.f, 0.f));
        LabelSlot->SetVerticalAlignment(VAlign_Center);
    }
    ConstructionStatus = Text(Tree, FText::GetEmpty(), 16, Accent, true, 565.f, TEXT("ConstructionStatus"));
    Details->AddChildToVerticalBox(ConstructionStatus)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

    auto* Actions = Tree.ConstructWidget<UHorizontalBox>();
    Page->AddChildToVerticalBox(Actions);
    auto* Back = ActionButton(Tree, TEXT("BuildingsBackButton"), LOCTEXT("Back", "Назад"));
    Back->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestBack);
    Actions->AddChildToHorizontalBox(WithFocusOutline(Tree, *Back));
    Actions->AddChildToHorizontalBox(Tree.ConstructWidget<UHorizontalBox>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    ConstructionNextActionButton = ActionButton(Tree, TEXT("ConstructionNextActionButton"), FText::GetEmpty(), false, &ConstructionActionLabel);
    ConstructionNextActionButton->OnClicked.AddUniqueDynamic(this, &ThisClass::FollowConstructionAction);
    Actions->AddChildToHorizontalBox(WithFocusOutline(Tree, *ConstructionNextActionButton))->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
    ConfirmConstructionButton = ActionButton(Tree, TEXT("ConfirmConstructionButton"), FText::GetEmpty(), true, &ConfirmConstructionLabel);
    ConfirmConstructionButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ConfirmConstruction);
    Actions->AddChildToHorizontalBox(WithFocusOutline(Tree, *ConfirmConstructionButton));
}

void UGirlSaviorCampPreparationWidget::ShowBuildings(EBuilding SelectedBuilding,
    const FGirlSaviorCampConstructionOfferView& Table, const FGirlSaviorCampConstructionOfferView& Shelter,
    const FText& Status, bool bCanConfirm, bool bRetry)
{
    using namespace GirlSavior::CampUI;
    if (!PageSwitcher || !ConfirmConstructionButton)
    {
        return;
    }
    PageSwitcher->SetActiveWidgetIndex(3);
    auto SetCard = [&](UButton& Button, UTextBlock& Label, EBuilding Id, const FGirlSaviorCampConstructionOfferView& View)
    {
        const auto Name = BuildingName(Id);
        const auto Title = SelectedBuilding == Id ? FText::Format(LOCTEXT("SelectedCard", "✓ {0}"), Name) : Name;
        Label.SetText(FText::Format(LOCTEXT("Card", "{0}\nУровень {1}\n{2}"), Title, View.CurrentLevel, OfferStateText(Id, View)));
        StyleButton(Button, SelectedBuilding == Id ? Selected : Field);
    };
    SetCard(*ExpeditionTableOfferButton, *ExpeditionTableOfferLabel, EBuilding::ExpeditionTable, Table);
    SetCard(*LivingShelterOfferButton, *LivingShelterOfferLabel, EBuilding::LivingShelter, Shelter);
    const bool bTable = SelectedBuilding == EBuilding::ExpeditionTable;
    const auto& View = bTable ? Table : Shelter;
    const auto Levels = View.State == EOfferState::Built
        ? FText::Format(LOCTEXT("OwnedLevel", "Уровень {0} приобретён"), View.CurrentLevel)
        : FText::Format(LOCTEXT("Transition", "Уровень {0} → {1}"), View.CurrentLevel, View.TargetLevel);
    const FText Effect = bTable ? LOCTEXT("TableEffect", "Стол II готов к вылазкам «Разведка».")
        : LOCTEXT("ShelterEffect", "У героинь появится место для личных сцен в лагере.");
    ConstructionDetails->SetText(FText::Format(LOCTEXT("Details", "{0}  ·  {1}\n{2}"), BuildingName(SelectedBuilding), Levels, Effect));
    for (int32 Index = 0; Index < ConstructionMaterialLabels.Num(); ++Index)
    {
        auto* Label = ConstructionMaterialLabels[Index].Get();
        const bool bVisible = View.Materials.IsValidIndex(Index);
        Label->GetParent()->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (!bVisible)
        {
            continue;
        }
        const auto& Material = View.Materials[Index];
        const auto Balance = Material.Missing > 0
            ? FText::Format(LOCTEXT("Missing", "Не хватает {0}"), Material.Missing)
            : FText::Format(LOCTEXT("Remaining", "Останется {0}"), Material.RemainingAfterPurchase.Get(0));
        Label->SetText(FText::Format(LOCTEXT("Material", "{0} · Цена {1} · На складе {2} · {3}"),
            Material.DisplayName, Material.Cost.Count, Material.Stock, Balance));
        Label->SetColorAndOpacity(Material.Missing > 0 ? Accent : Ink);
        auto* Icon = ConstructionMaterialIcons[Index].Get();
        Icon->SetBrushFromTexture(Material.Icon.Get());
        Icon->SetVisibility(Material.Icon.IsValid() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    const auto Message = Status.IsEmpty() ? View.UnavailableReason : Status;
    ConstructionStatus->SetText(Message);
    ConstructionStatus->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    ConfirmConstructionLabel->SetText(bRetry ? LOCTEXT("Retry", "Повторить проверку") : LOCTEXT("Confirm", "Подтвердить постройку"));
    ConfirmConstructionButton->SetIsEnabled(bCanConfirm);
    ConfirmConstructionButton->SetVisibility(View.State == EOfferState::Built && !bRetry ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    ConstructionActionLabel->SetText(NextActionLabel(View.NextAction));
    ConstructionNextActionButton->SetVisibility(View.NextAction == EAction::None ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
}

void UGirlSaviorCampPreparationWidget::FocusBuilding(EBuilding Building)
{
    auto* Button = Building == EBuilding::ExpeditionTable ? ExpeditionTableOfferButton.Get() : LivingShelterOfferButton.Get();
    if (Button && GetOwningPlayer())
    {
        Button->SetUserFocus(GetOwningPlayer());
    }
}

void UGirlSaviorCampPreparationWidget::RequestBuildings()
{
    if (auto* Camp = ActiveController(*this)) Camp->OpenBuildingsPage();
}

void UGirlSaviorCampPreparationWidget::RequestMissions()
{
    if (auto* Camp = ActiveController(*this)) Camp->OpenMissionsPage();
}

void UGirlSaviorCampPreparationWidget::SelectTableOffer()
{
    if (auto* Camp = ActiveController(*this)) Camp->SelectCampBuilding(EBuilding::ExpeditionTable);
}

void UGirlSaviorCampPreparationWidget::SelectShelterOffer()
{
    if (auto* Camp = ActiveController(*this)) Camp->SelectCampBuilding(EBuilding::LivingShelter);
}

void UGirlSaviorCampPreparationWidget::ConfirmConstruction()
{
    if (auto* Camp = ActiveController(*this)) Camp->ConfirmCampConstructionPurchase();
}

void UGirlSaviorCampPreparationWidget::FollowConstructionAction()
{
    if (auto* Camp = ActiveController(*this)) Camp->FollowConstructionNextAction();
}

#undef LOCTEXT_NAMESPACE
