#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::Mirrors
{
enum class ENode : uint8
{
    A, B, C, CircleLamp, TriangleLamp, Top, Bottom, Dummy, Vase, Absorber, Reset, Reward
};
enum class ESign : uint8 { None, Circle, Triangle };

struct FRay
{
    ENode From;
    ENode To;
    ESign Sign;
    bool bFocused;
    bool operator==(const FRay&) const = default;
};

struct FOptics
{
    TArray<FRay, TInlineAllocator<6>> Rays;
    ESign Top = ESign::None;
    ESign Bottom = ESign::None;
    bool Hits(ENode Target) const;
    bool IsSolved(int32 Tier) const;
};

int32 TierForVariant(FName Variant);
inline int32 FrameCount(int32 Tier) { return Tier == 3 ? 3 : 2; }
inline int32 DetentCount(int32 Tier, int32 Frame) { return Tier == 2 && Frame == 0 ? 3 : 2; }
int32 Detent(int32 Tier, uint8 Pose, int32 Frame);
bool IsValidPose(int32 Tier, uint8 Pose);
uint8 AfterAction(int32 Tier, uint8 Pose, int32 Action);
FOptics Trace(int32 Tier, uint8 Pose);

// Local +X is up the board, +Y is screen right. The assembly faces the fixed expedition camera.
inline const FRotator BoardRotation(0, 45, 0);
FVector Anchor(int32 Tier, ENode Node);
float FrameYaw(int32 Tier, int32 Frame, int32 Angle);
inline ENode ActionNode(int32 Tier, int32 Index)
{
    return Index == FrameCount(Tier) ? ENode::Reset : static_cast<ENode>(Index);
}
}
