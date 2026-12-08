#pragma once

#include "Blueprint/UserWidget.h"
#include "Core/GirlSaviorGameUserSettings.h"
#include "GirlSaviorUserSettingsWidget.generated.h"

class SBox;
class SScrollBox;

UCLASS()
class GIRLSAVIOR_API UGirlSaviorUserSettingsWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetStartOnReading(bool bReading);
    void FocusPrimary();
    FSimpleDelegate OnBack;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
    enum class ESection { Screen, Sound, Controls, Reading };
    void Render(FName FocusId = NAME_None);
    void ResetSection();
    void ChangeSection(ESection Section);
    void Back();
    void CaptureKey(FKey Key);
    void SetFocusTo(FName Id);
    void AddAction(class SVerticalBox& Stack, FName Id, const FText& Label, TFunction<void()> Action, bool bEnabled = true);
    void BuildScreen(class SVerticalBox& Stack);
    void BuildSound(class SVerticalBox& Stack);
    void BuildReading(class SVerticalBox& Stack);
    void BuildControls(class SVerticalBox& Stack);
    void ReadDisplayValues();
    UGirlSaviorGameUserSettings* Preferences() const;
    ESection Current = ESection::Screen;
    EWindowMode::Type Mode = EWindowMode::Windowed;
    FIntPoint Resolution = FIntPoint::ZeroValue;
    TMap<FName,FKey> DraftKeys;
    FName Listening;
    FText Status;
    bool bPreview = false;
    TSharedPtr<SBox> Host;
    TSharedPtr<SScrollBox> Scroll;
    TMap<FName, TSharedPtr<SWidget>> Actions;
};
