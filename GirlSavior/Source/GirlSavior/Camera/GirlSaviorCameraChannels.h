#pragma once

#include "Engine/EngineTypes.h"

class UPrimitiveComponent;
struct FHitResult;

namespace GirlSaviorCamera
{
inline constexpr ECollisionChannel OcclusionChannel = ECC_GameTraceChannel1;
inline const FName FadeParentTag(TEXT("CameraFadeParent"));
inline const FName FadePanelTag(TEXT("CameraFadePanel"));

enum class EOcclusionSample : uint8 { BodyOrWarning, WallOnly };

UPrimitiveComponent* ResolveForegroundFadeTarget(const FHitResult& Hit, const FVector& CameraWorld,
    const FVector& HeroWorld, EOcclusionSample Sample);
}
