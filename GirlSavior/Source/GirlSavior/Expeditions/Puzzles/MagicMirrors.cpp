#include "Expeditions/Puzzles/MagicMirrors.h"

namespace GirlSavior::Mirrors
{
int32 TierForVariant(FName Variant)
{
    if (Variant == TEXT("Runtime.MagicMirrors") || Variant == TEXT("Runtime.Transit.MagicMirrors")) { return 1; }
    if (Variant == TEXT("Runtime.MagicMirrorsII") || Variant == TEXT("Runtime.Transit.MagicMirrorsII")) { return 2; }
    if (Variant == TEXT("Runtime.MagicMirrorsIII") || Variant == TEXT("Runtime.Transit.MagicMirrorsIII")) { return 3; }
    return 0;
}

bool IsValidPose(int32 Tier, uint8 Pose)
{
    if (Tier == 1) { return Pose < 4; }
    if (Tier == 2) { return Pose < 8 && (Pose & 5) != 5; }
    return Tier == 3 && Pose < 8;
}

int32 Detent(int32 Tier, uint8 Pose, int32 Frame)
{
    if (Tier == 2 && Frame == 0 && (Pose & 4)) { return 2; }
    return (Pose >> Frame) & 1;
}

uint8 AfterAction(int32 Tier, uint8 Pose, int32 Action)
{
    if (Action == FrameCount(Tier)) { return 0; }
    if (Action < 0 || Action > FrameCount(Tier)) { return Pose; }
    if (Tier == 2 && Action == 0)
    {
        constexpr uint8 Next[] = {1, 4, 0};
        return (Pose & 2) | Next[Detent(Tier, Pose, 0)];
    }
    return Pose ^ (1 << Action);
}

bool FOptics::Hits(ENode Target) const
{
    return Rays.ContainsByPredicate([Target](const FRay& Ray) { return Ray.To == Target; });
}

bool FOptics::IsSolved(int32 Tier) const
{
    return Top == ESign::Circle && (Tier != 3 || Bottom == ESign::Triangle);
}

FOptics Trace(int32 Tier, uint8 Pose)
{
    using enum ENode;
    FOptics Result;
    if (!IsValidPose(Tier, Pose)) { return Result; }
    const auto Send = [&Result](ENode From, ENode To, ESign Sign, bool bFocused)
    {
        Result.Rays.Add(FRay{From, To, Sign, bFocused});
        if (To == Top) { Result.Top = Sign; }
        if (To == Bottom) { Result.Bottom = Sign; }
    };
    Send(CircleLamp, A, ESign::Circle, true);
    if (Tier < 3)
    {
        const int32 Angle = Detent(Tier, Pose, 0);
        if (Angle < Tier) { Send(A, Angle == 0 ? Dummy : Absorber, ESign::Circle, false); }
        else
        {
            Send(A, B, ESign::Circle, true);
            Send(B, Pose & 2 ? Top : Vase, ESign::Circle, (Pose & 2) != 0);
        }
        return Result;
    }
    Send(TriangleLamp, A, ESign::Triangle, true);
    const bool bAligned = (Pose & 1) != 0;
    const ESign Upper = bAligned ? ESign::Circle : ESign::Triangle;
    const ESign Lower = bAligned ? ESign::Triangle : ESign::Circle;
    Send(A, B, Upper, bAligned);
    Send(A, C, Lower, bAligned);
    Send(B, Pose & 2 ? Dummy : Top, Upper, bAligned && !(Pose & 2));
    Send(C, Pose & 4 ? Bottom : Vase, Lower, bAligned && (Pose & 4));
    return Result;
}

float FrameYaw(int32 Tier, int32 Frame, int32 Angle)
{
    // Bisect the two legs and keep the marked face toward the camera, including a dark preset.
    const ENode Pivot = static_cast<ENode>(Frame);
    const FVector Origin = Anchor(Tier, Pivot);
    const FVector Incident = (Origin - Anchor(Tier, Frame == 0 ? ENode::CircleLamp : ENode::A)).GetSafeNormal();
    uint8 Pose = Frame == 0 || Tier == 3 ? 0 : Tier == 2 ? 4 : 1;
    for (int32 Step = 0; Step < Angle; ++Step) { Pose = AfterAction(Tier, Pose, Frame); }
    const FOptics Projection = Trace(Tier, Pose);
    for (const FRay& Ray : Projection.Rays)
    {
        if (Ray.From != Pivot || (Frame == 0 && Ray.Sign != ESign::Circle)) { continue; }
        const FVector Outgoing = (Anchor(Tier, Ray.To) - Origin).GetSafeNormal();
        const FVector Normal = Incident - Outgoing;
        if (Normal.IsNearlyZero()) { return 180.f; }
        return float((Normal.X > 0. ? -Normal : Normal).Rotation().Yaw);
    }
    return 180.f;
}

FVector Anchor(int32 Tier, ENode Node)
{
    using enum ENode;
    const bool bDual = Tier == 3;
    switch (Node)
    {
    case A: return bDual ? FVector::ZeroVector : FVector(-174, 60, 0);
    case B: return bDual ? FVector(335, 0, 0) : FVector(195, 60, 0);
    case C: return { -335, 0, 0 };
    case CircleLamp: return bDual ? FVector(0, -425, 0) : FVector(-174, -385, 0);
    case TriangleLamp: return {0, 425, 0};
    case Top: return {bDual ? 335. : 195., 425, 0};
    case Bottom: return {-335, 425, 0};
    case Dummy: return bDual ? FVector(335, -425, 0) : FVector(-420, 345, 0);
    case Vase: return bDual ? FVector(-335, -425, 0) : FVector(195, -385, 0);
    case Absorber: return {-174, 425, 0};
    case Reset: return bDual ? FVector(-175, -220, 0) : FVector(-415, -215, 0);
    case Reward: return bDual ? FVector(0, 680, 0) : FVector(452, 292, 0);
    }
    return FVector::ZeroVector;
}
}
