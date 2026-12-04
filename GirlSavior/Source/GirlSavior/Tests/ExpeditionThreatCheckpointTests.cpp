#if WITH_DEV_AUTOMATION_TESTS

#include "Enemies/GirlSaviorStonebreakerAttacks.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionStonebreakerCheckpointTest,
    "GirlSavior.Expedition.Checkpoint.StonebreakerLockedFan",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionStonebreakerCheckpointTest::RunTest(const FString& Parameters)
{
    using GirlSavior::Stonebreaker::FClippedFan;
    const FVector Origin(80.0, 40.0, 3.0);
    const FVector Heading = FVector::ForwardVector;
    const auto Clear = [](const FVector&, const FVector&, float LimitCm) { return LimitCm; };
    const auto PartlyObstructed = [](const FVector&, const FVector& Direction, float LimitCm)
    {
        return Direction.Y > 0.0 ? 50.f : LimitCm;
    };
    const auto Eligible = [](const FVector&, const FVector&) { return true; };
    const auto Locked = FClippedFan::Build(Origin, Heading, 60.f, 300.f, PartlyObstructed);
    const TArray<float> SavedReach = Locked.CaptureWedgeReachCm();

    auto Restored = FClippedFan::Build(Origin, Heading, 60.f, 300.f, Clear);
    TestTrue(TEXT("Restore the fan at the original pose"), Restored.TryApplyWedgeReachCm(SavedReach));
    TestTrue(TEXT("The wedge reaches round-trip"), Restored.CaptureWedgeReachCm() == SavedReach);
    const auto Refreshed = FClippedFan::Build(Origin, Heading, 60.f, 300.f, Clear, &Restored);
    TestFalse(TEXT("Newly open cover does not expand the locked fan"),
        Refreshed.OverlapsCapsule(Origin + FVector(100.0, 45.0, 0.0), 10.f, Eligible));
    TestTrue(TEXT("The unobstructed side still threatens the same space"),
        Refreshed.OverlapsCapsule(Origin + FVector(100.0, -45.0, 0.0), 10.f, Eligible));

    TArray<float> InvalidReach = SavedReach;
    InvalidReach.Last() = 301.f;
    TestFalse(TEXT("Invalid reach is rejected"), Restored.TryApplyWedgeReachCm(InvalidReach));
    TestTrue(TEXT("Invalid reach leaves the previously applied geometry intact"),
        Restored.CaptureWedgeReachCm() == SavedReach);
    return true;
}

#endif
