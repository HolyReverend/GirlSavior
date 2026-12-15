#pragma once

#include "CoreMinimal.h"

class STextBlock;
class UWidgetComponent;

namespace GirlSavior::Gallery
{
enum class EPhase : uint8;
struct FView;

struct FDisplay
{
    bool Install(AActor& Owner, int32 Tier);
    void Apply(const FView& View);

private:
    struct FSign
    {
        TWeakObjectPtr<UWidgetComponent> Surface;
        TWeakPtr<STextBlock> Label;

        bool Mount(AActor& Owner, FVector Center, FVector2D SizeCm, FLinearColor Ink);
        void Write(const FText& Text);
    };

    FSign Clock;
    FSign Progress;
    FSign Notice;
    FSign ShutterLabel;
    TWeakObjectPtr<UWidgetComponent> Lamps;
    TWeakObjectPtr<UWidgetComponent> Apron;
    TWeakObjectPtr<UWidgetComponent> Glint;
    int32 LastSignalFrame = INDEX_NONE;
    int32 LastCompletedPairs = INDEX_NONE;
    int32 LastMissMask = INDEX_NONE;
    int32 LastSeconds = INDEX_NONE;
    int32 LastScore = INDEX_NONE;
    TOptional<EPhase> LastPhase;
    int32 LastPair = INDEX_NONE;
    bool bLastClosedHit = false;
};
}
