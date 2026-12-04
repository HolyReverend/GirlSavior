#if WITH_DEV_AUTOMATION_TESTS

#include "Expeditions/GirlSaviorExpeditionCheckpointArrival.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCheckpointArrivalTest, "GirlSavior.Expeditions.Checkpoints.DirectionalArrival",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCheckpointArrivalTest::RunTest(const FString& Parameters)
{
    using GirlSavior::ExpeditionCheckpoint::CrossesEntryThreshold;
    const FVector Plane(0, 0, 0);
    const FVector Inward = FVector::ForwardVector;
    TestTrue(TEXT("Arrival crosses the opening into the receiving side"),
        CrossesEntryThreshold(FVector(-180, 20, 95), FVector(190, 25, 95), Plane, Inward, 160));
    TestTrue(TEXT("A movement can finish between two room volumes"),
        CrossesEntryThreshold(FVector(-50, 0, 95), FVector(2, 0, 95), Plane, Inward, 160));
    TestFalse(TEXT("Leaving uses the reciprocal opening, not this opening"),
        CrossesEntryThreshold(FVector(190, 0, 95), FVector(-180, 0, 95), Plane, Inward, 160));
    TestFalse(TEXT("A segment past the opening's side does not count"),
        CrossesEntryThreshold(FVector(-180, 300, 95), FVector(190, 300, 95), Plane, Inward, 160));
    TestFalse(TEXT("Repeated observations on the receiving side cannot trigger arrival"),
        CrossesEntryThreshold(FVector(5, 0, 95), FVector(310, 0, 95), Plane, Inward, 160));
    return true;
}

#endif
