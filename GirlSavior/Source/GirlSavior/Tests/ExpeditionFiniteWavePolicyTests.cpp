#if WITH_DEV_AUTOMATION_TESTS

#include "Encounters/GirlSaviorWavePolicy.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFiniteWavePolicyTest, "GirlSavior.Expeditions.FiniteWaves.Policy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFiniteWavePolicyTest::RunTest(const FString& Parameters)
{
    using ERole = EGirlSaviorEnemyRole;
    using namespace GirlSaviorWavePolicy;
    auto* Settings = NewObject<UGirlSaviorWaveSettings>();
    const TArray Six = {ERole::Pursuer, ERole::Shooter, ERole::Pursuer, ERole::Charger, ERole::Pursuer, ERole::Pursuer};
    const auto NoOverlap = [](int32, int32, int32, int32) { return true; };
    TArray<int32> SlotsByMember;
    TArray<TArray<int32>> AllSlots;
    AllSlots.Init({0, 1, 2, 3, 4, 5}, Six.Num());

    for (int32 Size = MinFiniteGroupSize; Size <= MaxFiniteGroupSize; ++Size)
    {
        const auto Recipe = MakeArrayView(Six.GetData(), Size);
        TestTrue(TEXT("The recipe is supported"), IsFiniteRecipeSupported(*Settings, Recipe));
        TestEqual(TEXT("With no conflicts an approach delivers all its members"),
            AssignLargestFiniteBatch(*Settings, {}, Recipe, MakeArrayView(AllSlots.GetData(), Size), Size, NoOverlap, SlotsByMember), Size);
    }
    TestEqual(TEXT("Two surviving Pursuers leave six places"),
        AssignLargestFiniteBatch(*Settings, {2}, Six, AllSlots, 6, NoOverlap, SlotsByMember), 6);
    TestEqual(TEXT("Three surviving Pursuers leave five places"),
        AssignLargestFiniteBatch(*Settings, {3}, Six, AllSlots, 6, NoOverlap, SlotsByMember), 5);
    TestEqual(TEXT("At global cap nothing is assigned"),
        AssignLargestFiniteBatch(*Settings, {8}, Six, AllSlots, 6, NoOverlap, SlotsByMember), 0);
    TestEqual(TEXT("At the specialist caps, four Pursuers can still spawn"),
        AssignLargestFiniteBatch(*Settings, {3, 2, 1}, Six, AllSlots, 6, NoOverlap, SlotsByMember), 4);
    TestTrue(TEXT("Blocked specialists remain unassigned"), SlotsByMember[1] == INDEX_NONE && SlotsByMember[3] == INDEX_NONE);

    Settings->GlobalCap = 2;
    Settings->MaxGroupSize = 2;
    TestTrue(TEXT("A two-enemy cap is a valid runtime configuration"), Settings->IsConfigurationValid());
    TestTrue(TEXT("A two-enemy population cap still supports an assigned roster of six"), IsFiniteRecipeSupported(*Settings, Six));
    TestEqual(TEXT("An empty two-enemy cap starts a batch immediately"),
        AssignLargestFiniteBatch(*Settings, {}, Six, AllSlots, 6, NoOverlap, SlotsByMember), 2);
    Settings->GlobalCap = 8;
    Settings->MaxGroupSize = 4;
    TestEqual(TEXT("An authored batch limit can be smaller than the recipe and physical bank"),
        AssignLargestFiniteBatch(*Settings, {}, Six, AllSlots, 1, NoOverlap, SlotsByMember), 1);

    TArray<TArray<int32>> TwoSlots;
    TwoSlots.Init({0, 1}, Six.Num());
    for (int32 Batch = 0; Batch < 3; ++Batch)
    {
        TestEqual(TEXT("The two-slot bank releases the next two members"),
            AssignLargestFiniteBatch(*Settings, {}, Six, TwoSlots, 6, NoOverlap, SlotsByMember), 2);
        for (int32 Member = 0; Member < Six.Num(); ++Member)
        {
            const bool bAssigned = SlotsByMember[Member] != INDEX_NONE;
            TestEqual(TEXT("Assignment keeps each original index and queues it once"), bAssigned, Member / 2 == Batch);
            if (bAssigned) { TwoSlots[Member].Reset(); }
        }
    }
    TestEqual(TEXT("A consumed roster cannot emit another batch"),
        AssignLargestFiniteBatch(*Settings, {}, Six, TwoSlots, 6, NoOverlap, SlotsByMember), 0);

    const auto Three = MakeArrayView(Six.GetData(), 3);
    const TArray<TArray<int32>> AsymmetricSlots = {{0, 1}, {2, 3}, {4, 5}};
    TestEqual(TEXT("Overlapping first fit backtracks to a complete assignment"),
        AssignLargestFiniteBatch(*Settings, {}, Three, AsymmetricSlots, 3, [](int32 Member, int32, int32 OtherMember, int32 OtherSlot)
        {
            return Member != 1 || OtherMember != 0 || OtherSlot != 0;
        }, SlotsByMember), 3);
    TestTrue(TEXT("Output follows recipe order and stable candidate order"), SlotsByMember == TArray{1, 2, 4});

    const TArray<TArray<int32>> RestrictedSlots = {{0, 1}, {0}, {2}};
    TestEqual(TEXT("A member with one legal slot gets that slot"),
        AssignLargestFiniteBatch(*Settings, {}, Three, RestrictedSlots, 3, NoOverlap, SlotsByMember), 3);
    TestTrue(TEXT("Members keep their original indices"), SlotsByMember == TArray{1, 0, 2});
    return true;
}

#endif
