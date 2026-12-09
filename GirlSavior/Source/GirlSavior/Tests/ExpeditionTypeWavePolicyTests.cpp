#if WITH_DEV_AUTOMATION_TESTS

#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionTypeWaveTest,
    "GirlSavior.Expeditions.TypeProfiles.WaveGroupMinimum",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionTypeWaveTest::RunTest(const FString& Parameters)
{
    using FEncounter = AGirlSaviorCombatEncounter;
    TestTrue(TEXT("Legacy waves may use the only valid slot"), FEncounter::MeetsWaveGroupMinimum(1, 4, 1, false));
    TestTrue(TEXT("An introduction still spawns alone"), FEncounter::MeetsWaveGroupMinimum(1, 4, 3, true));
    TestTrue(TEXT("A top-up uses the remaining budget"), FEncounter::MeetsWaveGroupMinimum(2, 2, 3, false));
    TestFalse(TEXT("Blocked geometry cannot shrink a full-budget group below minimum"), FEncounter::MeetsWaveGroupMinimum(2, 4, 3, false));
    TestFalse(TEXT("An incomplete top-up cannot commit"), FEncounter::MeetsWaveGroupMinimum(1, 2, 3, false));
    TestFalse(TEXT("An empty group cannot commit"), FEncounter::MeetsWaveGroupMinimum(0, 0, 1, false));
    return true;
}

#endif
