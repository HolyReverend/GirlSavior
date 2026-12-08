#pragma once

#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace GirlSavior::MenuUI
{
inline const FLinearColor Surface(.075f,.024f,.036f,1.f);
inline const FLinearColor Accent(.95f,.65f,.30f,1.f);

inline TSharedRef<STextBlock> Text(const FText& Value, int32 Size = 18, FLinearColor Color = FLinearColor::White)
{
    return SNew(STextBlock).Text(Value).AutoWrapText(true).ColorAndOpacity(Color)
        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size));
}

inline TSharedRef<SButton> Action(const FText& Label, TFunction<void()> Callback, bool bEnabled = true)
{
    return SNew(SButton).IsEnabled(bEnabled).ContentPadding(FMargin(12,5))
        .ButtonColorAndOpacity(FLinearColor(.32f,.16f,.19f)).HAlign(HAlign_Left)
        .OnClicked_Lambda([Callback = MoveTemp(Callback)] { Callback(); return FReply::Handled(); })
        [Text(Label)];
}

inline TSharedRef<SWidget> Panel(TSharedRef<SWidget> Body)
{
    return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(FLinearColor(.016f,.009f,.014f,.91f)).Padding(FMargin(16))
        .HAlign(HAlign_Center).VAlign(VAlign_Fill)
        [SNew(SBox).MaxDesiredWidth(690.f).MinDesiredWidth(360.f)
            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor(Surface).Padding(FMargin(18,12))[Body]]];
}

inline void Focus(APlayerController* Player, const TSharedPtr<SWidget>& Target)
{
    if (Player && Target && FSlateApplication::IsInitialized())
    {
        FSlateApplication::Get().SetUserFocus(Player->GetLocalPlayer() ? Player->GetLocalPlayer()->GetControllerId() : 0,
            Target, EFocusCause::Navigation);
    }
}
}
