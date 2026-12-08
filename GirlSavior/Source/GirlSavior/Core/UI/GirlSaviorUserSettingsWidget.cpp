#include "Core/UI/GirlSaviorUserSettingsWidget.h"
#include "Core/UI/GirlSaviorMenuSlate.h"
#include "Engine/Engine.h"

#define LOCTEXT_NAMESPACE "GirlSaviorSharedSettings"
namespace MenuUI = GirlSavior::MenuUI;

UGirlSaviorGameUserSettings* UGirlSaviorUserSettingsWidget::Preferences() const
{
    return GEngine ? Cast<UGirlSaviorGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void UGirlSaviorUserSettingsWidget::SetStartOnReading(bool bReading)
{
    Current = bReading ? ESection::Reading : ESection::Screen;
}

void UGirlSaviorUserSettingsWidget::ReadDisplayValues()
{
    if (const auto* Settings = Preferences())
    {
        Mode = Settings->GetFullscreenMode();
        Resolution = Settings->GetScreenResolution();
    }
}

TSharedRef<SWidget> UGirlSaviorUserSettingsWidget::RebuildWidget()
{
    SAssignNew(Host, SBox);
    ReadDisplayValues();
    Render();
    return Host.ToSharedRef();
}

void UGirlSaviorUserSettingsWidget::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    Actions.Reset();
    Scroll.Reset();
    Host.Reset();
}

void UGirlSaviorUserSettingsWidget::NativeDestruct()
{
    if (auto* Settings = Preferences()) Settings->CancelVideoPreview(*this);
    bPreview = false;
    Super::NativeDestruct();
}

void UGirlSaviorUserSettingsWidget::SetFocusTo(FName Id)
{
    MenuUI::Focus(GetOwningPlayer(), Actions.FindRef(Id));
}

void UGirlSaviorUserSettingsWidget::FocusPrimary()
{
    if (bPreview) SetFocusTo(TEXT("Cancel"));
    else if (!Preferences()) SetFocusTo(TEXT("Back"));
    else SetFocusTo(FName(*FString::Printf(TEXT("Tab%d"), int32(Current))));
}

void UGirlSaviorUserSettingsWidget::AddAction(SVerticalBox& Stack, FName Id, const FText& Label,
    TFunction<void()> Action, bool bEnabled)
{
    auto Button = MenuUI::Action(Label, MoveTemp(Action), bEnabled);
    Actions.Add(Id, Button);
    Stack.AddSlot().AutoHeight().Padding(0,2)[Button];
}

void UGirlSaviorUserSettingsWidget::ChangeSection(ESection Section)
{
    Current = Section;
    Listening = NAME_None;
    Status = FText::GetEmpty();
    Render(FName(*FString::Printf(TEXT("Tab%d"), int32(Section))));
}

void UGirlSaviorUserSettingsWidget::Render(FName FocusId)
{
    const float PreviousOffset = Scroll && !FocusId.ToString().StartsWith(TEXT("Tab")) ? Scroll->GetScrollOffset() : 0.f;
    Actions.Reset();
    auto Body = SNew(SVerticalBox);
    auto Footer = SNew(SVerticalBox);
    auto Rows = SNew(SVerticalBox);
    Body->AddSlot().AutoHeight()[MenuUI::Text(LOCTEXT("Settings", "Настройки"), 28, MenuUI::Accent)];
    if (bPreview)
    {
        Rows->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this] {
            auto* Settings = Preferences();
            const int32 Seconds = Settings ? FMath::CeilToInt(Settings->GetVideoPreviewSecondsRemaining(*this)) : 0;
            return FText::Format(LOCTEXT("Countdown", "Сохранить изображение? Отмена через {0} с."), FText::AsNumber(Seconds));
        })];
        AddAction(*Footer, TEXT("Cancel"), LOCTEXT("Rollback", "Отменить"), [this] { Back(); });
        AddAction(*Footer, TEXT("Keep"), LOCTEXT("Keep", "Сохранить изображение"), [this] {
            if (auto* Settings = Preferences()) Settings->ConfirmVideoPreview(*this);
            bPreview = false;
            ReadDisplayValues();
            Render(TEXT("Apply"));
        });
    }
    else if (Preferences())
    {
        const FText Names[] = { LOCTEXT("Screen","Экран"), LOCTEXT("Sound","Звук"), LOCTEXT("Controls","Управление"), LOCTEXT("Read","Чтение") };
        auto Tabs = SNew(SUniformGridPanel).SlotPadding(FMargin(2));
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const ESection Section = static_cast<ESection>(Index);
            auto Tab = MenuUI::Action(Names[Index], [this, Section] { ChangeSection(Section); });
            if (Current == Section) Tab->SetBorderBackgroundColor(FLinearColor(.62f,.34f,.15f));
            Actions.Add(FName(*FString::Printf(TEXT("Tab%d"), Index)), Tab);
            Tabs->AddSlot(Index % 2, Index / 2)[Tab];
        }
        Body->AddSlot().AutoHeight().Padding(0,4)[Tabs];
        switch (Current)
        {
        case ESection::Screen: BuildScreen(*Rows); break;
        case ESection::Sound: BuildSound(*Rows); break;
        case ESection::Controls: BuildControls(*Rows); break;
        case ESection::Reading: BuildReading(*Rows); break;
        }
        AddAction(*Rows, TEXT("Reset"), LOCTEXT("Default","По умолчанию"), [this] { ResetSection(); });
        AddAction(*Footer, TEXT("Back"), LOCTEXT("Back","Назад"), [this] { Back(); });
    }
    else
    {
        Status = LOCTEXT("Unavailable","Не удалось загрузить настройки.");
        AddAction(*Footer, TEXT("Back"), LOCTEXT("Back","Назад"), [this] { Back(); });
    }
    SAssignNew(Scroll, SScrollBox);
    Scroll->AddSlot()[Rows];
    Body->AddSlot().FillHeight(1.f)[Scroll.ToSharedRef()];
    if (!Status.IsEmpty()) Body->AddSlot().AutoHeight()[MenuUI::Text(Status, 15, MenuUI::Accent)];
    Body->AddSlot().AutoHeight()[Footer];
    Host->SetContent(MenuUI::Panel(Body));
    Scroll->SetScrollOffset(PreviousOffset);
    if (!FocusId.IsNone()) SetFocusTo(FocusId);
}

void UGirlSaviorUserSettingsWidget::BuildScreen(SVerticalBox& Rows)
{
    auto* Settings = Preferences();
    const FText Modes[] = { LOCTEXT("Full","Полный экран"), LOCTEXT("Borderless","Окно без рамки"), LOCTEXT("Window","Окно") };
    AddAction(Rows, TEXT("Mode"), FText::Format(LOCTEXT("Mode","Режим экрана · {0}"), Modes[int32(Mode)]), [this] {
        Mode = static_cast<EWindowMode::Type>((int32(Mode) + 1) % 3);
        const auto Sizes = Preferences()->GetSupportedResolutions(Mode);
        if (!Sizes.IsEmpty() && !Sizes.Contains(Resolution)) Resolution = Sizes.Last();
        Render(TEXT("Mode"));
    });
    const auto Sizes = Settings->GetSupportedResolutions(Mode);
    AddAction(Rows, TEXT("Resolution"), FText::Format(LOCTEXT("Size","Разрешение · {0} × {1}"),
        FText::AsNumber(Resolution.X), FText::AsNumber(Resolution.Y)), [this, Sizes] {
        Resolution = Sizes[(Sizes.IndexOfByKey(Resolution) + 1) % Sizes.Num()];
        Render(TEXT("Resolution"));
    }, Mode != EWindowMode::WindowedFullscreen && !Sizes.IsEmpty());
    AddAction(Rows, TEXT("Apply"), LOCTEXT("ApplyVideo","Применить режим экрана"), [this] {
        bPreview = Preferences()->BeginVideoPreview(*this, Mode, Resolution, Status);
        Render(bPreview ? TEXT("Cancel") : TEXT("Apply"));
    });
    const FText Quality[] = { LOCTEXT("Low","Низкое"), LOCTEXT("Medium","Среднее"), LOCTEXT("High","Высокое"), LOCTEXT("Max","Максимальное") };
    const int32 Tier = Settings->GetOverallScalabilityLevel();
    AddAction(Rows, TEXT("Quality"), FText::Format(LOCTEXT("Quality","Качество · {0}"),
        (Tier >= 0 && Tier < 4) ? Quality[Tier] : LOCTEXT("Custom","Особое")), [this, Tier] {
        Preferences()->ApplyVisualQuality((FMath::Max(-1, Tier) + 1) % 4);
        Render(TEXT("Quality"));
    });
    const float Limit = Settings->GetFrameRateLimit();
    AddAction(Rows, TEXT("FPS"), FText::Format(LOCTEXT("FPS","Частота кадров · {0}"),
        Limit > 0 ? FText::AsNumber(Limit) : LOCTEXT("Unlimited","Без предела")), [this, Limit] {
        const float Limits[] = {30, 60, 90, 120, 144};
        float Next = 0;
        for (float Value : Limits) if (Value > Limit) { Next = Value; break; }
        Preferences()->ApplyFrameLimit(Next);
        Render(TEXT("FPS"));
    });
}

void UGirlSaviorUserSettingsWidget::BuildSound(SVerticalBox& Rows)
{
    const auto Audio = Preferences()->GetAudioOptions();
    auto Volume = [&](FName Id, FText Label, int32 FGirlSaviorAudioSettings::*Member)
    {
        AddAction(Rows, Id, FText::Format(LOCTEXT("Volume","{0} · {1}%"), Label, FText::AsNumber(Audio.*Member)), [this, Id, Member] {
            auto Values = Preferences()->GetAudioOptions();
            Values.*Member = Values.*Member >= 100 ? 0 : FMath::Min(100, Values.*Member + 10);
            Preferences()->SetAudioOptions(Values, GetWorld());
            Render(Id);
        });
    };
    Volume(TEXT("Overall"), LOCTEXT("Overall","Общая громкость"), &FGirlSaviorAudioSettings::Overall);
    Volume(TEXT("Music"), LOCTEXT("Music","Музыка"), &FGirlSaviorAudioSettings::Music);
    Volume(TEXT("Sfx"), LOCTEXT("Sfx","Эффекты"), &FGirlSaviorAudioSettings::Sfx);
}

void UGirlSaviorUserSettingsWidget::BuildReading(SVerticalBox& Rows)
{
    const auto Options = Preferences()->GetReadingOptions();
    auto AddReading = [&](FName Id, const FText& Label, TFunction<void(FGirlSaviorVisualNovelReadingOptions&)> Change)
    {
        AddAction(Rows, Id, Label, [this, Id, Change = MoveTemp(Change)] {
            auto Values = Preferences()->GetReadingOptions();
            Change(Values);
            Preferences()->SetReadingOptions(Values);
            Render(Id);
        });
    };
    AddReading(TEXT("Speed"), FText::Format(LOCTEXT("Speed","Скорость текста · {0} зн./с"), FText::AsNumber(Options.CharactersPerSecond)),
        [](auto& V) { V.CharactersPerSecond = V.CharactersPerSecond >= 120 ? 15 : FMath::Min(120, V.CharactersPerSecond + 15); });
    AddReading(TEXT("Delay"), FText::Format(LOCTEXT("Delay","Автопереход · {0} с"), FText::AsNumber(Options.AutoDelaySeconds)),
        [](auto& V) { V.AutoDelaySeconds = V.AutoDelaySeconds >= 4 ? .5f : FMath::Min(4.f, V.AutoDelaySeconds + .5f); });
    const auto BoolText = [](bool Value) { return Value ? LOCTEXT("Yes","Да") : LOCTEXT("No","Нет"); };
    AddReading(TEXT("Instant"), FText::Format(LOCTEXT("Instant","Текст сразу · {0}"), BoolText(Options.bInstantText)),
        [](auto& V) { V.bInstantText = !V.bInstantText; });
    AddReading(TEXT("Motion"), FText::Format(LOCTEXT("Motion","Меньше движения · {0}"), BoolText(Options.bReducedMotion)),
        [](auto& V) { V.bReducedMotion = !V.bReducedMotion; });
}

void UGirlSaviorUserSettingsWidget::BuildControls(SVerticalBox& Rows)
{
    for (const auto& Binding : Preferences()->GetEditableBindings())
    {
        const FName Id = Binding.Id;
        const FKey* Draft = DraftKeys.Find(Id);
        const FText Value = Listening == Id ? LOCTEXT("Waiting","Нажмите клавишу…") : (Draft ? *Draft : Binding.Key).GetDisplayName();
        AddAction(Rows, Id, FText::Format(LOCTEXT("Binding","{0} · {1}"), Binding.Label, Value), [this, Id] {
            Listening = Id;
            Status = LOCTEXT("PressKey","Нажмите клавишу или кнопку мыши. Esc отменяет назначение.");
            Render(Id);
        });
    }
    AddAction(Rows, TEXT("ApplyKeys"), LOCTEXT("ApplyKeys","Применить клавиши"), [this] {
        if (Preferences()->ApplyBindings(DraftKeys, Status))
        {
            DraftKeys.Reset();
            Status = LOCTEXT("AppliedKeys","Клавиши сохранены.");
        }
        Render(TEXT("ApplyKeys"));
    }, !DraftKeys.IsEmpty());
}

void UGirlSaviorUserSettingsWidget::CaptureKey(FKey Key)
{
    const FName Id = Listening;
    Listening = NAME_None;
    Status = FText::GetEmpty();
    if (Key != EKeys::Escape) DraftKeys.Add(Id, Key);
    Render(Id);
}

void UGirlSaviorUserSettingsWidget::ResetSection()
{
    auto* Settings = Preferences();
    Status = FText::GetEmpty();
    switch (Current)
    {
    case ESection::Screen:
    {
        const auto* Defaults = GetDefault<UGirlSaviorGameUserSettings>();
        Mode = Defaults->GetFullscreenMode();
        Resolution = UGameUserSettings::GetDefaultResolution();
        const auto Sizes = Settings->GetSupportedResolutions(Mode);
        if (Resolution.GetMin() <= 0) Resolution = Sizes.IsEmpty() ? Settings->GetScreenResolution() : Sizes.Last();
        Settings->ApplyFrameLimit(Defaults->GetFrameRateLimit());
        Settings->ApplyVisualQuality(3);
        Status = LOCTEXT("ApplyDefaults","Нажмите «Применить режим экрана», чтобы проверить изображение.");
        break;
    }
    case ESection::Reading: Settings->SetReadingOptions({}); break;
    case ESection::Sound: Settings->SetAudioOptions({}, GetWorld()); break;
    case ESection::Controls:
        for (const auto& Binding : Settings->GetEditableBindings()) DraftKeys.Add(Binding.Id, Binding.DefaultKey);
        Status = LOCTEXT("ApplyDefaultsKeys","Нажмите «Применить клавиши», чтобы сохранить назначения.");
        break;
    }
    Render(TEXT("Reset"));
}

void UGirlSaviorUserSettingsWidget::Back()
{
    if (!Listening.IsNone()) { CaptureKey(EKeys::Escape); return; }
    if (bPreview)
    {
        Preferences()->CancelVideoPreview(*this);
        bPreview = false;
        ReadDisplayValues();
        Render(TEXT("Apply"));
        return;
    }
    OnBack.ExecuteIfBound();
}

FReply UGirlSaviorUserSettingsWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (!Listening.IsNone())
    {
        if (!Event.IsRepeat()) CaptureKey(Event.GetKey());
        return FReply::Handled();
    }
    if (Event.GetKey() == EKeys::Escape)
    {
        if (!Event.IsRepeat()) Back();
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

FReply UGirlSaviorUserSettingsWidget::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
    if (!Listening.IsNone())
    {
        CaptureKey(Event.GetEffectingButton());
        return FReply::Handled();
    }
    return Super::NativeOnPreviewMouseButtonDown(Geometry, Event);
}

void UGirlSaviorUserSettingsWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    if (bPreview && Preferences()->GetVideoPreviewSecondsRemaining(*this) <= 0)
    {
        bPreview = false;
        ReadDisplayValues();
        Status = LOCTEXT("RolledBack","Прежнее изображение восстановлено.");
        Render(TEXT("Apply"));
    }
}
#undef LOCTEXT_NAMESPACE
