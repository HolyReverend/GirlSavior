#include "Camp/GirlSaviorCampUpgradeWidget.h"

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
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampUpgrade"

TSharedRef<SWidget> UGirlSaviorCampUpgradeWidget::RebuildWidget()
{
    using namespace GirlSavior::CampUI;
    SetIsFocusable(true);
    if (!WidgetTree || WidgetTree->RootWidget)
    {
        return Super::RebuildWidget();
    }

    auto& Tree = *WidgetTree;
    UVerticalBox* Page = nullptr;
    MountModal(Tree, MakePage(Tree, 540.f, Page));
    StationLabel = Text(Tree, {}, 16, Accent, true, 530.f, TEXT("UpgradeStation"));
    Page->AddChildToVerticalBox(StationLabel);
    AttributeLabel = Text(Tree, {}, 27, Ink, true, 530.f, TEXT("UpgradeAttribute"));
    Page->AddChildToVerticalBox(AttributeLabel);
    ExperienceLabel = Text(Tree, {}, 16, Ink, false, 530.f, TEXT("UpgradeExperience"));
    Page->AddChildToVerticalBox(ExperienceLabel)->SetPadding(FMargin(0.f, 4.f, 0.f, 14.f));

    auto* Plate = Border(Tree, FMargin(16.f, 12.f), Field);
    Page->AddChildToVerticalBox(Plate);
    auto* Offer = Tree.ConstructWidget<UVerticalBox>();
    Plate->SetContent(Offer);
    EffectLabel = Text(Tree, {}, 20, Ink, true, 502.f, TEXT("UpgradeEffect"));
    Offer->AddChildToVerticalBox(EffectLabel);
    RequirementLabel = Text(Tree, {}, 15, Ink, false, 502.f, TEXT("UpgradeRequirement"));
    Offer->AddChildToVerticalBox(RequirementLabel)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
    MaterialList = Tree.ConstructWidget<UVerticalBox>();
    Offer->AddChildToVerticalBox(MaterialList)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
    StatusLabel = Text(Tree, {}, 16, Accent, true, 530.f, TEXT("UpgradeStatus"));
    Page->AddChildToVerticalBox(StatusLabel)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
    BackButton = ActionButton(Tree, TEXT("UpgradeBack"), LOCTEXT("Back", "В лагерь"));
    PurchaseButton = ActionButton(Tree, TEXT("UpgradePurchase"), {}, true, &ActionLabel);
    BackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestBack);
    PurchaseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestPurchase);
    AddActions(Tree, *Page, BackButton, PurchaseButton);
    return Super::RebuildWidget();
}

void UGirlSaviorCampUpgradeWidget::Refresh(const FGirlSaviorCampUpgradeView& View)
{
    using namespace GirlSavior::CampUI;
    if (!PurchaseButton)
    {
        return;
    }
    StationLabel->SetText(View.Station);
    AttributeLabel->SetText(View.Attribute);
    ExperienceLabel->SetText(View.Experience);
    EffectLabel->SetText(View.Effect);
    RequirementLabel->SetText(View.Requirement);
    StatusLabel->SetText(View.Status);
    StatusLabel->SetVisibility(View.Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    ActionLabel->SetText(View.Action);
    PurchaseButton->SetIsEnabled(View.bCanPurchase);
    MaterialList->ClearChildren();
    for (const auto& Material : View.Materials)
    {
        auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
        MaterialList->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 3.f));
        AddImage(*WidgetTree, *Row, 32.f)->SetBrushFromTexture(Material.Icon);
        auto* NameSlot = Row->AddChildToHorizontalBox(Text(*WidgetTree, Material.Name, 15, Ink, false, 260.f));
        NameSlot->SetPadding(FMargin(8.f, 0.f));
        NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        NameSlot->SetVerticalAlignment(VAlign_Center);
        const FText Counts = FText::Format(LOCTEXT("MaterialCounts", "Нужно {0} · есть {1}"),
            FText::AsNumber(Material.Required), FText::AsNumber(Material.Stock));
        Row->AddChildToHorizontalBox(Text(*WidgetTree, Counts, 15, Ink, true, 185.f))->SetVerticalAlignment(VAlign_Center);
    }
}

void UGirlSaviorCampUpgradeWidget::FocusAvailableAction()
{
    if (GetOwningPlayer() && PurchaseButton && BackButton)
    {
        (PurchaseButton->GetIsEnabled() ? PurchaseButton : BackButton)->SetUserFocus(GetOwningPlayer());
    }
}

void UGirlSaviorCampUpgradeWidget::RequestPurchase()
{
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->ConfirmProgressionPurchase();
    }
}

#undef LOCTEXT_NAMESPACE
