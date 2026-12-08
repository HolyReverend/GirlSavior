#pragma once

#include "CoreMinimal.h"

enum class EGirlSaviorVisualNovelAction : uint8
{
    Advance, SelectChoice, Complete, OpenMenu, OpenHistory, OpenSettings, HidePanel, Back,
    ToggleAuto, ToggleSkip, SaveAndReturn, SaveAndOpenMainMenu, SaveAndQuit, RequestDiscard, ConfirmDiscard, ConfirmSave, Retry,
    ToggleInstantText, ToggleReducedMotion, CycleTextSpeed, CycleAutoDelay
};

enum class EGirlSaviorVisualNovelOverlay : uint8
{
    Reader, Menu, History, Settings, Hidden, ConfirmDiscard, ConfirmReplace, SaveError
};

struct FGirlSaviorVisualNovelChoiceView
{
    FName Id;
    FText Text;
};

struct FGirlSaviorVisualNovelReadingOptions
{
    int32 CharactersPerSecond = 45;
    float AutoDelaySeconds = 1.5f;
    bool bInstantText = false;
    bool bReducedMotion = false;
};

struct FGirlSaviorVisualNovelView
{
    FName SpeakerId;
    FName LineId;
    FText Speaker;
    FText VisibleText;
    FText Status;
    TArray<FGirlSaviorVisualNovelChoiceView> Choices;
    TArray<FText> History;
    FGirlSaviorVisualNovelReadingOptions Options;
    EGirlSaviorVisualNovelOverlay Overlay = EGirlSaviorVisualNovelOverlay::Reader;
    uint32 FocusRevision = 0;
    float HeroFocus = 0.f;
    float LioraFocus = 0.f;
    bool bCanComplete = false;
    bool bCanAdvance = true;
    bool bAuto = false;
    bool bSkip = false;
    bool bCanBackFromError = false;
};
