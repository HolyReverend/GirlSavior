#include "Story/GirlSaviorVisualNovelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"

#define LOCTEXT_NAMESPACE "GirlSaviorVisualNovel"

namespace
{
using EAction = EGirlSaviorVisualNovelAction;
using ESurface = EGirlSaviorVisualNovelOverlay;
const FLinearColor Wine(.072f, .022f, .036f, .98f);
const FLinearColor ButtonWine(.16f, .053f, .072f);
const FLinearColor Parchment(.98f, .90f, .77f);
const FLinearColor Brass(.98f, .70f, .39f);

void Place(UCanvasPanel& Canvas, UWidget* Child, const FAnchors& Anchors)
{
    auto* Placement = Canvas.AddChildToCanvas(Child);
    Placement->SetAnchors(Anchors);
    Placement->SetOffsets(FMargin(0));
}

void SetFocusAmount(UImage& Image, float Amount)
{
    const float Focus = FMath::Clamp(Amount, 0.f, 1.f);
    Image.GetParent()->SetRenderScale(FVector2D(FMath::Lerp(.92f, 1.f, Focus)));
    const float Value = FMath::Lerp(.82f, 1.f, Focus);
    Image.SetColorAndOpacity(FLinearColor(Value, Value, Value, 1.f));
}
}

void UGirlSaviorVisualNovelButton::BindAction(FSimpleDelegate Action)
{
    bPressedHere = false;
    OnActivate = MoveTemp(Action);
    SetPressMethod(EButtonPressMethod::DownAndUp);
    SetClickMethod(EButtonClickMethod::DownAndUp);
    OnPressed.AddUniqueDynamic(this, &ThisClass::RememberPress);
    OnClicked.AddUniqueDynamic(this, &ThisClass::ActivateAfterPress);
}

void UGirlSaviorVisualNovelButton::RememberPress()
{
    bPressedHere = true;
}

void UGirlSaviorVisualNovelButton::ActivateAfterPress()
{
    if (bPressedHere)
    {
        bPressedHere = false;
        OnActivate.ExecuteIfBound();
    }
}

TSharedRef<SWidget> UGirlSaviorVisualNovelWidget::RebuildWidget()
{
    using namespace GirlSavior::CampUI;
    SetIsFocusable(true);
    SetVisibility(ESlateVisibility::Visible);
    if (!WidgetTree || WidgetTree->RootWidget)
    {
        return Super::RebuildWidget();
    }
    auto& Tree = *WidgetTree;
    auto* Canvas = Tree.ConstructWidget<UCanvasPanel>();
    Tree.RootWidget = Canvas;
    auto Art = [&](FName Name, const FAnchors& Anchors, EStretch::Type Stretch)
    {
        auto* Fit = Tree.ConstructWidget<UScaleBox>();
        Fit->SetStretch(Stretch);
        Fit->SetClipping(EWidgetClipping::ClipToBounds);
        Fit->SetRenderTransformPivot(FVector2D(.5f, 1.f));
        Fit->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(*Canvas, Fit, Anchors);
        auto* Image = Tree.ConstructWidget<UImage>(UImage::StaticClass(), Name);
        auto* ArtSlot = CastChecked<UScaleBoxSlot>(Fit->AddChild(Image));
        if (Stretch == EStretch::ScaleToFit)
        {
            ArtSlot->SetVerticalAlignment(VAlign_Bottom);
        }
        return Image;
    };
    BackgroundImage = Art(TEXT("SceneBackground"), FAnchors(0,0,1,1), EStretch::ScaleToFill);
    HeroImage = Art(TEXT("HeroPortrait"), FAnchors(.035f,.055f,.53f,1.f), EStretch::ScaleToFit);
    LioraImage = Art(TEXT("LioraPortrait"), FAnchors(.47f,.085f,.965f,1.f), EStretch::ScaleToFit);
    UpdateArtwork();

    auto* DialogueColumn = Tree.ConstructWidget<UVerticalBox>();
    DialogueLayer = DialogueColumn;
    auto* Bottom = Canvas->AddChildToCanvas(DialogueColumn);
    Bottom->SetAnchors(FAnchors(.06f,.965f,.94f,.965f));
    Bottom->SetAlignment(FVector2D(0.f,1.f));
    Bottom->SetAutoSize(true);
    Bottom->SetOffsets(FMargin(0));

    Answers = Tree.ConstructWidget<UVerticalBox>();
    DialogueColumn->AddChildToVerticalBox(Answers)->SetPadding(FMargin(0,0,0,6));
    auto* Panel = Border(Tree, FMargin(20,12), Wine);
    DialogueColumn->AddChildToVerticalBox(Panel);
    auto* Body = Tree.ConstructWidget<UVerticalBox>();
    Panel->SetContent(Body);
    Speaker = Text(Tree, {}, 19, Brass, true, 0, TEXT("SceneSpeaker"));
    Body->AddChildToVerticalBox(Speaker);
    Dialogue = Text(Tree, {}, 21, Parchment, false, 0, TEXT("SceneLine"));
    Dialogue->SetAutoWrapText(true);
    Dialogue->SetMinDesiredWidth(1.f);
    Body->AddChildToVerticalBox(Dialogue)->SetPadding(FMargin(0,3,0,6));
    ReaderStatus = Text(Tree, {}, 15, Brass, false, 0, TEXT("SceneStatus"));
    ReaderStatus->SetAutoWrapText(true);
    Body->AddChildToVerticalBox(ReaderStatus);
    Controls = Tree.ConstructWidget<UHorizontalBox>();
    Body->AddChildToVerticalBox(Controls);

    ModalLayer = Border(Tree, FMargin(0), FLinearColor(.025f,.010f,.016f,.82f));
    Place(*Canvas, ModalLayer, FAnchors(0,0,1,1));
    auto* ModalCanvas = Tree.ConstructWidget<UCanvasPanel>();
    ModalLayer->SetContent(ModalCanvas);
    auto* Page = Border(Tree, FMargin(22,16), Wine);
    Place(*ModalCanvas, Page, FAnchors(.19f,.13f,.81f,.87f));
    auto* Column = Tree.ConstructWidget<UVerticalBox>();
    Page->SetContent(Column);
    ModalTitle = Text(Tree, {}, 26, Brass, true);
    Column->AddChildToVerticalBox(ModalTitle);
    ModalStatus = Text(Tree, {}, 17, Parchment);
    ModalStatus->SetAutoWrapText(true);
    Column->AddChildToVerticalBox(ModalStatus)->SetPadding(FMargin(0,4,0,8));
    ModalActions = Tree.ConstructWidget<UScrollBox>();
    Column->AddChildToVerticalBox(ModalActions)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    const auto SlateRoot = Super::RebuildWidget();
    const auto InitialView = Current;
    bHasView = false;
    Refresh(InitialView);
    return SlateRoot;
}

void UGirlSaviorVisualNovelWidget::SetPortraitAssets(UTexture2D* Background, UTexture2D* HeroPortrait, UTexture2D* LioraPortrait)
{
    BackgroundTexture = Background;
    HeroTexture = HeroPortrait;
    LioraTexture = LioraPortrait;
    UpdateArtwork();
}

void UGirlSaviorVisualNovelWidget::UpdateArtwork()
{
    if (BackgroundImage && HeroImage && LioraImage)
    {
        BackgroundImage->SetBrushFromTexture(BackgroundTexture, true);
        HeroImage->SetBrushFromTexture(HeroTexture, true);
        LioraImage->SetBrushFromTexture(LioraTexture, true);
        for (auto* Image : {BackgroundImage.Get(), HeroImage.Get(), LioraImage.Get()})
        {
            Image->SetVisibility(Image->GetBrush().GetResourceObject() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
    }
}

UGirlSaviorVisualNovelButton* UGirlSaviorVisualNovelWidget::AddAction(UPanelWidget& Parent, FName Name,
    const FText& Label, EAction Action, FName Choice)
{
    auto& Button = Buttons.FindOrAdd(Name);
    if (!Button)
    {
        Button = WidgetTree->ConstructWidget<UGirlSaviorVisualNovelButton>(UGirlSaviorVisualNovelButton::StaticClass(), Name);
        GirlSavior::CampUI::StyleButton(*Button, ButtonWine);
        auto* Caption = GirlSavior::CampUI::Text(*WidgetTree, Label, 15, Parchment, true);
        Caption->SetAutoWrapText(true);
        Button->SetContent(Caption);
    }
    CastChecked<UTextBlock>(Button->GetContent())->SetText(Label);
    Button->BindAction(FSimpleDelegate::CreateWeakLambda(this, [this, Action, Choice]()
    {
        OnAction.ExecuteIfBound(Action, Choice);
    }));
    Button->SetIsEnabled(true);
    if (auto* Row = Cast<UHorizontalBox>(&Parent))
    {
        Row->AddChildToHorizontalBox(Button)->SetPadding(FMargin(2,1));
    }
    else if (auto* Stack = Cast<UVerticalBox>(&Parent))
    {
        Stack->AddChildToVerticalBox(Button)->SetPadding(FMargin(0,2));
    }
    else
    {
        Parent.AddChild(Button);
    }
    if (!Primary.IsValid())
    {
        Primary = Button.Get();
    }
    return Button;
}

void UGirlSaviorVisualNovelWidget::BuildActions()
{
    Answers->ClearChildren();
    Controls->ClearChildren();
    ModalActions->ClearChildren();
    Primary.Reset();
    const auto Surface = Current.Overlay;
    DialogueLayer->SetVisibility(Surface == ESurface::Reader ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    ModalLayer->SetVisibility(Surface == ESurface::Reader || Surface == ESurface::Hidden ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (Surface == ESurface::Hidden)
    {
        return;
    }
    if (Surface == ESurface::Reader)
    {
        for (const auto& Answer : Current.Choices)
        {
            const FName Name(*FString::Printf(TEXT("Reply_%s"), *Answer.Id.ToString()));
            AddAction(*Answers, Name, Answer.Text, EAction::SelectChoice, Answer.Id);
        }
        if (Current.bCanComplete)
        {
            AddAction(*Controls, TEXT("Complete"), bShowRingHandover
                ? LOCTEXT("CompleteHandover", "Подтвердить передачу кольца") : LOCTEXT("Complete", "Завершить"), EAction::Complete);
        }
        else if (Current.bCanAdvance && Current.Choices.IsEmpty())
        {
            AddAction(*Controls, TEXT("Advance"), LOCTEXT("Advance", "Дальше"), EAction::Advance);
        }
        const bool bReading = Current.bCanAdvance && Current.Choices.IsEmpty() && !Current.bCanComplete;
        AddAction(*Controls, TEXT("Auto"), Current.bAuto ? LOCTEXT("AutoOn", "Авто · вкл.") : LOCTEXT("Auto", "Авто"), EAction::ToggleAuto)->SetIsEnabled(bReading);
        AddAction(*Controls, TEXT("Skip"), Current.bSkip ? LOCTEXT("SkipOn", "Пропуск · вкл.") : LOCTEXT("Skip", "Пропуск прочитанного"), EAction::ToggleSkip)->SetIsEnabled(bReading);
        AddAction(*Controls, TEXT("History"), LOCTEXT("History", "История"), EAction::OpenHistory);
        AddAction(*Controls, TEXT("Hide"), LOCTEXT("Hide", "Скрыть панель"), EAction::HidePanel);
        AddAction(*Controls, TEXT("Menu"), LOCTEXT("Menu", "Меню…"), EAction::OpenMenu);
        return;
    }
    auto Back = [this]()
    {
        return AddAction(*ModalActions, TEXT("SceneBack"), LOCTEXT("Back", "Назад"), EAction::Back);
    };
    auto State = [](bool bOn) { return bOn ? LOCTEXT("On", "вкл.") : LOCTEXT("Off", "выкл."); };
    switch (Surface)
    {
    case ESurface::History:
        ModalTitle->SetText(LOCTEXT("HistoryTitle", "История реплик"));
        for (const FText& Entry : Current.History)
        {
            auto* Line = GirlSavior::CampUI::Text(*WidgetTree, Entry, 17, Parchment);
            Line->SetAutoWrapText(true);
            ModalActions->AddChild(Line);
        }
        Back();
        ModalActions->ScrollToEnd();
        break;
    case ESurface::Menu:
        ModalTitle->SetText(LOCTEXT("MenuTitle", "Меню сцены"));
        AddAction(*ModalActions, TEXT("Resume"), LOCTEXT("Resume", "Продолжить чтение"), EAction::Back);
        AddAction(*ModalActions, TEXT("Settings"), LOCTEXT("Reading", "Настройки чтения"), EAction::OpenSettings);
        AddAction(*ModalActions, TEXT("SaveAndReturn"), LOCTEXT("Save", "Сохранить и вернуться в лагерь"), EAction::SaveAndReturn);
        AddAction(*ModalActions, TEXT("SaveAndOpenMainMenu"), LOCTEXT("SaveAndMenu", "Сохранить и выйти в главное меню"), EAction::SaveAndOpenMainMenu);
        AddAction(*ModalActions, TEXT("SaveAndQuit"), LOCTEXT("SaveAndQuit", "Сохранить и выйти из игры"), EAction::SaveAndQuit);
        AddAction(*ModalActions, TEXT("RequestDiscard"), LOCTEXT("Discard", "Выйти без сохранения…"), EAction::RequestDiscard);
        break;
    case ESurface::Settings:
        ModalTitle->SetText(LOCTEXT("SettingsTitle", "Чтение"));
        AddAction(*ModalActions, TEXT("TextSpeed"), FText::Format(LOCTEXT("Speed", "Скорость текста · {0} знаков/с"), Current.Options.CharactersPerSecond), EAction::CycleTextSpeed);
        AddAction(*ModalActions, TEXT("InstantText"), FText::Format(LOCTEXT("Instant", "Мгновенный показ · {0}"), State(Current.Options.bInstantText)), EAction::ToggleInstantText);
        AddAction(*ModalActions, TEXT("AutoDelay"), FText::Format(LOCTEXT("Delay", "Пауза авточтения · {0} с"), FText::AsNumber(Current.Options.AutoDelaySeconds)), EAction::CycleAutoDelay);
        AddAction(*ModalActions, TEXT("ReducedMotion"), FText::Format(LOCTEXT("Motion", "Меньше движения · {0}"), State(Current.Options.bReducedMotion)), EAction::ToggleReducedMotion);
        Back();
        break;
    case ESurface::ConfirmDiscard:
        ModalTitle->SetText(LOCTEXT("ConfirmDiscardTitle", "Сбросить точку чтения?"));
        Back();
        AddAction(*ModalActions, TEXT("ConfirmDiscard"), LOCTEXT("DiscardConfirm", "Сбросить и вернуться в лагерь"), EAction::ConfirmDiscard);
        break;
    case ESurface::ConfirmReplace:
        ModalTitle->SetText(LOCTEXT("ConfirmSaveTitle", "Заменить сохранённую точку чтения?"));
        Back();
        AddAction(*ModalActions, TEXT("ConfirmSave"), LOCTEXT("SaveConfirm", "Заменить и выйти"), EAction::ConfirmSave);
        break;
    case ESurface::SaveError:
        ModalTitle->SetText(LOCTEXT("ErrorTitle", "Не удалось сохранить"));
        AddAction(*ModalActions, TEXT("Retry"), LOCTEXT("Retry", "Повторить"), EAction::Retry);
        if (Current.bCanBackFromError)
        {
            Back();
        }
        break;
    default:
        break;
    }
}

void UGirlSaviorVisualNovelWidget::Refresh(const FGirlSaviorVisualNovelView& View)
{
    const bool bSurfaceChanged = !bHasView || Current.Overlay != View.Overlay || Current.LineId != View.LineId ||
        Current.FocusRevision != View.FocusRevision || Current.bCanAdvance != View.bCanAdvance ||
        Current.bCanComplete != View.bCanComplete || Current.bCanBackFromError != View.bCanBackFromError ||
        Current.Choices.Num() != View.Choices.Num();
    const bool bRebuild = bSurfaceChanged || Current.bAuto != View.bAuto || Current.bSkip != View.bSkip ||
        Current.Options.CharactersPerSecond != View.Options.CharactersPerSecond ||
        Current.Options.AutoDelaySeconds != View.Options.AutoDelaySeconds || Current.Options.bInstantText != View.Options.bInstantText ||
        Current.Options.bReducedMotion != View.Options.bReducedMotion;
    Current = View;
    bHasView = true;
    if (!Dialogue)
    {
        return;
    }
    Speaker->SetText(View.Speaker);
    Dialogue->SetText(View.VisibleText);
    FText ReadingStatus = View.Status;
    if (bShowRingHandover && ReadingStatus.IsEmpty())
    {
        ReadingStatus = View.bCanComplete
            ? LOCTEXT("RingTransferCost", "На складе: Медное кольцо Лиоры ×1. После подтверждения кольцо со склада получит Лиора.")
            : LOCTEXT("RingInWarehouse", "На складе: Медное кольцо Лиоры ×1");
    }
    ReaderStatus->SetText(ReadingStatus);
    ReaderStatus->SetVisibility(ReadingStatus.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    ModalStatus->SetText(View.Status);
    SetFocusAmount(*HeroImage, View.HeroFocus);
    SetFocusAmount(*LioraImage, View.LioraFocus);
    if (bRebuild)
    {
        TWeakObjectPtr<UWidget> PriorFocus;
        for (const auto& Pair : Buttons)
        {
            if (Pair.Value->HasKeyboardFocus())
            {
                PriorFocus = Pair.Value.Get();
                break;
            }
        }
        ShortcutKey = FKey();
        bHiddenPointerDown = false;
        BuildActions();
        if (!bSurfaceChanged && PriorFocus.IsValid() && PriorFocus->GetParent() && PriorFocus->GetIsEnabled())
        {
            Primary = PriorFocus;
        }
        FocusPrimary();
    }
}

void UGirlSaviorVisualNovelWidget::FocusPrimary()
{
    if (GetOwningPlayer())
    {
        (Primary.IsValid() ? Primary.Get() : static_cast<UWidget*>(this))->SetUserFocus(GetOwningPlayer());
    }
}

void UGirlSaviorVisualNovelWidget::FocusMenuSettings()
{
    if (const auto* Button = Buttons.Find(TEXT("Settings")); Button && *Button && GetOwningPlayer())
    {
        (*Button)->SetUserFocus(GetOwningPlayer());
    }
}

FReply UGirlSaviorVisualNovelWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    if (Key == EKeys::SpaceBar || Key == EKeys::Escape)
    {
        if (!Event.IsRepeat() && !ShortcutKey.IsValid())
        {
            ShortcutKey = Key;
            ShortcutPriorFocus.Reset();
            for (const auto& Pair : Buttons)
            {
                if (Pair.Value->HasKeyboardFocus())
                {
                    ShortcutPriorFocus = Pair.Value.Get();
                    break;
                }
            }
            SetKeyboardFocus();
        }
        return FReply::Handled();
    }
    if (Key == EKeys::Enter && Event.IsRepeat())
    {
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

FReply UGirlSaviorVisualNovelWidget::NativeOnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    if (Key == EKeys::SpaceBar || Key == EKeys::Escape)
    {
        if (ShortcutKey == Key)
        {
            ShortcutKey = FKey();
            if (ShortcutPriorFocus.IsValid())
            {
                ShortcutPriorFocus->SetKeyboardFocus();
            }
            else
            {
                FocusPrimary();
            }
            if (Key == EKeys::Escape && (Current.Overlay != ESurface::SaveError || Current.bCanBackFromError))
            {
                OnAction.ExecuteIfBound(Current.Overlay == ESurface::Reader ? EAction::OpenMenu : EAction::Back, NAME_None);
            }
            else if (Key == EKeys::SpaceBar && Current.Overlay == ESurface::Reader && Current.bCanAdvance &&
                Current.Choices.IsEmpty() && !Current.bCanComplete)
            {
                OnAction.ExecuteIfBound(EAction::Advance, NAME_None);
            }
        }
        return FReply::Handled();
    }
    return Super::NativeOnKeyUp(Geometry, Event);
}

FReply UGirlSaviorVisualNovelWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
    if (Current.Overlay == ESurface::Hidden && Event.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        bHiddenPointerDown = true;
        return FReply::Handled().CaptureMouse(TakeWidget());
    }
    return Super::NativeOnMouseButtonDown(Geometry, Event);
}

FReply UGirlSaviorVisualNovelWidget::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
    if (Current.Overlay == ESurface::Hidden && Event.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        if (bHiddenPointerDown)
        {
            bHiddenPointerDown = false;
            OnAction.ExecuteIfBound(EAction::Back, NAME_None);
        }
        return FReply::Handled().ReleaseMouseCapture();
    }
    return Super::NativeOnMouseButtonUp(Geometry, Event);
}

#undef LOCTEXT_NAMESPACE
