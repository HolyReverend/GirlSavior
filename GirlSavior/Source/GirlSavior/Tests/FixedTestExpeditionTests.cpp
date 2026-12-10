#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPreparation.h"
#include "Expeditions/GirlSaviorExpeditionAccess.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorCampaignSaveGame.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFixedTestExpeditionCatalogTest,
    "GirlSavior.Expeditions.FixedTest.Catalog",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFixedTestExpeditionCatalogTest::RunTest(const FString& Parameters)
{
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Load the Camp definition used by the Table"), Camp))
    {
        return false;
    }

    const FName TestMission(TEXT("Test.FixedExpedition"));
    TestFalse(TEXT("The test mission is separate from the saved campaign catalog"),
        Camp->GetListedMissionIds().Contains(TestMission));
    FGirlSaviorExpeditionSpec CampaignRescue;
    FGirlSaviorExpeditionSpec TestSpec;
    FText Error;
    const bool bCampaignResolves = TestTrue(TEXT("Ordinary Liora rescue resolves"),
        Camp->ResolveExpedition(TEXT("Rescue.Liora"), CampaignRescue, Error));
    const bool bTestResolves = TestTrue(TEXT("The Table can resolve the separate test mission"),
        Camp->ResolveExpedition(TestMission, TestSpec, Error));
    if (!bCampaignResolves || !bTestResolves)
    {
        return false;
    }
    TestEqual(TEXT("Test route has a separate authored map"), TestSpec.DestinationMap.ToSoftObjectPath().GetLongPackageName(),
        FString(TEXT("/Game/DeveloperExpeditions/FixedTestExpedition")));
    TestEqual(TEXT("Ordinary route retains the campaign map"),
        CampaignRescue.DestinationMap.ToSoftObjectPath().GetLongPackageName(),
        FString(TEXT("/Game/Maps/TestMaps/RescueLiora")));
    TestEqual(TEXT("Both initial maps use the fixed two-branch rescue topology"),
        TestSpec.RouteTopology, CampaignRescue.RouteTopology);

    FGirlSaviorCampPreparation Draft;
    Draft.Begin(*Camp, {});
    TestTrue(TEXT("The test card is preparable"), Draft.SelectMission(TestMission, *Camp, Error));
    FGirlSaviorSupportOffer First;
    FGirlSaviorSupportOffer Second;
    TestTrue(TEXT("The test card has a valid launch draft"), Draft.ResolveForLaunch(*Camp, First, Second, Error));

    auto* LegacyCamp = NewObject<UGirlSaviorCampDefinition>();
    LegacyCamp->MissionId = TestMission;
    LegacyCamp->MissionName = FText::FromString(TEXT("Legacy identity fixture"));
    LegacyCamp->MissionDescription = LegacyCamp->MissionName;
    LegacyCamp->ExpeditionMap = CampaignRescue.DestinationMap;
    FGirlSaviorExpeditionSpec LegacySpec;
    TestFalse(TEXT("The reserved ID cannot be launched through a legacy Camp definition"),
        LegacyCamp->ResolveExpedition(TestMission, LegacySpec, Error));

    const auto* Survey = Camp->ExpeditionCatalog->FindUniqueExpedition(TEXT("Reconnaissance.Borderland"), Error);
    if (TestNotNull(TEXT("Load the ordinary reconnaissance definition"), Survey))
    {
        auto* TestSurvey = DuplicateObject<UGirlSaviorExpeditionDefinition>(Survey, GetTransientPackage());
        TestSurvey->MissionId = TestMission;
        const FGirlSaviorCampaignState FreshCampaign;
        TestFalse(TEXT("The ordinary survey still requires Table II"),
            GirlSavior::ExpeditionAccess::ValidateExpeditionCampaignAccess(Survey->MakeSpec(), FreshCampaign, Error));
        TestTrue(TEXT("The test can use the same authored survey and geographic bindings"),
            Camp->ExpeditionCatalog->ValidateMissionRegions(*TestSurvey, Error));
        TestTrue(TEXT("The copied survey is eligible with a fresh test campaign"),
            GirlSavior::ExpeditionAccess::ValidateExpeditionCampaignAccess(TestSurvey->MakeSpec(), FreshCampaign, Error));
    }
    return true;
}

#endif
