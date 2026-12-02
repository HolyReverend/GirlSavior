#if WITH_DEV_AUTOMATION_TESTS

#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorStonebreakerAuthoredEnemyTest,
    "GirlSavior.EliteHunt.Stonebreaker.AuthoredEnemy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorStonebreakerAuthoredEnemyTest::RunTest(const FString& Parameters)
{
    const auto* Definition = LoadObject<UGirlSaviorEnemyDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Combat/DA_EnemyStonebreaker.DA_EnemyStonebreaker"));
    const auto* EnemyClass = LoadClass<AGirlSaviorEnemyCharacter>(nullptr,
        TEXT("/Game/Blueprints/Combat/BP_EnemyStonebreaker.BP_EnemyStonebreaker_C"));
    if (!TestNotNull(TEXT("Stonebreaker definition is saved"), Definition)
        || !TestNotNull(TEXT("Stonebreaker Blueprint is saved"), EnemyClass))
    {
        return false;
    }

    const auto* Defaults = EnemyClass->GetDefaultObject<AGirlSaviorEnemyCharacter>();
    TestTrue(TEXT("The Blueprint uses the saved spawnable definition"), Defaults->Definition == Definition
        && Definition->IsValidForSpawn());
    TestEqual(TEXT("Elite walking speed in cm/s"), Definition->WalkSpeed, 310.f);
    return true;
}

#endif
