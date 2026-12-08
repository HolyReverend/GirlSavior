#pragma once

#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Story/GirlSaviorVisualNovelView.h"
#include "GirlSaviorVisualNovelWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UScrollBox;
class UTextBlock;
class UTexture2D;
class UVerticalBox;

DECLARE_DELEGATE_TwoParams(FGirlSaviorVisualNovelWidgetAction, EGirlSaviorVisualNovelAction, FName);

UCLASS()
class UGirlSaviorVisualNovelButton : public UButton
{
    GENERATED_BODY()

public:
    void BindAction(FSimpleDelegate Action);

private:
    FSimpleDelegate OnActivate;
    bool bPressedHere = false;
    UFUNCTION() void RememberPress();
    UFUNCTION() void ActivateAfterPress();
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API UGirlSaviorVisualNovelWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void ShowRingHandoverContext() { bShowRingHandover = true; }
    void SetPortraitAssets(UTexture2D* Background, UTexture2D* HeroPortrait, UTexture2D* LioraPortrait);
    void Refresh(const FGirlSaviorVisualNovelView& View);
    void FocusPrimary();
    void FocusMenuSettings();
    bool HasReaderLayout() const { return Dialogue != nullptr && Controls != nullptr && ModalActions != nullptr; }
    FGirlSaviorVisualNovelWidgetAction OnAction;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply NativeOnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
    bool bShowRingHandover = false;
    void UpdateArtwork();
    void BuildActions();
    UGirlSaviorVisualNovelButton* AddAction(UPanelWidget& Parent, FName Name, const FText& Label,
        EGirlSaviorVisualNovelAction Action, FName Choice = NAME_None);

    UPROPERTY(Transient) TObjectPtr<UTexture2D> BackgroundTexture;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> HeroTexture;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> LioraTexture;
    UPROPERTY(Transient) TObjectPtr<UImage> BackgroundImage;
    UPROPERTY(Transient) TObjectPtr<UImage> HeroImage;
    UPROPERTY(Transient) TObjectPtr<UImage> LioraImage;
    UPROPERTY(Transient) TObjectPtr<UWidget> DialogueLayer;
    UPROPERTY(Transient) TObjectPtr<UBorder> ModalLayer;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Speaker;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Dialogue;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ReaderStatus;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ModalTitle;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ModalStatus;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> Answers;
    UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Controls;
    UPROPERTY(Transient) TObjectPtr<UScrollBox> ModalActions;
    UPROPERTY(Transient) TMap<FName, TObjectPtr<UGirlSaviorVisualNovelButton>> Buttons;
    TWeakObjectPtr<UWidget> Primary;
    TWeakObjectPtr<UWidget> ShortcutPriorFocus;
    FGirlSaviorVisualNovelView Current;
    FKey ShortcutKey;
    bool bHasView = false;
    bool bHiddenPointerDown = false;
};
