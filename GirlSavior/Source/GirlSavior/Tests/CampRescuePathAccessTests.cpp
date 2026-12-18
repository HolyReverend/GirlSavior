#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/GirlSaviorExpeditionAccess.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorCampaignSaveGame.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCampRescuePathAccessTest, "GirlSavior.Camp.RescuePath.Access",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCampRescuePathAccessTest::RunTest(const FString&)
{
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Playable camp catalog"), Camp)) return false;
    FGirlSaviorExpeditionSpec Liora, Ida, Saira;
    FText Error;
    if (!TestTrue(TEXT("Three saved mission definitions"),
        Camp->ResolveExpedition(TEXT("Rescue.Liora"), Liora, Error)
        && Camp->ResolveExpedition(TEXT("Rescue.Ida"), Ida, Error)
        && Camp->ResolveExpedition(TEXT("Rescue.Saira"), Saira, Error))) return false;
    TestTrue(TEXT("Distinct rescue credit"), Liora.RescuedHeroineId == TEXT("Liora")
        && Ida.RescuedHeroineId == TEXT("Ida") && Saira.RescuedHeroineId == TEXT("Saira"));
    using GirlSavior::ExpeditionAccess::ValidateExpeditionCampaignAccess;
    FGirlSaviorCampaignState State;
    TestTrue(TEXT("Fresh campaign can try Liora"), ValidateExpeditionCampaignAccess(Liora, State, Error));
    TestFalse(TEXT("Fresh campaign cannot skip to Ida"), ValidateExpeditionCampaignAccess(Ida, State, Error));
    TestFalse(TEXT("Fresh campaign cannot skip to Saira"), ValidateExpeditionCampaignAccess(Saira, State, Error));
    State.RescuedHeroineIds.Add(TEXT("Liora"));
    TestTrue(TEXT("Liora unlocks Ida"), ValidateExpeditionCampaignAccess(Ida, State, Error));
    TestFalse(TEXT("Liora alone does not unlock Saira"), ValidateExpeditionCampaignAccess(Saira, State, Error));
    State.RescuedHeroineIds.Add(TEXT("Ida"));
    TestTrue(TEXT("Liora and Ida unlock Saira"), ValidateExpeditionCampaignAccess(Saira, State, Error));
    return true;
}

#endif
