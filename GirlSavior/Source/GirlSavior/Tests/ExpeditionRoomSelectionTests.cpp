#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Misc/AutomationTest.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Save/GirlSaviorCampaignSaveGame.h"

using namespace GirlSavior::ExpeditionSelection;
using EProfile = EGirlSaviorExpeditionSelectionProfile;
using EType = EGirlSaviorExpeditionRoomContentType;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionBudgetTest, "GirlSavior.ExpeditionRoomSelection.Budget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionLengthTest, "GirlSavior.ExpeditionRoomSelection.Length",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionFilteredWeightsTest, "GirlSavior.ExpeditionRoomSelection.FilteredWeights",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionRepeatCapsTest, "GirlSavior.ExpeditionRoomSelection.RepeatAndCaps",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionWaveSettingsTest, "GirlSavior.ExpeditionRoomSelection.WaveSettings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionBudgetTest::RunTest(const FString& Parameters)
{
    struct FExample
    {
        EProfile Profile;
        double Multiplier;
        int32 PathLength;
        int32 TotalRooms;
        int32 Target;
        double Interval;
        int32 Tier;
    };
    const FExample Examples[] = {
        { EProfile::ResourceGathering, 1.00, 9, 10, 6, 5.0, 1 },
        { EProfile::Reconnaissance, 1.25, 10, 11, 6, 4.5, 1 },
        { EProfile::Hunt, 1.50, 10, 11, 7, 4.5, 2 },
        { EProfile::WeaponSearch, 1.75, 11, 13, 7, 4.0, 2 },
        { EProfile::Rescue, 2.00, 11, 13, 7, 4.0, 3 },
    };
    for (const FExample& Example : Examples)
    {
        const auto Budget = ResolveExpeditionLaunchBudget(Example.Profile, { 5, 2, 1, 6, 4, 4 });
        TestEqual(TEXT("Mission multiplier"), Budget.MissionMultiplier, Example.Multiplier);
        TestTrue(TEXT("Weighted progression"), FMath::IsNearlyEqual(Budget.ProgressFraction, 11.0 / 30.0));
        TestTrue(TEXT("Multiplier is applied once"), FMath::IsNearlyEqual(
            Budget.DifficultyBudget, Example.Multiplier * (1.0 + 0.35 * 11.0 / 30.0)));
        const auto Length = ResolveExpeditionRouteLength(Budget, 9, 0, true, false);
        TestEqual(TEXT("Full path length"), Length.PathLength, Example.PathLength);
        TestEqual(TEXT("Total placements before pocket"), Length.GetTotalRoomCount(), Example.TotalRooms);
        FGirlSaviorExpeditionWaveLimits Late;
        Late.BaseTargetCount = 6;
        Late.BaseIntervalSeconds = 5.0;
        const auto Wave = ResolveExpeditionWaveSettings(Budget, false, Late);
        TestEqual(TEXT("Target"), Wave.TargetCount, Example.Target);
        TestEqual(TEXT("Refill"), Wave.RefillThreshold, Example.Target - 2);
        TestEqual(TEXT("Interval"), Wave.IntervalSeconds, Example.Interval);
        TestEqual(TEXT("Tier"), Wave.ContentTier, Example.Tier);
    }

    TestEqual(TEXT("Fresh rescue budget"), ResolveExpeditionLaunchBudget(EProfile::Rescue, {}).DifficultyBudget, 2.0);
    const auto Max = ResolveExpeditionLaunchBudget(EProfile::Rescue, { MAX_int32, MAX_int32, MAX_int32,
        MAX_int32, MAX_int32, MAX_int32 });
    TestEqual(TEXT("Progress clamps at one"), Max.ProgressFraction, 1.0);
    TestEqual(TEXT("Max rescue budget"), Max.DifficultyBudget, 2.7);
    TestEqual(TEXT("Invalid negative inputs clamp"), ResolveExpeditionLaunchBudget(EProfile::ResourceGathering,
        { MIN_int32, MIN_int32, -4, -1, -3, -8 }).DifficultyBudget, 1.0);

    FGirlSaviorExperienceRules Rules;
    Rules.ExperiencePerLevel = 80;
    FGirlSaviorCampaignState Campaign;
    FGirlSaviorExpeditionProgressInputs Progress;
    if (!TestTrue(TEXT("Capture starter campaign"), TryCaptureExpeditionProgress(Campaign, Rules, Progress)))
    {
        return false;
    }
    TestEqual(TEXT("Pistol contributes one unlocked weapon"), Progress.UnlockedWeaponCount, 1);
    TestEqual(TEXT("Fresh campaign has zero rescues"), Progress.RescuedHeroineCount, 0);
    TestEqual(TEXT("Fresh campaign has zero ranks"), Progress.WeaponRankSum + Progress.SupportRankSum + Progress.PassiveRankSum, 0);

    Campaign.Progression.BankedExperience = 8 * Rules.ExperiencePerLevel;
    Campaign.UnlockedWeaponIds.Add(TEXT("Shotgun"));
    Campaign.ConfirmedLoadout.Slot1 = TEXT("Shotgun");
    Campaign.RescuedHeroineIds = {TEXT("Ida"), TEXT("Saira")};
    if (!TestTrue(TEXT("Capture campaign before purchases"), TryCaptureExpeditionProgress(Campaign, Rules, Progress)))
    {
        return false;
    }
    TestEqual(TEXT("Hero level uses the launch XP rules"), Progress.HeroLevel, 9);
    TestEqual(TEXT("Both owned reference weapons contribute"), Progress.UnlockedWeaponCount, 2);
    TestEqual(TEXT("Both rescued reference heroines contribute"), Progress.RescuedHeroineCount, 2);
    const auto Before = ResolveExpeditionLaunchBudget(EProfile::Rescue, Progress);
    TestEqual(TEXT("Pre-purchase progress"), Before.ProgressFraction, 138.0 / 360.0);

    const FName Pistol = GirlSavior::Weapons::GetStarterWeaponId();
    Campaign.Progression.WeaponRanks.FindOrAdd(Pistol).DamageRank = 1;
    if (!TestTrue(TEXT("Capture Pistol I purchase"), TryCaptureExpeditionProgress(Campaign, Rules, Progress)))
    {
        return false;
    }
    const auto WithPistol = ResolveExpeditionLaunchBudget(EProfile::Rescue, Progress);
    TestEqual(TEXT("Pistol rank contributes while unequipped"), Progress.WeaponRankSum, 1);
    TestTrue(TEXT("Pistol I adds five progress units"),
        FMath::IsNearlyEqual(WithPistol.ProgressFraction - Before.ProgressFraction, 5.0 / 360.0, 1.e-12));
    TestTrue(TEXT("Pistol I increases the Rescue budget"),
        FMath::IsNearlyEqual(WithPistol.DifficultyBudget - Before.DifficultyBudget, 0.7 * 5.0 / 360.0, 1.e-12));
    FGirlSaviorExpeditionWaveLimits Limits;
    Limits.BaseTargetCount = 4;
    TestEqual(TEXT("Pre-purchase wave target is below the next rounded threshold"),
        ResolveExpeditionWaveSettings(Before, false, Limits).TargetCount, 5);
    TestEqual(TEXT("Pistol I crosses the rounded wave target threshold"),
        ResolveExpeditionWaveSettings(WithPistol, false, Limits).TargetCount, 6);

    Campaign.Progression.PassiveRanks.Add(EGirlSaviorHeroPassiveProgressionLine::MaximumHealth, 1);
    if (!TestTrue(TEXT("Capture Health I purchase"), TryCaptureExpeditionProgress(Campaign, Rules, Progress)))
    {
        return false;
    }
    const auto WithBoth = ResolveExpeditionLaunchBudget(EProfile::Rescue, Progress);
    TestEqual(TEXT("Health rank contributes"), Progress.PassiveRankSum, 1);
    TestEqual(TEXT("No purchases have contributed support ranks yet"), Progress.SupportRankSum, 0);
    TestTrue(TEXT("Health I adds three progress units"),
        FMath::IsNearlyEqual(WithBoth.ProgressFraction - WithPistol.ProgressFraction, 3.0 / 360.0, 1.e-12));
    TestTrue(TEXT("Health I increases the Rescue budget"),
        FMath::IsNearlyEqual(WithBoth.DifficultyBudget - WithPistol.DifficultyBudget, 0.7 * 3.0 / 360.0, 1.e-12));
    TestEqual(TEXT("Health I stays within the same rounded wave target"),
        ResolveExpeditionWaveSettings(WithBoth, false, Limits).TargetCount, 6);

    Campaign.UnlockedWeaponIds.Add(TEXT("ExtraWeapon"));
    Campaign.RescuedHeroineIds.Add(TEXT("ExtraHeroine"));
    Campaign.Progression.WeaponRanks.FindOrAdd(TEXT("ExtraWeapon")).DamageRank = 3;
    Campaign.Progression.WeaponRanks.FindOrAdd(TEXT("Shotgun")).AttackRateRank = 2;
    Campaign.Progression.PassiveRanks.Add(EGirlSaviorHeroPassiveProgressionLine::WalkSpeed, 2);
    TestTrue(TEXT("Capture additional committed progression lines"), TryCaptureExpeditionProgress(Campaign, Rules, Progress));
    TestEqual(TEXT("Weapons outside the balance catalog do not add to the unlock count"), Progress.UnlockedWeaponCount, 2);
    TestEqual(TEXT("Heroines outside the balance catalog do not add to the rescue count"), Progress.RescuedHeroineCount, 2);
    TestEqual(TEXT("Every purchased line on owned reference weapons contributes"), Progress.WeaponRankSum, 3);
    TestEqual(TEXT("Every purchased passive line contributes"), Progress.PassiveRankSum, 3);

    Campaign.RescuedHeroineIds.Add(TEXT("Liora"));
    TestTrue(TEXT("Capture Liora before support purchases"), TryCaptureExpeditionProgress(Campaign, Rules, Progress));
    const auto BeforeSupportPurchases = ResolveExpeditionLaunchBudget(EProfile::Rescue, Progress);
    Campaign.Progression.LioraChainLightningRank = 2;
    Campaign.Progression.LioraStaticTraceRank = 1;
    TestTrue(TEXT("Capture both Liora purchases"), TryCaptureExpeditionProgress(Campaign, Rules, Progress));
    TestEqual(TEXT("Both purchased support lines contribute without a selected support slot"), Progress.SupportRankSum, 3);
    const auto AfterSupportPurchases = ResolveExpeditionLaunchBudget(EProfile::Rescue, Progress);
    TestTrue(TEXT("Three purchased support ranks add nine progress units"),
        FMath::IsNearlyEqual(AfterSupportPurchases.ProgressFraction - BeforeSupportPurchases.ProgressFraction, 9.0 / 360.0, 1.e-12));
    TestTrue(TEXT("Purchased support ranks increase the Rescue budget"),
        FMath::IsNearlyEqual(AfterSupportPurchases.DifficultyBudget - BeforeSupportPurchases.DifficultyBudget, 0.7 * 9.0 / 360.0, 1.e-12));
    return true;
}

bool FGirlSaviorExpeditionLengthTest::RunTest(const FString& Parameters)
{
    const auto Fresh = ResolveExpeditionLaunchBudget(EProfile::ResourceGathering, {});
    TestEqual(TEXT("Lower bound folds negative delta"), ResolveExpeditionPathLength(Fresh, 9, -1), 9);
    TestEqual(TEXT("Positive delta adds a room"), ResolveExpeditionPathLength(Fresh, 9, 1), 10);
    TestEqual(TEXT("Reject impossible minimum"), ResolveExpeditionPathLength(Fresh, 13, 0), 0);
    TestEqual(TEXT("Half rounds up"), ResolveExpeditionLaunchBudget(EProfile::Reconnaissance, {}).BasePathLength, 10);
    const auto Rescue = ResolveExpeditionLaunchBudget(EProfile::Rescue, {});
    TestEqual(TEXT("Short rescue starts at 11"), ResolveExpeditionPathLength(Rescue, 11, -1), 11);
    TestEqual(TEXT("Long rescue has 12"), ResolveExpeditionPathLength(Rescue, 11, 1), 12);
    TestEqual(TEXT("Long linear route and pocket"), ResolveExpeditionRouteLength(Rescue, 11, 1, false, true).GetTotalRoomCount(), 13);
    TestEqual(TEXT("Sample below first threshold"), ResolveExpeditionLengthDelta(0.199), -1);
    TestEqual(TEXT("First threshold belongs to middle interval"), ResolveExpeditionLengthDelta(0.20), 0);
    TestEqual(TEXT("Second threshold belongs to upper interval"), ResolveExpeditionLengthDelta(0.80), 1);
    TestEqual(TEXT("Fresh pocket chance"), ResolveExpeditionPocketChance(Fresh), 0.20);
    TestEqual(TEXT("Fully progressed pocket chance"), ResolveExpeditionPocketChance(
        ResolveExpeditionLaunchBudget(EProfile::Rescue, { 10, 3, 3, 18, 18, 12 })), 0.50);
    const auto LengthStream = MakeExpeditionSelectionStream(381, EGirlSaviorExpeditionRandomPurpose::Length);
    const auto PocketStream = MakeExpeditionSelectionStream(381, EGirlSaviorExpeditionRandomPurpose::Pocket);
    const auto LayoutStream = MakeExpeditionSelectionStream(381, EGirlSaviorExpeditionRandomPurpose::Layout, 0);
    TestNotEqual(TEXT("Length and pocket use separate streams"), LengthStream.GetInitialSeed(), PocketStream.GetInitialSeed());
    TestNotEqual(TEXT("Retry has its own stream"), LayoutStream.GetInitialSeed(),
        MakeExpeditionSelectionStream(381, EGirlSaviorExpeditionRandomPurpose::Layout, 1).GetInitialSeed());
    TestEqual(TEXT("Pinned seed reproduces the layout stream"), LayoutStream.GetFraction(),
        MakeExpeditionSelectionStream(381, EGirlSaviorExpeditionRandomPurpose::Layout, 0).GetFraction());
    return true;
}

namespace
{
FGirlSaviorExpeditionRoomVariant MakeVariant(EType Type, FName Template, FName Variant)
{
    FGirlSaviorExpeditionRoomVariant Result;
    Result.Type = Type;
    Result.TemplateId = Template;
    Result.VariantId = Variant;
    Result.FamilyId = Variant;
    return Result;
}
}

bool FGirlSaviorExpeditionFilteredWeightsTest::RunTest(const FString& Parameters)
{
    const auto Budget = ResolveExpeditionLaunchBudget(EProfile::ResourceGathering, {});
    const auto Weights = ResolveExpeditionRoomTypeWeights(Budget, { EType::Ordinary, EType::Quiet });
    if (!TestEqual(TEXT("Two valid types"), Weights.Num(), 2))
    {
        return false;
    }
    TestEqual(TEXT("Quiet is ordered first"), Weights[0].Type, EType::Quiet);
    TestTrue(TEXT("Quiet normalized"), FMath::IsNearlyEqual(Weights[0].Probability, 30.0 / 66.0));
    TestTrue(TEXT("Ordinary normalized"), FMath::IsNearlyEqual(Weights[1].Probability, 36.0 / 66.0));
    TestTrue(TEXT("No eligible category yields an empty draw"), ResolveExpeditionRoomTypeWeights(Budget, {}).IsEmpty());

    FGirlSaviorExpeditionRoomSlot Slot;
    auto Quiet = MakeVariant(EType::Quiet, TEXT("Quiet"), TEXT("Quiet.A"));
    auto Ordinary = MakeVariant(EType::Ordinary, TEXT("Hall"), TEXT("Hall.A"));
    Ordinary.MinimumUsableApproaches = 2;
    Ordinary.UsableApproachCount = 1;
    Ordinary.RequiredKnownThreatIds.Add(TEXT("Shooter"));
    Ordinary.AllowedSlotRoles.Add(TEXT("Mid"));
    Slot.RoleId = TEXT("Mid");
    const TArray Initial = { Quiet, Ordinary };
    TestEqual(TEXT("Approach and knowledge filters remove ordinary"), CollectEligibleExpeditionRoomVariants(Initial, Slot).Num(), 1);
    Ordinary.UsableApproachCount = 2;
    const TArray Compatible = { Quiet, Ordinary };
    TestEqual(TEXT("Equal budget with unknown threat remains filtered"), CollectEligibleExpeditionRoomVariants(Compatible, Slot).Num(), 1);
    const TArray<TSet<FName>> BranchLessons = { { TEXT("Shooter"), TEXT("Charger") }, { TEXT("Charger") } };
    Slot.Eligibility.KnownThreatIds = ResolveGuaranteedExpeditionThreats({}, BranchLessons);
    TestEqual(TEXT("A lesson from only one branch is filtered at the merge"),
        CollectEligibleExpeditionRoomVariants(Compatible, Slot).Num(), 1);
    Slot.Eligibility.KnownThreatIds.Add(TEXT("Shooter"));
    TestEqual(TEXT("Both eligible after obtaining required facts"), CollectEligibleExpeditionRoomVariants(Compatible, Slot).Num(), 2);
    Slot.RoleId = TEXT("Start");
    TestEqual(TEXT("Incompatible slot role removes ordinary"), CollectEligibleExpeditionRoomVariants(Compatible, Slot).Num(), 1);
    Slot.RoleId = TEXT("Mid");

    auto SecondQuiet = Quiet;
    SecondQuiet.VariantId = TEXT("Quiet.B");
    auto ExtraHall = Ordinary;
    ExtraHall.TemplateId = TEXT("ExtraHall");
    const TArray Expanded = { ExtraHall, SecondQuiet, Ordinary, Quiet };
    const TArray Shuffled = { Ordinary, Quiet, ExtraHall, SecondQuiet };
    int32 QuietCount = 0;
    for (int32 Seed = 0; Seed < 1000; ++Seed)
    {
        auto FirstStream = MakeExpeditionSelectionStream(Seed, EGirlSaviorExpeditionRandomPurpose::Layout);
        auto SecondStream = FirstStream;
        auto ThirdStream = FirstStream;
        const auto First = SelectExpeditionRoom(Budget, Compatible, Slot, {}, FirstStream);
        const auto Extra = SelectExpeditionRoom(Budget, Expanded, Slot, {}, SecondStream);
        const auto Reordered = SelectExpeditionRoom(Budget, Shuffled, Slot, {}, ThirdStream);
        if (!First.IsSet() || !Extra.IsSet() || !Reordered.IsSet() || First->Type != Extra->Type || *Extra != *Reordered)
        {
            AddError(FString::Printf(TEXT("Inconsistent draw for seed %d"), Seed));
            return false;
        }
        QuietCount += First->Type == EType::Quiet;
    }
    TestTrue(TEXT("Seed samples exercise both eligible types"), QuietCount > 400 && QuietCount < 510);
    return true;
}

bool FGirlSaviorExpeditionRepeatCapsTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Repeated template penalty"), ResolveExpeditionTemplateWeight(1.0, true), 0.25);
    TestEqual(TEXT("Unseen template retains base weight"), ResolveExpeditionTemplateWeight(2.0, false), 2.0);
    FGirlSaviorExpeditionRoomSlot Slot;
    Slot.MaximumTier = 3;
    Slot.bAllowsSidePuzzle = true;
    auto Elite = MakeVariant(EType::Elite, TEXT("Arena"), TEXT("Elite.I"));
    auto EliteIII = Elite;
    EliteIII.Tier = 3;
    EliteIII.VariantId = TEXT("Elite.III");
    auto Mixed = MakeVariant(EType::Mixed, TEXT("Hall"), TEXT("Mixed.I"));
    Mixed.PuzzleRole = EGirlSaviorExpeditionPuzzleRole::Side;
    Mixed.bContainsTrap = true;
    Mixed.bHasSafeTrapBypass = true;
    auto Target = Elite;
    Target.VariantId = TEXT("Hunt.Target");
    Target.bMissionTarget = true;
    auto Boss = Elite;
    Boss.VariantId = TEXT("Boss");
    Boss.bBoss = true;
    const TArray Candidates = { Elite, EliteIII, Mixed, Target, Boss };
    TestTrue(TEXT("Nearest available tier wins; reserved targets stay out of free draw"),
        CollectEligibleExpeditionRoomVariants(Candidates, Slot) == TArray<int32>{ 1, 2 });
    Slot.MaximumTier = 2;
    TestTrue(TEXT("Tier II can fall back to tier I"), CollectEligibleExpeditionRoomVariants(Candidates, Slot) == TArray<int32>{ 0, 2 });
    Slot.UsedContent = GetExpeditionContentCost(Mixed);
    TestEqual(TEXT("Mixed consumes its puzzle allowance"), Slot.UsedContent.Puzzles, 1);
    TestEqual(TEXT("Mixed consumes its trap allowance"), Slot.UsedContent.Traps, 1);
    TestEqual(TEXT("Mixed consumes its mixed allowance"), Slot.UsedContent.Mixed, 1);
    Slot.UsedContent.ExtraElites += GetExpeditionContentCost(Target).ExtraElites;
    TestTrue(TEXT("Mission target leaves an additional elite available"), CollectEligibleExpeditionRoomVariants(Candidates, Slot) == TArray<int32>{ 0 });
    Slot.UsedContent.ExtraElites = 1;
    TestTrue(TEXT("Optional elite and mixed caps exhaust their choices"), CollectEligibleExpeditionRoomVariants(Candidates, Slot).IsEmpty());

    auto OrdinaryI = MakeVariant(EType::Ordinary, TEXT("First"), TEXT("Common.I"));
    OrdinaryI.UsableApproachCount = 2;
    auto OrdinaryII = OrdinaryI;
    OrdinaryII.TemplateId = TEXT("Second");
    OrdinaryII.VariantId = TEXT("Common.II");
    OrdinaryII.Tier = 2;
    TestTrue(TEXT("A higher tier ordinary recipe keeps the other otherwise compatible template"),
        CollectEligibleExpeditionRoomVariants(TArray{ OrdinaryI, OrdinaryII }, Slot) == TArray<int32>{ 0, 1 });

    Slot.UsedContent = {};
    Slot.MaximumTier = 3;
    Slot.bAllowsBlockingPuzzle = true;
    auto Blocking = MakeVariant(EType::Puzzle, TEXT("Puzzle"), TEXT("Blocking.I"));
    Blocking.PuzzleRole = EGirlSaviorExpeditionPuzzleRole::Blocking;
    auto Side = Blocking;
    Side.VariantId = TEXT("Side.III");
    Side.PuzzleRole = EGirlSaviorExpeditionPuzzleRole::Side;
    Side.Tier = 3;
    TestTrue(TEXT("A side puzzle does not displace a valid blocking puzzle in the same family"),
        CollectEligibleExpeditionRoomVariants(TArray{ Blocking, Side }, Slot) == TArray<int32>{ 0, 1 });
    Blocking.Tier = 2;
    TestTrue(TEXT("Blocking puzzle is restricted to tier I"), CollectEligibleExpeditionRoomVariants(TArray{ Blocking }, Slot).IsEmpty());
    Mixed.ActiveTrapAreaCount = 2;
    TestTrue(TEXT("A mixed variant cannot bring two active trap areas"), CollectEligibleExpeditionRoomVariants(TArray{ Mixed }, Slot).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionPuzzleFamilyWeightsTest, "GirlSavior.ExpeditionRoomSelection.PuzzleFamilyWeights",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionPuzzleFamilyWeightsTest::RunTest(const FString& Parameters)
{
    const auto Budget = ResolveExpeditionLaunchBudget(EProfile::Rescue, {});
    FGirlSaviorExpeditionRoomSlot Slot;
    Slot.bAllowsSidePuzzle = true;
    auto Plates = MakeVariant(EType::Puzzle, TEXT("Plates"), TEXT("Plates.I"));
    Plates.FamilyId = TEXT("Plates");
    Plates.PuzzleRole = EGirlSaviorExpeditionPuzzleRole::Side;
    auto SecondFamily = Plates;
    SecondFamily.TemplateId = TEXT("OtherRoom");
    SecondFamily.VariantId = TEXT("Other.I");
    SecondFamily.FamilyId = TEXT("Other");
    const TArray Baseline = { Plates, SecondFamily };
    TArray Expanded = Baseline;
    for (int32 Index = 0; Index < 12; ++Index)
    {
        auto ExtraPlates = Plates;
        ExtraPlates.TemplateId = FName(*FString::Printf(TEXT("PlateRoom.%d"), Index));
        ExtraPlates.VariantId = FName(*FString::Printf(TEXT("Plates.I.%d"), Index));
        Expanded.Add(ExtraPlates);
        Expanded.Add(ExtraPlates); // Two compatible poses still represent one variant ticket.
    }

    int32 OtherFamilyCount = 0;
    for (int32 Seed = 0; Seed < 600; ++Seed)
    {
        auto OriginalStream = MakeExpeditionSelectionStream(Seed, EGirlSaviorExpeditionRandomPurpose::Layout);
        auto ExpandedStream = OriginalStream;
        const auto Original = SelectExpeditionRoom(Budget, Baseline, Slot, {}, OriginalStream);
        const auto Draw = SelectExpeditionRoom(Budget, Expanded, Slot, {}, ExpandedStream);
        if (!Original.IsSet() || !Draw.IsSet() || (Original->VariantId == SecondFamily.VariantId) != (Draw->VariantId == SecondFamily.VariantId))
        {
            AddError(FString::Printf(TEXT("Additional puzzle templates or poses altered the family ticket for seed %d."), Seed));
            return false;
        }
        OtherFamilyCount += Draw->VariantId == SecondFamily.VariantId;
    }
    TestTrue(TEXT("Both eligible puzzle families retain comparable chances"), OtherFamilyCount > 240 && OtherFamilyCount < 360);
    return true;
}

bool FGirlSaviorExpeditionWaveSettingsTest::RunTest(const FString& Parameters)
{
    auto Budget = ResolveExpeditionLaunchBudget(EProfile::ResourceGathering, {});
    Budget.NormalizedDifficulty = 1.0 / 3.0;
    TestEqual(TEXT("Tier II lower boundary"), ResolveExpeditionContentTier(Budget, false), 2);
    Budget.NormalizedDifficulty = 2.0 / 3.0;
    TestEqual(TEXT("Tier III lower boundary"), ResolveExpeditionContentTier(Budget, false), 3);
    Budget.NormalizedDifficulty = 0.49;
    FGirlSaviorExpeditionWaveLimits Limits;
    TestEqual(TEXT("Below half difficulty"), ResolveExpeditionWaveSettings(Budget, false, Limits).MaximumGroupSize, 3);
    Budget.NormalizedDifficulty = 0.50;
    TestEqual(TEXT("At half difficulty"), ResolveExpeditionWaveSettings(Budget, false, Limits).MaximumGroupSize, 4);
    Budget.NormalizedDifficulty = 0.60;
    TestEqual(TEXT("Risk branch can move up one tier"), ResolveExpeditionContentTier(Budget, true), 3);
    Limits.RoomCapacity = 1;
    const auto SmallRoom = ResolveExpeditionWaveSettings(Budget, true, Limits);
    TestEqual(TEXT("One-place room target"), SmallRoom.TargetCount, 1);
    TestEqual(TEXT("One-place room group"), SmallRoom.MaximumGroupSize, 1);
    TestEqual(TEXT("One-place refill"), SmallRoom.RefillThreshold, 0);
    TestEqual(TEXT("Tier III health"), SmallRoom.EnemyHealthScale, 1.20);
    TestEqual(TEXT("Tier III damage"), SmallRoom.EnemyDamageScale, 1.10);
    TestTrue(TEXT("Returning to same room reads the same settings"), SmallRoom == ResolveExpeditionWaveSettings(Budget, true, Limits));
    Limits.Mode = EGirlSaviorExpeditionWaveMode::Authored;
    Limits.BaseTargetCount = 6;
    Limits.BaseRefillThreshold = 4;
    Limits.BaseIntervalSeconds = 4.0;
    Limits.BaseMaximumGroupSize = 4;
    const auto ActiveRescue = ResolveExpeditionWaveSettings(Budget, true, Limits);
    TestEqual(TEXT("Active rescue retains authored target"), ActiveRescue.TargetCount, 6);
    TestEqual(TEXT("Active rescue retains authored threshold"), ActiveRescue.RefillThreshold, 4);
    TestEqual(TEXT("Active rescue retains authored interval"), ActiveRescue.IntervalSeconds, 4.0);
    TestEqual(TEXT("Active rescue has no scaling"), ActiveRescue.EnemyHealthScale, 1.0);
    Limits.BaseTargetCount = 3;
    Limits.BaseRefillThreshold = 1;
    Limits.BaseIntervalSeconds = 7.0;
    const auto Intro = ResolveExpeditionWaveSettings(Budget, true, Limits);
    TestEqual(TEXT("Intro retains authored target"), Intro.TargetCount, 3);
    TestEqual(TEXT("Intro retains authored interval"), Intro.IntervalSeconds, 7.0);
    Limits.Mode = EGirlSaviorExpeditionWaveMode::Quiet;
    Limits.BaseTargetCount = 2;
    Limits.BaseIntervalSeconds = 10.0;
    const auto Quiet = ResolveExpeditionWaveSettings(Budget, true, Limits);
    TestEqual(TEXT("Quiet respects room capacity"), Quiet.TargetCount, 1);
    TestEqual(TEXT("Quiet retains its interval"), Quiet.IntervalSeconds, 10.0);
    TestEqual(TEXT("Cyclic trap honors module minimum"), ResolveExpeditionTrapIntervalSeconds(4.0, 3.5, 3), 3.5);

    const auto BoundaryHunt = ResolveExpeditionLaunchBudget(EProfile::Hunt, { 4, 3, 2, 18, 9, 9 });
    const auto SameHuntBudget = ResolveExpeditionLaunchBudget(EProfile::Hunt, { 10, 3, 3, 12, 0, 0 });
    const FGirlSaviorExpeditionWaveLimits DefaultLimits;
    TestEqual(TEXT("Equivalent progress has equal normalized difficulty"), BoundaryHunt.NormalizedDifficulty, SameHuntBudget.NormalizedDifficulty);
    TestEqual(TEXT("Hunt budget mathematically at half difficulty admits four"),
        ResolveExpeditionWaveSettings(BoundaryHunt, false, DefaultLimits).MaximumGroupSize, 4);
    const auto BoundaryRecon = ResolveExpeditionLaunchBudget(EProfile::Reconnaissance, { 10, 3, 0, 0, 0, 0 });
    TestEqual(TEXT("Quarter difficulty rounds up the extra enemy"),
        ResolveExpeditionWaveSettings(BoundaryRecon, false, DefaultLimits).TargetCount, 6);
    auto NarrowApproach = DefaultLimits;
    NarrowApproach.ApproachCapacity = 2;
    TestEqual(TEXT("Approach capacity bounds the computed group maximum"),
        ResolveExpeditionWaveSettings(BoundaryHunt, false, NarrowApproach).MaximumGroupSize, 2);
    return true;
}

#endif
