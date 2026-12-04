#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/GirlSaviorExpeditionCheckpointScheduling.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCheckpointSchedulingTest, "GirlSavior.Expedition.Checkpoint.Scheduling",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCheckpointSchedulingTest::RunTest(const FString& Parameters)
{
    using ETrigger = EGirlSaviorExpeditionCheckpointTrigger;
    using GirlSavior::ExpeditionCheckpoint::SelectUpdateCheckpoint;
    TestFalse(TEXT("Terminal arbitration suppresses every checkpoint"), SelectUpdateCheckpoint(false, true, true, true).IsSet());
    TestTrue(TEXT("A completed objective coalesces a new room entry"),
        SelectUpdateCheckpoint(true, true, false, true).Get(ETrigger::InitialLaunch) == ETrigger::ObjectiveCompleted);
    TestTrue(TEXT("A requested portal start coalesces a new room entry"),
        SelectUpdateCheckpoint(true, false, true, true).Get(ETrigger::InitialLaunch) == ETrigger::BeforeRescueActivation);
    TestTrue(TEXT("An ordinary eligible arrival remains an entry checkpoint"),
        SelectUpdateCheckpoint(true, false, false, true).Get(ETrigger::InitialLaunch) == ETrigger::FirstRoomEntry);
    TestFalse(TEXT("An update without an eligible transition writes nothing"), SelectUpdateCheckpoint(true, false, false, false).IsSet());
    return true;
}

#endif
