#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Rooms/GirlSaviorPassageCrossing.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorPassageCrossingTest,
    "GirlSavior.Expeditions.Passage.TrailingCapsule",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorPassageCrossingTest::RunTest(const FString& Parameters)
{
    GirlSavior::Passage::FCrossing Crossing;
    auto Sample = [&](double From, double To) { return Crossing.Observe(From, To, 34., 20.); };
    TestFalse(TEXT("Standing inside is not an entrance"), Sample(70., 80.));
    TestFalse(TEXT("The centre can stop past the plane"), Sample(-1., 15.));
    TestFalse(TEXT("Tangency keeps the gate open"), Sample(15., 54.));
    TestFalse(TEXT("Backing away cancels the entry"), Sample(54., -1.));
    TestTrue(TEXT("A dash can clear the entire trigger in one frame"), Sample(-2., 90.));
    TestFalse(TEXT("No duplicate completion"), Sample(90., 96.));
    TestFalse(TEXT("Rapid return"), Sample(96., -5.));
    TestFalse(TEXT("Cross again"), Sample(-5., 30.));
    TestTrue(TEXT("Only the trailing edge commits"), Sample(30., 54.1));
    return true;
}
#endif
