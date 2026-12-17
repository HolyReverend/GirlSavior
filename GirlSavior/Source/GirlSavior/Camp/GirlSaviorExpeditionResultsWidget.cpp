#include "Camp/GirlSaviorExpeditionResultsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Core/UI/GirlSaviorUserSettingsWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Brushes/SlateColorBrush.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Encounters/GirlSaviorExpeditionExperienceWidget.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/GridPanel.h"
#include "Components/GridSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SafeZone.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Progression/GirlSaviorProgressionItems.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Styling/CoreStyle.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "Widgets/SWidget.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionResults"

namespace GirlSavior::ResultUI
{
const FLinearColor Surface(0.025f, 0.018f, 0.014f);
const FLinearColor Line(0.15f, 0.095f, 0.05f);
const FLinearColor Ink(0.94f, 0.88f, 0.77f);
const FLinearColor Muted(0.70f, 0.62f, 0.52f);
const FLinearColor Amber(1.f, 0.68f, 0.32f);
const FLinearColor Kept(0.65f, 0.82f, 0.48f);
const FLinearColor Lost(0.98f, 0.52f, 0.42f);

const FText& DeliveredLabel()
{
    static const FText Text = LOCTEXT("Delivered", "Доставлено");
    return Text;
}

FText ReturnLabel()
{
    return LOCTEXT("ReturnToCamp", "В лагерь");
}

FText ResourceHeading(int32 Column)
{
    switch (Column)
    {
    case 0: return LOCTEXT("Resource", "Ресурс");
    case 1: return LOCTEXT("Original", "Было в сумке");
    case 2: return LOCTEXT("Awarded", "Вынесено");
    default: return LOCTEXT("Lost", "Потеряно");
    }
}

const FText& RegionUnlockDisposition()
{
    static const FText Disposition = LOCTEXT("RegionUnlock", "Вылазки доступны у стола экспедиций");
    return Disposition;
}

FText Number(int64 Count)
{
    FNumberFormattingOptions Options;
    Options.SetMaximumFractionalDigits(0);
    return FText::AsNumber(Count, &Options);
}

FSlateChildSize Fill(float Weight = 1.f)
{
    FSlateChildSize Size(ESlateSizeRule::Fill);
    Size.Value = Weight;
    return Size;
}

UTextBlock* MakeText(UWidgetTree& Tree, const FText& Text = FText::GetEmpty(), int32 Size = 20,
    FLinearColor Color = Ink, FName Name = NAME_None)
{
    auto* Widget = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
    Widget->SetText(Text);
    Widget->SetFont(FCoreStyle::GetDefaultFontStyle(Size >= 25 ? "Bold" : "Regular", Size));
    Widget->SetColorAndOpacity(Color);
    return Widget;
}

UBorder* MakeBorder(UWidgetTree& Tree, FLinearColor Color, const FMargin& Padding = FMargin())
{
    auto* Border = Tree.ConstructWidget<UBorder>();
    Border->SetBrush(*FCoreStyle::Get().GetBrush("WhiteBrush"));
    Border->SetBrushColor(Color);
    Border->SetPadding(Padding);
    return Border;
}

void AddSeparator(UWidgetTree& Tree, UVerticalBox& Parent)
{
    auto* Height = Tree.ConstructWidget<USizeBox>();
    Height->SetHeightOverride(1.f);
    Height->SetContent(MakeBorder(Tree, Line));
    Parent.AddChildToVerticalBox(Height)->SetPadding(FMargin(0.f, 7.f));
}

void MountPanel(UWidgetTree& Tree, UWidget& Panel, const FMargin& Margin)
{
    auto* Overlay = Tree.ConstructWidget<UOverlay>();
    Tree.RootWidget = Overlay;
    auto* Backdrop = Overlay->AddChildToOverlay(MakeBorder(Tree, FLinearColor(0.f, 0.f, 0.f, 0.73f)));
    Backdrop->SetHorizontalAlignment(HAlign_Fill);
    Backdrop->SetVerticalAlignment(VAlign_Fill);

    auto* SafeZone = Tree.ConstructWidget<USafeZone>();
    SafeZone->SetContent(&Panel);
    auto* Slot = Overlay->AddChildToOverlay(SafeZone);
    Slot->SetHorizontalAlignment(HAlign_Center);
    Slot->SetVerticalAlignment(VAlign_Center);
    Slot->SetPadding(Margin);
}

UButton* MakeAction(UWidgetTree& Tree, UTextBlock& Label, FName Name, bool bPrimary)
{
    auto* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), Name);
    const FLinearColor Base = bPrimary ? FLinearColor(0.46f, 0.22f, 0.055f) : Surface;
    FButtonStyle Style;
    Style.SetNormal(FSlateColorBrush(Base));
    Style.SetHovered(FSlateColorBrush(Base * FLinearColor(1.35f, 1.35f, 1.35f)));
    Style.SetPressed(FSlateColorBrush(Base * FLinearColor(0.75f, 0.75f, 0.75f)));
    Style.SetDisabled(FSlateColorBrush(Line));
    Button->SetStyle(Style);
    Button->SetPressMethod(EButtonPressMethod::DownAndUp);
    Button->SetClickMethod(EButtonClickMethod::DownAndUp);
    auto* Size = Tree.ConstructWidget<USizeBox>();
    Size->SetMinDesiredHeight(48.f);
    Size->SetMinDesiredWidth(155.f);
    auto* Inset = MakeBorder(Tree, FLinearColor::Transparent, FMargin(14.f, 6.f));
    Inset->SetVerticalAlignment(VAlign_Center);
    Inset->SetHorizontalAlignment(HAlign_Center);
    Inset->SetContent(&Label);
    Size->SetContent(Inset);
    Button->SetContent(Size);
    return Button;
}

void ApplyText(UTextBlock* Widget, const FText& Text)
{
    if (Widget)
    {
        Widget->SetText(Text);
        Widget->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
    }
}

const FGirlSaviorWeaponRow* FindWeapon(const UGirlSaviorCampDefinition& Camp, FName Id)
{
    return Camp.WeaponTable && !Id.IsNone()
        ? Camp.WeaponTable->FindRow<FGirlSaviorWeaponRow>(Id, TEXT("Expedition results"), false) : nullptr;
}

bool IsActivationKey(const FKey& Key)
{
    return Key == EKeys::Enter || Key == EKeys::SpaceBar;
}
}

namespace ResultUI = GirlSavior::ResultUI;

FGirlSaviorExpeditionResultView MakeExpeditionResultView(const FGirlSaviorExpeditionReceipt& Receipt,
    const UGirlSaviorCampDefinition& Camp)
{
    check(Receipt.bHasFullReport);
    const auto& Report = Receipt.Report;
    const auto& Request = Report.Request;
    FGirlSaviorExpeditionResultView View;

    switch (Request.Ending)
    {
    case EGirlSaviorExpeditionEnding::FinalExit:
        View.OutcomeTitle = LOCTEXT("FinalExit", "Успешное возвращение");
        break;
    case EGirlSaviorExpeditionEnding::EarlyExit:
        View.OutcomeTitle = Request.Objective.bCompleted
            ? LOCTEXT("FinalExit", "Успешное возвращение") : LOCTEXT("EarlyExit", "Досрочный выход");
        break;
    case EGirlSaviorExpeditionEnding::Defeated:
        View.OutcomeTitle = LOCTEXT("Defeated", "Герой погиб");
        View.DeathCause = Request.DeathCause;
        break;
    }
    if (Request.Experience.bHasExperience)
    {
        auto& Experience = View.Experience.Emplace();
        Experience.Heading = Request.Ending == EGirlSaviorExpeditionEnding::Defeated
            ? LOCTEXT("SavedExperience", "Сохранённый опыт") : LOCTEXT("RunExperience", "Опыт за вылазку");
        Experience.Enemies = Report.PriorEnemyExperience + Request.Experience.EarnedExperience.EnemyExperience;
        Experience.Objective = Request.Experience.EarnedExperience.ObjectiveExperience;
        Experience.Total = Experience.Enemies + Experience.Objective;
        const auto& Before = Report.LevelBefore;
        const auto& After = Report.LevelAfter;
        Experience.LevelStatus = Before.Level == After.Level
            ? FText::Format(LOCTEXT("Level", "Уровень {0}"), ResultUI::Number(After.Level))
            : FText::Format(LOCTEXT("LevelChange", "Уровень {0} → {1}"), ResultUI::Number(Before.Level), ResultUI::Number(After.Level));
        if (After.bIsMaxLevel)
        {
            Experience.ProgressStatus = LOCTEXT("MaxLevel", "Максимальный уровень");
        }
        else if (After.ExperienceForNextLevel > 0)
        {
            Experience.Progress = static_cast<float>(double(After.ExperienceIntoLevel) / After.ExperienceForNextLevel);
            Experience.ProgressStatus = FText::Format(LOCTEXT("LevelProgress", "Прогресс уровня {0} / {1}"),
                ResultUI::Number(After.ExperienceIntoLevel), ResultUI::Number(After.ExperienceForNextLevel));
        }
        Experience.RankHint = FormatGirlSaviorRankUnlockHint(Request.Experience.Rules.GetLastUnlockedRank(Before.Level, After.Level));
    }
    View.MissionName = Request.MissionName;
    switch (Request.RunType)
    {
    case EGirlSaviorExpeditionResultRunType::Weapon:
        View.MissionType = LOCTEXT("WeaponSearchType", "Поиск оружия");
        break;
    case EGirlSaviorExpeditionResultRunType::ResourceReplay:
    case EGirlSaviorExpeditionResultRunType::ResourceGathering:
        View.MissionType = LOCTEXT("ResourceReplayType", "Сбор ресурсов");
        break;
    case EGirlSaviorExpeditionResultRunType::HeroineRescue:
        View.MissionType = LOCTEXT("RescueType", "Спасение");
        break;
    case EGirlSaviorExpeditionResultRunType::CombatClear:
        View.MissionType = LOCTEXT("CombatClearType", "Зачистка");
        break;
    case EGirlSaviorExpeditionResultRunType::Hunt:
        View.MissionType = LOCTEXT("HuntType", "Охота");
        break;
    case EGirlSaviorExpeditionResultRunType::Reconnaissance:
        View.MissionType = LOCTEXT("ReconnaissanceType", "Разведка");
        break;
    }
    if (View.MissionType.EqualTo(View.MissionName))
    {
        View.MissionType = FText::GetEmpty();
    }

    FGirlSaviorExpeditionSpec Mission;
    FText ResolveError;
    const UGirlSaviorExpeditionDefinition* Hunt = nullptr;
    if (Request.RunType == EGirlSaviorExpeditionResultRunType::Hunt)
    {
        if (IsValid(Camp.ExpeditionCatalog))
        {
            const auto* Definition = Camp.ExpeditionCatalog->FindUniqueExpedition(Request.MissionId, ResolveError);
            if (Definition && Definition->Mode == EGirlSaviorExpeditionMode::Hunt)
            {
                Hunt = Definition;
                Mission.CombatLootProfile = Hunt->CombatLootProfile.Get();
            }
        }
    }
    else
    {
        Camp.ResolveExpedition(Request.MissionId, Mission, ResolveError);
    }
    const auto* Materials = Mission.CombatLootProfile ? Mission.CombatLootProfile->MaterialTable.Get() : nullptr;
    const auto& Objective = Request.Objective;
    View.bObjectiveComplete = Objective.bCompleted;
    if (Objective.Kind == EGirlSaviorExpeditionObjectiveKind::HeroineRescue)
    {
        View.ObjectiveDescription = Objective.bCompleted
            ? LOCTEXT("HeroineInCamp", "Героиня теперь в лагере") : LOCTEXT("HeroineNotRescued", "Героиня осталась в Бездне");
        if (Objective.bCompleted)
        {
            const auto* Heroine = Camp.FindUniqueRosterHeroine(Objective.ObjectiveId);
            if (Heroine && !Heroine->DisplayName.IsEmptyOrWhitespace())
            {
                View.RescuedHeroineName = Heroine->DisplayName;
                View.RescuedHeroinePortrait = Heroine->Portrait;
            }
        }
    }
    else if (Objective.Kind == EGirlSaviorExpeditionObjectiveKind::CombatClear)
    {
        View.ObjectiveDescription = FText::Format(LOCTEXT("CombatClearCount", "Противники побеждены · {0} из {1}"),
            ResultUI::Number(Objective.CurrentCount), ResultUI::Number(Objective.TargetCount));
    }
    else if (Objective.Kind == EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches)
    {
        View.ObjectiveDescription = FText::Format(LOCTEXT("OpenedMarkedCaches", "Открыто отмеченных тайников · {0} из {1}"),
            ResultUI::Number(Objective.CurrentCount), ResultUI::Number(Objective.TargetCount));
    }
    else if (Objective.Kind == EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks)
    {
        View.ObjectiveDescription = FText::Format(LOCTEXT("SurveyLandmarkCount", "Отмечено ориентиров · {0} из {1}"),
            ResultUI::Number(Objective.CurrentCount), ResultUI::Number(Objective.TargetCount));
    }
    else if (Objective.Kind == EGirlSaviorExpeditionObjectiveKind::MarkedEliteDefeat)
    {
        const FText TargetName = Hunt && Hunt->Hunt.TargetInstanceId == Objective.ObjectiveId
            && !Hunt->Hunt.TargetDisplayName.IsEmptyOrWhitespace()
            ? Hunt->Hunt.TargetDisplayName : LOCTEXT("UnknownMarkedElite", "Отмеченная цель");
        View.ObjectiveDescription = FText::Format(LOCTEXT("HuntTargetCount", "{0} · {1} из {2}"),
            TargetName, ResultUI::Number(Objective.CurrentCount), ResultUI::Number(Objective.TargetCount));
    }
    else if (Request.RunType == EGirlSaviorExpeditionResultRunType::ResourceReplay)
    {
        View.ObjectiveDescription = LOCTEXT("ResourceReplayObjective", "Собрать материалы и вернуться в лагерь.");
    }
    else
    {
        const auto* Weapon = ResultUI::FindWeapon(Camp, Mission.RewardWeaponId);
        const FText WeaponName = Weapon ? Weapon->DisplayName : LOCTEXT("UnknownWeapon", "Оружие");
        View.ObjectiveDescription = FText::Format(Objective.bCompleted
            ? LOCTEXT("WeaponCollected", "Найдено: {0}") : LOCTEXT("WeaponNotCollected", "Не найдено: {0}"), WeaponName);
    }

    bool bAnyCredits = false;
    for (const auto& Deposit : Report.PriorDeposits)
    {
        auto& Row = View.PriorDeposits.AddDefaulted_GetRef();
        Row.Name = Deposit.DisplayName.IsEmpty() ? FText::FromName(Deposit.MaterialId) : Deposit.DisplayName;
        Row.AwardedCount = Deposit.OriginalCount;
    }
    for (int32 Index = 0; Index < Request.BagRows.Num(); ++Index)
    {
        const auto& Original = Request.BagRows[Index];
        const auto& Result = Report.RowResults[Index];
        FGirlSaviorExpeditionResultLootView Row;
        Row.Name = Original.DisplayName;
        if (!Original.MaterialId.IsNone())
        {
            if (const auto* Material = Materials
                ? Materials->FindRow<FGirlSaviorMaterialRow>(Original.MaterialId, TEXT("Expedition results"), false) : nullptr)
            {
                Row.Icon = Material->Icon;
                if (Row.Name.IsEmpty() && !Material->DisplayName.IsEmpty())
                {
                    Row.Name = Material->DisplayName;
                }
            }
            if (Row.Name.IsEmpty())
            {
                Row.Name = FText::FromName(Original.MaterialId);
            }
            Row.OriginalCount = Original.OriginalCount;
            Row.AwardedCount = Result.AwardedCount;
            Row.LostCount = Result.LostCount;
            bAnyCredits |= Row.AwardedCount > 0;
            View.Resources.Add(MoveTemp(Row));
        }
        else
        {
            const auto* Weapon = Original.Find.FindKind == EGirlSaviorRunFindKind::Weapon
                ? ResultUI::FindWeapon(Camp, Original.Find.DefinitionId) : nullptr;
            if (Weapon)
            {
                Row.Icon = Weapon->Icon;
                if (Row.Name.IsEmpty() && !Weapon->DisplayName.IsEmpty())
                {
                    Row.Name = Weapon->DisplayName;
                }
            }
            if (Row.Name.IsEmpty())
            {
                Row.Name = FText::FromName(Original.Find.DefinitionId);
            }
            Row.bLostFind = Result.bFindLost;
            Row.Disposition = Row.bLostFind ? ResultUI::ResourceHeading(3) : ResultUI::DeliveredLabel();
            if (Original.Find.FindKind == EGirlSaviorRunFindKind::RegionMap)
            {
                Row.Name = LOCTEXT("RegionMapFind", "Карта региона");
                Row.Disposition = Row.bLostFind
                    ? LOCTEXT("RegionMapLost", "Карта потеряна. Регион закрыт.")
                    : LOCTEXT("RegionMapDelivered", "Карта доставлена в лагерь.");
            }
            else if (Request.RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering
                && Request.RunId.IsValid() && Receipt.RunId == Request.RunId
                && Original.Find == GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(Request.RunId)
                && Result.bFindLost != Result.bFindDelivered)
            {
                Row.Name = LOCTEXT("RingFind", "Медное кольцо Лиоры");
                View.PersonalRequestResult = Result.bFindDelivered
                    ? LOCTEXT("RingDelivered", "Медное кольцо Лиоры доставлено на склад. Передайте его Лиоре у Стола экспедиций.")
                    : LOCTEXT("RingLost", "Медное кольцо Лиоры потеряно. При подготовке к следующему сбору ресурсов снова включите поиск кольца.");
            }
            View.Finds.Add(MoveTemp(Row));
        }
    }
    if (bAnyCredits)
    {
        View.WarehouseStatus = LOCTEXT("WarehouseCredited", "Вынесенные ресурсы доставлены на склад.");
    }
    else if (!View.Resources.IsEmpty())
    {
        View.WarehouseStatus = LOCTEXT("AllResourcesLost", "Все ресурсы из сумки потеряны.");
    }
    if (!Report.NewlyUnlockedWeaponId.IsNone())
    {
        auto& Unlock = View.Unlocks.AddDefaulted_GetRef();
        if (const auto* Weapon = ResultUI::FindWeapon(Camp, Report.NewlyUnlockedWeaponId))
        {
            Unlock.Name = Weapon->DisplayName;
            Unlock.Icon = Weapon->Icon;
        }
        else
        {
            const auto* Find = Request.BagRows.FindByPredicate([&Report](const auto& Row)
            {
                return Row.MaterialId.IsNone() && Row.Find.DefinitionId == Report.NewlyUnlockedWeaponId;
            });
            Unlock.Name = Find ? Find->DisplayName : LOCTEXT("UnknownWeapon", "Оружие");
        }
        Unlock.Disposition = LOCTEXT("WorkshopUnlock", "Доступно в мастерской");
    }
    if (!Report.NewlyUnlockedRegionId.IsNone())
    {
        const auto* Region = IsValid(Camp.ExpeditionCatalog)
            ? Camp.ExpeditionCatalog->Regions.FindByPredicate([&Report](const auto& Entry)
                { return Entry.RegionId == Report.NewlyUnlockedRegionId; }) : nullptr;
        auto& Unlock = View.Unlocks.AddDefaulted_GetRef();
        Unlock.Name = Region && !Region->DisplayName.IsEmptyOrWhitespace() ? Region->DisplayName : FText::FromName(Report.NewlyUnlockedRegionId);
        Unlock.Disposition = ResultUI::RegionUnlockDisposition();
    }
    return View;
}

void UGirlSaviorExpeditionResultLootRowWidget::SetRow(const FGirlSaviorExpeditionResultLootView& InRow, bool bIsHeader)
{
    Row = InRow;
    bHeader = bIsHeader;
#if WITH_ACCESSIBILITY
    FText RowAccessibleText;
    if (bHeader)
    {
        RowAccessibleText = LOCTEXT("HeaderAccessible", "Ресурс, было в сумке, вынесено, потеряно");
    }
    else if (!Row.Disposition.IsEmpty())
    {
        RowAccessibleText = FText::Format(LOCTEXT("FindAccessible", "{0}. {1}"), Row.Name, Row.Disposition);
    }
    else
    {
        RowAccessibleText = FText::Format(LOCTEXT("ResourceAccessible", "{0}. Было в сумке: {1}. Вынесено: {2}. Потеряно: {3}."),
            Row.Name, ResultUI::Number(Row.OriginalCount), ResultUI::Number(Row.AwardedCount), ResultUI::Number(Row.LostCount));
    }
    const TSharedRef<SWidget> SlateWidget = TakeWidget();
    SlateWidget->SetAccessibleBehavior(EAccessibleBehavior::Custom, RowAccessibleText);
    SlateWidget->SetCanChildrenBeAccessible(false);
#endif
    if (RowBody)
    {
        RenderRow();
    }
}

void UGirlSaviorExpeditionResultLootRowWidget::SetCompact(bool bInCompact)
{
    if (bCompact != bInCompact)
    {
        bCompact = bInCompact;
        if (RowBody)
        {
            RenderRow();
        }
    }
}

TSharedRef<SWidget> UGirlSaviorExpeditionResultLootRowWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        RowBody = WidgetTree->ConstructWidget<UVerticalBox>();
        WidgetTree->RootWidget = RowBody;
    }
    if (RowBody)
    {
        RenderRow();
    }
    OnRowChanged(Row, bHeader, bCompact);
    return Super::RebuildWidget();
}

void UGirlSaviorExpeditionResultLootRowWidget::RenderRow()
{
    if (!RowBody)
    {
        return;
    }

    RowBody->ClearChildren();
    auto& Tree = *WidgetTree;
    if (bCompact && bHeader)
    {
        return;
    }

    if (Row.Disposition.IdenticalTo(ResultUI::RegionUnlockDisposition()))
    {
        auto* RegionName = ResultUI::MakeText(Tree, Row.Name, 19);
        RegionName->SetAutoWrapText(true);
        RowBody->AddChildToVerticalBox(RegionName)->SetPadding(FMargin(0.f, 4.f, 0.f, 2.f));
        auto* Availability = ResultUI::MakeText(Tree, Row.Disposition, 18, ResultUI::Kept);
        Availability->SetAutoWrapText(true);
        RowBody->AddChildToVerticalBox(Availability)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
        ResultUI::AddSeparator(Tree, *RowBody);
        return;
    }

    auto* Cells = Tree.ConstructWidget<UHorizontalBox>();
    auto* NameCell = Tree.ConstructWidget<UHorizontalBox>();
    if (Row.Icon)
    {
        auto* Image = Tree.ConstructWidget<UImage>();
        Image->SetBrushFromTexture(Row.Icon);
        Image->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* IconFrame = Tree.ConstructWidget<USizeBox>();
        IconFrame->SetWidthOverride(34.f);
        IconFrame->SetHeightOverride(34.f);
        IconFrame->SetContent(Image);
        auto* IconSlot = NameCell->AddChildToHorizontalBox(IconFrame);
        IconSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
        IconSlot->SetVerticalAlignment(VAlign_Center);
    }
    auto* NameLabel = ResultUI::MakeText(Tree, bHeader ? ResultUI::ResourceHeading(0) : Row.Name,
        bHeader ? 16 : 19, bHeader ? ResultUI::Muted : ResultUI::Ink);
    NameLabel->SetWrapTextAt(bCompact ? 360.f : 185.f);
    auto* NameSlot = NameCell->AddChildToHorizontalBox(NameLabel);
    NameSlot->SetSize(ResultUI::Fill());
    NameSlot->SetVerticalAlignment(VAlign_Center);

    if (bCompact)
    {
        RowBody->AddChildToVerticalBox(NameCell)->SetPadding(FMargin(0.f, 3.f, 0.f, 4.f));
    }
    else
    {
        Cells->AddChildToHorizontalBox(NameCell)->SetSize(ResultUI::Fill(2.f));
    }

    if (!Row.Disposition.IsEmpty())
    {
        auto* Disposition = ResultUI::MakeText(Tree, Row.Disposition, 18, Row.bLostFind ? ResultUI::Lost : ResultUI::Kept);
        Disposition->SetJustification(ETextJustify::Right);
        auto* DispositionSlot = Cells->AddChildToHorizontalBox(Disposition);
        DispositionSlot->SetSize(ResultUI::Fill(3.f));
        DispositionSlot->SetHorizontalAlignment(HAlign_Right);
    }
    else
    {
        const int32 Counts[] = { Row.OriginalCount, Row.AwardedCount, Row.LostCount };
        const FLinearColor Colors[] = { ResultUI::Ink, ResultUI::Kept, Row.LostCount ? ResultUI::Lost : ResultUI::Muted };
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Counts); ++Index)
        {
            auto* Cell = Tree.ConstructWidget<UVerticalBox>();
            auto* CellFrame = Tree.ConstructWidget<USizeBox>();
            CellFrame->SetMinDesiredWidth(95.f);
            CellFrame->SetContent(Cell);
            auto* CellSlot = Cells->AddChildToHorizontalBox(CellFrame);
            CellSlot->SetSize(ResultUI::Fill());
            CellSlot->SetPadding(FMargin(5.f, 0.f));
            if (bCompact)
            {
                auto* Caption = ResultUI::MakeText(Tree, ResultUI::ResourceHeading(Index + 1), 14, ResultUI::Muted);
                Caption->SetJustification(ETextJustify::Right);
                Cell->AddChildToVerticalBox(Caption);
            }
            auto* Value = ResultUI::MakeText(Tree, bHeader ? ResultUI::ResourceHeading(Index + 1) : ResultUI::Number(Counts[Index]),
                bHeader ? 16 : 19, bHeader ? ResultUI::Muted : Colors[Index]);
            Value->SetJustification(ETextJustify::Right);
            Cell->AddChildToVerticalBox(Value);
        }
    }
    RowBody->AddChildToVerticalBox(Cells)->SetPadding(FMargin(0.f, 4.f));
    ResultUI::AddSeparator(Tree, *RowBody);
}

TSharedRef<SWidget> UGirlSaviorExpeditionResultsWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        auto& Tree = *WidgetTree;
        SetIsFocusable(true);
        PanelSize = Tree.ConstructWidget<USizeBox>();
        PanelSize->SetWidthOverride(960.f);
        PanelSize->SetHeightOverride(600.f);
        ResultUI::MountPanel(Tree, *PanelSize, FMargin(24.f));
        auto* Frame = ResultUI::MakeBorder(Tree, ResultUI::Line, FMargin(1.f));
        PanelSize->SetContent(Frame);
        auto* Panel = ResultUI::MakeBorder(Tree, ResultUI::Surface, FMargin(24.f));
        Frame->SetContent(Panel);
        auto* Content = Tree.ConstructWidget<UVerticalBox>();
        Panel->SetContent(Content);

        OutcomeTitle = ResultUI::MakeText(Tree, FText::GetEmpty(), 43, ResultUI::Amber, TEXT("OutcomeTitle"));
        DeathCause = ResultUI::MakeText(Tree, FText::GetEmpty(), 20, ResultUI::Lost, TEXT("DeathCause"));
        MissionName = ResultUI::MakeText(Tree, FText::GetEmpty(), 25, ResultUI::Ink, TEXT("MissionName"));
        MissionType = ResultUI::MakeText(Tree, FText::GetEmpty(), 18, ResultUI::Muted, TEXT("MissionType"));
        for (UTextBlock* Label : {OutcomeTitle.Get(), DeathCause.Get(), MissionName.Get(), MissionType.Get()})
        {
            Label->SetAutoWrapText(true);
        }
        Content->AddChildToVerticalBox(OutcomeTitle);
        Content->AddChildToVerticalBox(DeathCause);
        Content->AddChildToVerticalBox(MissionName)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
        Content->AddChildToVerticalBox(MissionType);
        ResultUI::AddSeparator(Tree, *Content);

        ResultsScroll = Tree.ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("ResultsScroll"));
        Content->AddChildToVerticalBox(ResultsScroll)->SetSize(ResultUI::Fill());
        Body = Tree.ConstructWidget<UGridPanel>();
        ResultsScroll->AddChild(Body);
        ObjectivePanel = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ObjectivePanel"));
        ExperiencePanel = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ExperiencePanel"));
        UnlocksPanel = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("UnlocksPanel"));
        LootPanel = Tree.ConstructWidget<UVerticalBox>();
        LootPanel->AddChildToVerticalBox(ResultUI::MakeText(Tree, LOCTEXT("LootHeading", "Добыча"), 27, ResultUI::Amber));
        ResourceRows = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ResourceRows"));
        FindRows = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("FindRows"));
        EmptyBagText = ResultUI::MakeText(Tree, LOCTEXT("EmptyBag", "Сумка пуста"), 20, ResultUI::Muted, TEXT("EmptyBagText"));
        LootPanel->AddChildToVerticalBox(ResourceRows)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
        LootPanel->AddChildToVerticalBox(FindRows);
        LootPanel->AddChildToVerticalBox(EmptyBagText);
        Body->AddChildToGrid(ObjectivePanel, 0, 0);
        Body->AddChildToGrid(LootPanel, 1, 0);
        Body->AddChildToGrid(ExperiencePanel, 2, 0);
        Body->AddChildToGrid(UnlocksPanel, 3, 0);
        ArrangeBody(true);

        ResultUI::AddSeparator(Tree, *Content);
        FooterStatus = ResultUI::MakeText(Tree, FText::GetEmpty(), 18, ResultUI::Ink, TEXT("FooterStatus"));
        FooterStatus->SetAutoWrapText(true);
        Content->AddChildToVerticalBox(FooterStatus)->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
        ReturnToCampLabel = ResultUI::MakeText(Tree, ResultUI::ReturnLabel(), 22, ResultUI::Ink, TEXT("ReturnToCampLabel"));
        ReturnToCampButton = ResultUI::MakeAction(Tree, *ReturnToCampLabel, TEXT("ReturnToCampButton"), true);
        Content->AddChildToVerticalBox(ReturnToCampButton)->SetHorizontalAlignment(HAlign_Right);
    }
    if (ResultsScroll)
    {
        ResultsScroll->SetIsFocusable(true);
    }
    return Super::RebuildWidget();
}

bool UGirlSaviorExpeditionResultsWidget::HasRequiredControls() const
{
    return OutcomeTitle && DeathCause && MissionName && MissionType && ObjectivePanel && ResultsScroll
        && ResourceRows && FindRows && EmptyBagText && FooterStatus && ReturnToCampButton && ReturnToCampLabel
        && (!View.Experience || ExperiencePanel);
}

void UGirlSaviorExpeditionResultsWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (HasRequiredControls())
    {
        ReturnToCampButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestAcknowledgement);
        const float ViewportScale = UWidgetLayoutLibrary::GetViewportScale(this);
        if (ViewportScale > UE_SMALL_NUMBER)
        {
            UpdateResultsLayout(UWidgetLayoutLibrary::GetViewportSize(this) / ViewportScale);
        }
        RenderResultView();
        ForceLayoutPrepass();
        SetAcknowledgementState(FText::GetEmpty(), true);
    }
}

void UGirlSaviorExpeditionResultsWidget::NativeDestruct()
{
    if (ReturnToCampButton)
    {
        ReturnToCampButton->OnClicked.RemoveDynamic(this, &ThisClass::RequestAcknowledgement);
    }
    Super::NativeDestruct();
}

void UGirlSaviorExpeditionResultsWidget::SetResultView(FGirlSaviorExpeditionResultView InView)
{
    View = MoveTemp(InView);
}

void UGirlSaviorExpeditionResultsWidget::RenderResultView()
{
    auto& Tree = *WidgetTree;
    ResultUI::ApplyText(OutcomeTitle, View.OutcomeTitle);
    ResultUI::ApplyText(DeathCause, View.DeathCause);
    ResultUI::ApplyText(MissionName, View.MissionName);
    ResultUI::ApplyText(MissionType, View.MissionType);

    ObjectivePanel->ClearChildren();
    ObjectivePanel->AddChildToVerticalBox(ResultUI::MakeText(Tree, LOCTEXT("ObjectiveHeading", "Основная цель"), 27, ResultUI::Amber));
    auto* ObjectiveStatus = Tree.ConstructWidget<UHorizontalBox>();
    auto* Indicator = ResultUI::MakeText(Tree, View.bObjectiveComplete ? FText::FromString(TEXT("✓"))
        : FText::FromString(TEXT("×")), 24, View.bObjectiveComplete ? ResultUI::Kept : ResultUI::Lost);
    Indicator->SetVisibility(ESlateVisibility::HitTestInvisible);
    ObjectiveStatus->AddChildToHorizontalBox(Indicator)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
    ObjectiveStatus->AddChildToHorizontalBox(ResultUI::MakeText(Tree, View.bObjectiveComplete
        ? LOCTEXT("ObjectiveComplete", "Цель выполнена") : LOCTEXT("ObjectiveIncomplete", "Цель не выполнена"),
        21, View.bObjectiveComplete ? ResultUI::Kept : ResultUI::Lost))->SetSize(ResultUI::Fill());
    ObjectivePanel->AddChildToVerticalBox(ObjectiveStatus)->SetPadding(FMargin(0.f, 9.f, 0.f, 0.f));
    auto* ObjectiveDetails = Tree.ConstructWidget<UHorizontalBox>();
    ObjectivePanel->AddChildToVerticalBox(ObjectiveDetails)->SetPadding(FMargin(0.f, 7.f, 0.f, 0.f));
    if (View.RescuedHeroinePortrait)
    {
        auto* PortraitSize = Tree.ConstructWidget<USizeBox>();
        PortraitSize->SetWidthOverride(56.f);
        PortraitSize->SetHeightOverride(56.f);
        auto* Portrait = Tree.ConstructWidget<UImage>();
        Portrait->SetBrushFromTexture(View.RescuedHeroinePortrait);
        Portrait->SetVisibility(ESlateVisibility::HitTestInvisible);
        PortraitSize->SetContent(Portrait);
        auto* PortraitSlot = ObjectiveDetails->AddChildToHorizontalBox(PortraitSize);
        PortraitSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
        PortraitSlot->SetVerticalAlignment(VAlign_Top);
    }
    auto* ObjectiveText = Tree.ConstructWidget<UVerticalBox>();
    ObjectiveDetails->AddChildToHorizontalBox(ObjectiveText)->SetSize(ResultUI::Fill());
    if (!View.RescuedHeroineName.IsEmpty())
    {
        auto* HeroineName = ResultUI::MakeText(Tree, View.RescuedHeroineName, 22, ResultUI::Amber);
        HeroineName->SetAutoWrapText(true);
        ObjectiveText->AddChildToVerticalBox(HeroineName);
    }
    auto* ObjectiveDescription = ResultUI::MakeText(Tree, View.ObjectiveDescription);
    ObjectiveDescription->SetAutoWrapText(true);
    ObjectiveText->AddChildToVerticalBox(ObjectiveDescription);
    if (!View.AdditionalObjectiveResult.IsEmpty())
    {
        ObjectivePanel->AddChildToVerticalBox(ResultUI::MakeText(Tree, View.AdditionalObjectiveResult));
    }
    if (!View.PersonalRequestResult.IsEmpty())
    {
        ObjectivePanel->AddChildToVerticalBox(ResultUI::MakeText(Tree,
            LOCTEXT("RequestHeading", "Личная просьба Лиоры"), 25, ResultUI::Amber))->SetPadding(FMargin(0.f, 12.f, 0.f, 2.f));
        auto* RequestStatus = ResultUI::MakeText(Tree, View.PersonalRequestResult);
        RequestStatus->SetAutoWrapText(true);
        ObjectivePanel->AddChildToVerticalBox(RequestStatus);
    }

    if (ExperiencePanel)
    {
        ExperiencePanel->ClearChildren();
        ExperiencePanel->SetVisibility(View.Experience ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
        if (View.Experience)
        {
            const auto& Experience = *View.Experience;
            ExperiencePanel->AddChildToVerticalBox(ResultUI::MakeText(Tree, Experience.Heading, 27, ResultUI::Amber));
            auto* Split = ResultUI::MakeText(Tree, FText::Format(
                LOCTEXT("ExperienceSplit", "Всего {0} · за врагов {1} · за цель {2}"),
                ResultUI::Number(Experience.Total), ResultUI::Number(Experience.Enemies), ResultUI::Number(Experience.Objective)));
            Split->SetAutoWrapText(true);
            ExperiencePanel->AddChildToVerticalBox(Split);
            for (const FText* Text : { &Experience.LevelStatus, &Experience.ProgressStatus, &Experience.RankHint })
            {
                if (!Text->IsEmpty())
                {
                    ExperiencePanel->AddChildToVerticalBox(ResultUI::MakeText(Tree, *Text));
                }
            }
            if (Experience.Progress.IsSet())
            {
                auto* Bar = Tree.ConstructWidget<UProgressBar>();
                Bar->SetPercent(FMath::Clamp(*Experience.Progress, 0.f, 1.f));
                Bar->SetFillColorAndOpacity(ResultUI::Amber);
                ExperiencePanel->AddChildToVerticalBox(Bar);
            }
        }
    }

    LootWidgets.Reset();
    ResourceRows->ClearChildren();
    FindRows->ClearChildren();
    if (!View.Resources.IsEmpty())
    {
        AddLootRow(*ResourceRows, {}, true);
        for (const auto& Row : View.Resources)
        {
            AddLootRow(*ResourceRows, Row);
        }
    }
    for (const auto& Row : View.Finds)
    {
        AddLootRow(*FindRows, Row);
    }
    if (!View.PriorDeposits.IsEmpty())
    {
        auto* Heading = ResultUI::MakeText(Tree, LOCTEXT("EarlierTransfers", "Сдано ранее · Уже в Лагере"), 22, ResultUI::Amber);
        Heading->SetAutoWrapText(true);
        FindRows->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0.f, 14.f, 0.f, 4.f));
        for (const auto& Row : View.PriorDeposits)
        {
            auto* Entry = ResultUI::MakeText(Tree, FText::Format(LOCTEXT("EarlierTransfer", "{0} × {1}"),
                Row.Name, ResultUI::Number(Row.AwardedCount)));
            Entry->SetAutoWrapText(true);
            FindRows->AddChildToVerticalBox(Entry);
        }
    }
    EmptyBagText->SetText(View.PriorDeposits.IsEmpty()
        ? LOCTEXT("EmptyBag", "Сумка пуста") : LOCTEXT("NoNewLoot", "Новой добычи нет"));
    EmptyBagText->SetVisibility(View.Resources.IsEmpty() && View.Finds.IsEmpty()
        ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

    if (UnlocksPanel)
    {
        UnlocksPanel->ClearChildren();
        UnlocksPanel->SetVisibility(View.Unlocks.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
        if (!View.Unlocks.IsEmpty())
        {
            UnlocksPanel->AddChildToVerticalBox(ResultUI::MakeText(Tree, LOCTEXT("UnlocksHeading", "Новые открытия"), 27, ResultUI::Amber));
            for (const auto& Unlock : View.Unlocks)
            {
                AddLootRow(*UnlocksPanel, Unlock);
            }
        }
    }
}

void UGirlSaviorExpeditionResultsWidget::AddLootRow(UVerticalBox& Container,
    const FGirlSaviorExpeditionResultLootView& Row, bool bHeader)
{
    const auto Class = LootRowWidgetClass ? LootRowWidgetClass.Get() : UGirlSaviorExpeditionResultLootRowWidget::StaticClass();
    auto* Widget = CreateWidget<UGirlSaviorExpeditionResultLootRowWidget>(GetOwningPlayer(), Class);
    if (!Widget)
    {
        Widget = CreateWidget<UGirlSaviorExpeditionResultLootRowWidget>(GetOwningPlayer(),
            UGirlSaviorExpeditionResultLootRowWidget::StaticClass());
    }
    if (Widget)
    {
        Widget->SetCompact(bUsesCompactRows);
        Widget->SetRow(Row, bHeader);
        Container.AddChildToVerticalBox(Widget);
        LootWidgets.Add(Widget);
    }
}

void UGirlSaviorExpeditionResultsWidget::ArrangeBody(bool bStacked)
{
    Body->SetColumnFill(0, bStacked ? 1.f : 0.40f);
    Body->SetColumnFill(1, bStacked ? 0.f : 0.60f);
    auto* LootSlot = CastChecked<UGridSlot>(LootPanel->Slot);
    LootSlot->SetColumn(bStacked ? 0 : 1);
    LootSlot->SetRow(bStacked ? 2 : 0);
    LootSlot->SetRowSpan(bStacked ? 1 : 3);
    LootSlot->SetPadding(bStacked ? FMargin(0.f, 18.f, 12.f, 0.f) : FMargin(16.f, 0.f, 12.f, 0.f));
    LootSlot->SetVerticalAlignment(VAlign_Top);
    auto* ExperienceSlot = CastChecked<UGridSlot>(ExperiencePanel->Slot);
    ExperienceSlot->SetRow(1);
    ExperienceSlot->SetPadding(FMargin(0.f, 18.f, 0.f, 0.f));
    auto* UnlocksSlot = CastChecked<UGridSlot>(UnlocksPanel->Slot);
    UnlocksSlot->SetRow(bStacked ? 3 : 2);
    UnlocksSlot->SetPadding(FMargin(0.f, 18.f, 0.f, 0.f));
    bUsesStackedLayout = bStacked;
}

void UGirlSaviorExpeditionResultsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    UpdateResultsLayout(MyGeometry.GetLocalSize());
}

void UGirlSaviorExpeditionResultsWidget::UpdateResultsLayout(const FVector2D& Size)
{
    if (!PanelSize || Size.Equals(LastLayoutSize) || Size.X <= 0.f || Size.Y <= 0.f)
    {
        return;
    }
    LastLayoutSize = Size;
    const float PanelWidth = FMath::Clamp(Size.X - 96.f, 110.f, 1420.f);
    PanelSize->SetWidthOverride(PanelWidth);
    PanelSize->SetHeightOverride(FMath::Clamp(Size.Y - 96.f, 120.f, 900.f));
    if (const bool bStacked = PanelWidth < 1000.f; bStacked != bUsesStackedLayout)
    {
        ArrangeBody(bStacked);
    }
    const bool bCompact = (bUsesStackedLayout ? PanelWidth - 56.f : (PanelWidth - 86.f) * 0.6f) < 615.f;
    if (bCompact != bUsesCompactRows)
    {
        bUsesCompactRows = bCompact;
        for (UGirlSaviorExpeditionResultLootRowWidget* Row : LootWidgets)
        {
            Row->SetCompact(bCompact);
        }
    }
}

void UGirlSaviorExpeditionResultsWidget::SetAcknowledgementState(const FText& Status, bool bAllowAction, bool bRetry)
{
    if (HasRequiredControls())
    {
        ResultUI::ApplyText(FooterStatus, Status.IsEmpty() ? View.WarehouseStatus : Status);
        ReturnToCampButton->SetIsEnabled(bAllowAction);
        ReturnToCampLabel->SetText(bRetry ? LOCTEXT("RetryDismissal", "Повторить") : ResultUI::ReturnLabel());
    }
}

void UGirlSaviorExpeditionResultsWidget::RememberFocusForPause()
{
    bScrollHadFocusBeforePause = ResultsScroll && GetOwningPlayer() && ResultsScroll->HasUserFocus(GetOwningPlayer());
}

void UGirlSaviorExpeditionResultsWidget::RestoreFocusAfterPause()
{
    if (bScrollHadFocusBeforePause && ResultsScroll && GetOwningPlayer())
    {
        ResultsScroll->SetUserFocus(GetOwningPlayer());
    }
    else
    {
        FocusPrimaryAction();
    }
}

void UGirlSaviorExpeditionResultsWidget::FocusPrimaryAction()
{
    if (ReturnToCampButton && ReturnToCampButton->GetIsEnabled())
    {
        ReturnToCampButton->SetUserFocus(GetOwningPlayer());
    }
    else
    {
        SetUserFocus(GetOwningPlayer());
    }
}

void UGirlSaviorExpeditionResultsWidget::RequestAcknowledgement()
{
    if (ReturnToCampButton && ReturnToCampButton->GetIsEnabled())
    {
        OnAcknowledge.ExecuteIfBound();
    }
}

FReply UGirlSaviorExpeditionResultsWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    if (Key == EKeys::Escape)
    {
        if (!Event.IsRepeat())
        {
            OnBack.ExecuteIfBound();
        }
        return FReply::Handled();
    }
    // Slate uses the content's desired width to cull a scroll box with navigation metadata.
    // Handle the modal's two focus targets here so its full-width rows still draw.
    if (Key == EKeys::Tab && ResultsScroll && ReturnToCampButton && GetOwningPlayer())
    {
        APlayerController* Player = GetOwningPlayer();
        UWidget* Target = ResultsScroll->HasUserFocus(Player) && ReturnToCampButton->GetIsEnabled()
            ? static_cast<UWidget*>(ReturnToCampButton.Get()) : ResultsScroll.Get();
        Target->SetUserFocus(Player);
        return FReply::Handled();
    }
    if (ResultsScroll && (Key == EKeys::PageUp || Key == EKeys::PageDown))
    {
        const float Height = ResultsScroll->GetCachedGeometry().GetLocalSize().Y;
        const float Delta = Key == EKeys::PageUp ? -Height : Height;
        ResultsScroll->SetScrollOffset(FMath::Clamp(ResultsScroll->GetScrollOffset() + Delta,
            0.f, ResultsScroll->GetScrollOffsetOfEnd()));
        return FReply::Handled();
    }
    // SButton accepts only matching down/up edges. Consume a carried key's repeat
    // so its eventual release cannot count as a fresh press on the report.
    if (Event.IsRepeat() && ResultUI::IsActivationKey(Key))
    {
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

TSharedRef<SWidget> UGirlSaviorCampPauseMenuWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        auto& Tree = *WidgetTree;
        SetIsFocusable(true);
        auto* Frame = ResultUI::MakeBorder(Tree, ResultUI::Line, FMargin(1.f));
        auto* Panel = ResultUI::MakeBorder(Tree, ResultUI::Surface, FMargin(24.f));
        Frame->SetContent(Panel);
        auto* Size = Tree.ConstructWidget<USizeBox>();
        Size->SetMaxDesiredWidth(560.f);
        Size->SetMinDesiredWidth(360.f);
        Panel->SetContent(Size);
        auto* Content = Tree.ConstructWidget<UVerticalBox>();
        Size->SetContent(Content);
        ResultUI::MountPanel(Tree, *Frame, FMargin(24.f));

        MenuTitle = ResultUI::MakeText(Tree, FText::GetEmpty(), 30, ResultUI::Amber, TEXT("MenuTitle"));
        MenuStatus = ResultUI::MakeText(Tree, FText::GetEmpty(), 20, ResultUI::Ink, TEXT("MenuStatus"));
        MenuStatus->SetAutoWrapText(true);
        Content->AddChildToVerticalBox(MenuTitle);
        auto* StatusSize = Tree.ConstructWidget<USizeBox>();
        StatusSize->SetMaxDesiredHeight(210.f);
        auto* StatusScroll = Tree.ConstructWidget<UScrollBox>();
        StatusScroll->AddChild(MenuStatus);
        StatusSize->SetContent(StatusScroll);
        Content->AddChildToVerticalBox(StatusSize)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
        ResultUI::AddSeparator(Tree, *Content);
        PrimaryLabel = ResultUI::MakeText(Tree, FText::GetEmpty(), 22, ResultUI::Ink, TEXT("PrimaryLabel"));
        PrimaryButton = ResultUI::MakeAction(Tree, *PrimaryLabel, TEXT("PrimaryButton"), true);
        SecondaryLabel = ResultUI::MakeText(Tree, LOCTEXT("QuitGame", "Выйти из игры"), 20, ResultUI::Ink, TEXT("SecondaryLabel"));
        QuitButton = ResultUI::MakeAction(Tree, *SecondaryLabel, TEXT("QuitButton"), false);
        Content->AddChildToVerticalBox(PrimaryButton);
        Content->AddChildToVerticalBox(QuitButton)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
    }
    return Super::RebuildWidget();
}

bool UGirlSaviorCampPauseMenuWidget::HasRequiredControls() const
{
    return MenuTitle && MenuStatus && PrimaryLabel && PrimaryButton && QuitButton;
}

void UGirlSaviorCampPauseMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (HasRequiredControls())
    {
        PrimaryButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestPrimary);
        QuitButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestQuit);
        PrimaryButton->SetNavigationRuleExplicit(EUINavigation::Next, QuitButton);
        PrimaryButton->SetNavigationRuleExplicit(EUINavigation::Previous, QuitButton);
        QuitButton->SetNavigationRuleExplicit(EUINavigation::Next, PrimaryButton);
        QuitButton->SetNavigationRuleExplicit(EUINavigation::Previous, PrimaryButton);
    }
}

void UGirlSaviorCampPauseMenuWidget::NativeDestruct()
{
    if (PrimaryButton)
    {
        PrimaryButton->OnClicked.RemoveDynamic(this, &ThisClass::RequestPrimary);
    }
    if (QuitButton)
    {
        QuitButton->OnClicked.RemoveDynamic(this, &ThisClass::RequestQuit);
    }
    Super::NativeDestruct();
}

void UGirlSaviorCampPauseMenuWidget::UnbindActions()
{
    if (SettingsPanel)
    {
        SettingsPanel->OnBack.Unbind();
        SettingsPanel->RemoveFromParent();
        SettingsPanel = nullptr;
    }
    OnMainMenu.Unbind();
    OnQuitExpedition.Unbind();
    OnPrimary.Unbind();
    OnQuit.Unbind();
    OnBack.Unbind();
}

void UGirlSaviorCampPauseMenuWidget::SetActions(const FText& Title, const FText& Status, const FText& Label)
{
    ResultUI::ApplyText(MenuTitle, Title);
    ResultUI::ApplyText(MenuStatus, Status);
    ResultUI::ApplyText(PrimaryLabel, Label);
}

void UGirlSaviorCampPauseMenuWidget::SetSecondaryActionLabel(const FText& Label)
{
    ResultUI::ApplyText(SecondaryLabel, Label);
}

void UGirlSaviorCampPauseMenuWidget::FocusPrimaryAction()
{
    if (PrimaryButton)
    {
        PrimaryButton->SetUserFocus(GetOwningPlayer());
    }
}

void UGirlSaviorCampPauseMenuWidget::ShowSessionActions(bool bExpedition, bool bVisible)
{
    if (!SettingsButton && bVisible)
    {
        auto* Content = PrimaryButton ? Cast<UVerticalBox>(PrimaryButton->GetParent()) : nullptr;
        if (!Content || !WidgetTree) return;
        auto AddButton = [&](FName Name, const FText& Text) {
            auto* Label = ResultUI::MakeText(*WidgetTree, Text, 20, ResultUI::Ink);
            auto* Button = ResultUI::MakeAction(*WidgetTree, *Label, Name, false);
            Content->AddChildToVerticalBox(Button)->SetPadding(FMargin(0,4,0,0));
            return Button;
        };
        SettingsButton = AddButton(TEXT("SettingsButton"), LOCTEXT("Settings", "Настройки"));
        MainMenuButton = AddButton(TEXT("MainMenuButton"), LOCTEXT("ToMenu", "В главное меню"));
        QuitExpeditionButton = AddButton(TEXT("QuitExpeditionButton"), LOCTEXT("QuitGame", "Выйти из игры"));
        SettingsButton->OnClicked.AddUniqueDynamic(this, &ThisClass::OpenSettings);
        MainMenuButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestMainMenu);
        QuitExpeditionButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestQuitExpedition);
        // Keep authored two-button navigation for recovery. Session menus navigate all visible actions.
        for (auto Direction : {EUINavigation::Next, EUINavigation::Previous})
        {
            PrimaryButton->SetNavigationRuleBase(Direction, EUINavigationRule::Escape);
            QuitButton->SetNavigationRuleBase(Direction, EUINavigationRule::Escape);
        }
    }
    if (SettingsButton)
    {
        SettingsButton->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        MainMenuButton->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        QuitExpeditionButton->SetVisibility(bExpedition && bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
}

void UGirlSaviorCampPauseMenuWidget::SetConfirmationLayout(bool bConfirmation, bool bAllowCampExit)
{
    ShowSessionActions(true, !bConfirmation);
    if (QuitButton)
    {
        QuitButton->SetVisibility(bConfirmation || bAllowCampExit ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
}

void UGirlSaviorCampPauseMenuWidget::FocusExitAction(bool bQuit, bool bCamp)
{
    UButton* Button = bCamp ? QuitButton.Get() : bQuit ? QuitExpeditionButton.Get() : MainMenuButton.Get();
    if (Button) Button->SetUserFocus(GetOwningPlayer());
}

void UGirlSaviorCampPauseMenuWidget::OpenSettings()
{
    if (SettingsPanel) return;
    auto* Panel = CreateWidget<UGirlSaviorUserSettingsWidget>(GetOwningPlayer());
    if (!Panel || !Panel->AddToPlayerScreen(100)) return;
    SettingsPanel = Panel;
    SetIsEnabled(false);
    Panel->OnBack.BindUObject(this, &ThisClass::CloseSettings);
    Panel->FocusPrimary();
}

void UGirlSaviorCampPauseMenuWidget::CloseSettings()
{
    if (!SettingsPanel) return;
    SettingsPanel->OnBack.Unbind();
    SettingsPanel->RemoveFromParent();
    SettingsPanel = nullptr;
    SetIsEnabled(true);
    SettingsButton->SetUserFocus(GetOwningPlayer());
}

void UGirlSaviorCampPauseMenuWidget::RequestMainMenu() { OnMainMenu.ExecuteIfBound(); }
void UGirlSaviorCampPauseMenuWidget::RequestQuitExpedition() { OnQuitExpedition.ExecuteIfBound(); }

void UGirlSaviorCampPauseMenuWidget::RequestPrimary()
{
    OnPrimary.ExecuteIfBound();
}

void UGirlSaviorCampPauseMenuWidget::RequestQuit()
{
    OnQuit.ExecuteIfBound();
}

FReply UGirlSaviorCampPauseMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape)
    {
        if (!Event.IsRepeat())
        {
            OnBack.ExecuteIfBound();
        }
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

#undef LOCTEXT_NAMESPACE
