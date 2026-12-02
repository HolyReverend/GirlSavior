#if WITH_DEV_AUTOMATION_TESTS

#include "Enemies/GirlSaviorStonebreakerAttacks.h"
#include "Misc/AutomationTest.h"

namespace
{
using namespace GirlSavior::Stonebreaker;

float OpenFloor(const FVector&, const FVector&, float LimitCm)
{
    return LimitCm;
}

bool EligibleContact(const FVector&, const FVector&)
{
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorStonebreakerAttackRangeTest, "GirlSavior.EliteHunt.Stonebreaker.AttackRange",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorStonebreakerAttackRangeTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("A target exactly at 260 cm admits Slab Strike"), SelectAttack(260.f, 260.f, 500.f) == EAttack::Slab);
    TestTrue(TEXT("A target just beyond 260 cm admits Stone Wave"), SelectAttack(260.01f, 260.f, 500.f) == EAttack::Wave);
    TestTrue(TEXT("A target exactly at 500 cm admits Stone Wave"), SelectAttack(500.f, 260.f, 500.f) == EAttack::Wave);
    TestTrue(TEXT("A target beyond 500 cm is out of attack range"), SelectAttack(500.01f, 260.f, 500.f) == EAttack::None);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorStonebreakerSlabFootprintTest, "GirlSavior.EliteHunt.Stonebreaker.SlabFootprint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorStonebreakerSlabFootprintTest::RunTest(const FString& Parameters)
{
    const FClippedFan Slab = FClippedFan::Build(FVector(10, 20, 50), FVector::ForwardVector, 55.f, 280.f, OpenFloor);
    TestTrue(TEXT("The outer arc can overlap a capsule whose center is outside the strike"),
        Slab.OverlapsCapsule(FVector(300, 20, 100), 12.f, EligibleContact));
    TestFalse(TEXT("The strike heading stays fixed as the hero moves behind the committed origin"),
        Slab.OverlapsCapsule(FVector(-180, 20, 100), 34.f, EligibleContact));
    TestFalse(TEXT("The world eligibility check can reject a horizontally overlapping airborne capsule"),
        Slab.OverlapsCapsule(FVector(200, 20, 250), 34.f, [](const FVector& FloorPoint, const FVector& CapsuleCenter)
        {
            return CapsuleCenter.Z - FloorPoint.Z <= 100.0;
        }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorStonebreakerWaveCoverTest, "GirlSavior.EliteHunt.Stonebreaker.WaveCover",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorStonebreakerWaveCoverTest::RunTest(const FString& Parameters)
{
    const auto Column = [](const FVector&, const FVector& UnitDirection, float LimitCm)
    {
        return UnitDirection.X > 0.99 ? FMath::Min(200.f, LimitCm) : LimitCm;
    };
    const FClippedFan Locked = FClippedFan::Build(FVector::ZeroVector, FVector::ForwardVector, 180.f, 500.f, Column);
    const FClippedFan Opened = FClippedFan::Build(FVector(50, 0, 0), FVector::RightVector, 55.f, 600.f, OpenFloor, &Locked);
    auto CrossedByCrest = [](const FClippedFan& Fan, const FVector& Center)
    {
        return Fan.SweepCrestAgainstCapsule(Center, Center, 12.f, 130.f, 460.f, 40.f, EligibleContact);
    };
    TestFalse(TEXT("The column shadow remains protected after the blocker opens"), CrossedByCrest(Opened, FVector(300, 0, 100)));
    TestTrue(TEXT("The crest continues around the column"), CrossedByCrest(Opened, FVector(300, 150, 100)));

    const FClippedFan PreviouslyOpen = FClippedFan::Build(FVector::ZeroVector, FVector::ForwardVector, 180.f, 500.f, OpenFloor);
    TestTrue(TEXT("An open direction is initially dangerous"), CrossedByCrest(PreviouslyOpen, FVector(300, 0, 100)));
    const FClippedFan NewlyBlocked = FClippedFan::Build(FVector::ZeroVector, FVector::ForwardVector, 180.f, 500.f, Column, &PreviouslyOpen);
    TestFalse(TEXT("A newly closed blocker shortens danger"), CrossedByCrest(NewlyBlocked, FVector(300, 0, 100)));
    bool bSawClippedArc = false;
    for (const FLineSegment& Segment : NewlyBlocked.GetArcSegments(500.f))
    {
        const FVector Midpoint = (Segment.Start + Segment.End) * 0.5;
        if (Midpoint.GetSafeNormal2D().X > 0.99)
        {
            bSawClippedArc = true;
            TestTrue(TEXT("The outer warning respects the same cover shadow"), Midpoint.Size2D() <= 200.0);
        }
    }
    TestTrue(TEXT("The cover shadow has a visible clipped boundary"), bSawClippedArc);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorStonebreakerWaveSweepTest, "GirlSavior.EliteHunt.Stonebreaker.WaveSweep",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorStonebreakerWaveSweepTest::RunTest(const FString& Parameters)
{
    const FClippedFan Wave = FClippedFan::Build(FVector::ZeroVector, FVector::ForwardVector, 180.f, 500.f, OpenFloor);
    TestTrue(TEXT("An inward dash can cross the crest between two disjoint samples"),
        Wave.SweepCrestAgainstCapsule(FVector(450, 15, 100), FVector(70, 15, 100), 34.f, 130.f, 460.f, 40.f, EligibleContact));
    TestFalse(TEXT("Crossing a radius before the crest reaches it never applies damage"),
        Wave.SweepCrestAgainstCapsule(FVector(200, 0, 100), FVector(560, 0, 100), 10.f, 130.f, 460.f, 40.f, EligibleContact));
    TestTrue(TEXT("An exact outer-edge tangency is contact"),
        Wave.SweepCrestAgainstCapsule(FVector(-40, 180, 100), FVector(360, 180, 100), 10.f, 130.f, 130.f, 40.f, EligibleContact));
    TestFalse(TEXT("A path beyond the outer edge stays clear"),
        Wave.SweepCrestAgainstCapsule(FVector(0, 180.1, 100), FVector(360, 180.1, 100), 10.f, 130.f, 130.f, 40.f, EligibleContact));
    TestFalse(TEXT("An airborne dash can be rejected at swept contacts"),
        Wave.SweepCrestAgainstCapsule(FVector(450, 15, 250), FVector(70, 15, 250), 34.f, 130.f, 460.f, 40.f,
            [](const FVector& FloorPoint, const FVector& CapsuleCenter)
            {
                return CapsuleCenter.Z - FloorPoint.Z <= 100.0;
            }));
    return true;
}

#endif
