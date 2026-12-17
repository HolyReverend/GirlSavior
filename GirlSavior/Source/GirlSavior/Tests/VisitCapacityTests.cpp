#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorCampaignSlotStorage.h"

namespace GirlSavior::Visits::Tests
{
bool RunCapacityCases(IGirlSaviorCampaignSlotStorage& Storage, const FString& Prefix, FGuid CampaignId,
    bool bWrite, FString& OutEvidence);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitCapacityTest, "GirlSavior.Campaign.Visits.Capacity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitCapacityTest::RunTest(const FString& Parameters)
{
    const FGuid CampaignId = FGuid::NewGuid();
    const FString Prefix = TEXT("E1_CampaignTest_") + CampaignId.ToString(EGuidFormats::Digits);
    const auto Storage = MakeGirlSaviorMemoryCampaignSlotStorage();
    FString Evidence;
    const bool bPassed = GirlSavior::Visits::Tests::RunCapacityCases(*Storage, Prefix, CampaignId, true, Evidence);
    return TestTrue(*Evidence, bPassed);
}
#endif
