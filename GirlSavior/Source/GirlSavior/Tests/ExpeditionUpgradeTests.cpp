#if WITH_DEV_AUTOMATION_TESTS

#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"

namespace
{
using ERarity = EGirlSaviorUpgradeRarity;
using EEffect = EGirlSaviorUpgradeEffect;

const FName UpgradeTestStrongDischargeId(TEXT("StrongDischarge"));
const FName HardSkinId(TEXT("HardSkin"));
const FGuid TestRunId(10, 4, 2, 1);
const FGirlSaviorUpgradeSourceKey FirstHearth{EGirlSaviorUpgradeSourceKind::Campfire, TEXT("Supply.First")};
const FGirlSaviorUpgradeSourceKey SecondHearth{EGirlSaviorUpgradeSourceKind::Campfire, TEXT("Supply.Second")};

UGirlSaviorExpeditionUpgradeCatalog& MakeStarterCatalog()
{
    auto& Catalog = *NewObject<UGirlSaviorExpeditionUpgradeCatalog>();
    auto* Icon = NewObject<UTexture2D>(&Catalog);
    const auto AddCard = [&Catalog, Icon](FName CardId, ERarity Rarity, EEffect Effect, double Magnitude)
    {
        auto& Card = Catalog.Cards.AddDefaulted_GetRef();
        Card.CardId = CardId;
        Card.Rarity = Rarity;
        Card.Effect = Effect;
        Card.Magnitude = Magnitude;
        Card.Title = FText::FromName(CardId);
        Card.Condition = FText::FromString(TEXT("Test condition"));
        Card.Icon = Icon;
    };
    AddCard(TEXT("LightStep"), ERarity::Bronze, EEffect::WalkSpeedBonus, 0.03);
    AddCard(TEXT("Fortress"), ERarity::Bronze, EEffect::MaxHealthBonus, 0.03);
    AddCard(TEXT("ClearLight"), ERarity::Bronze, EEffect::TorchRadiusMultiplier, 1.08);
    AddCard(HardSkinId, ERarity::Bronze, EEffect::PhysicalResistanceBonus, 0.03);
    AddCard(UpgradeTestStrongDischargeId, ERarity::Silver, EEffect::ChainLightningDamageMultiplier, 1.20);
    Catalog.Cards.Last().RequiredHeroineId = TEXT("Liora");
    Catalog.Cards.Last().RequiredAbilityEffectKey = TEXT("ChainLightning");
    return Catalog;
}

FGirlSaviorUpgradeBuildSnapshot MakeStarterBuild()
{
    FGirlSaviorUpgradeBuildSnapshot Build;
    Build.BaseWalkSpeedCmPerSecond = Build.ResolvedWalkSpeedCmPerSecond = 500.0;
    Build.BaseMaxHealth = Build.ResolvedMaxHealth = 100.0;
    Build.ResolvedTorchRadiusCm = 950.0;
    return Build;
}

TArray<FName> DrawOffer(const UGirlSaviorExpeditionUpgradeCatalog& Catalog,
    const FGirlSaviorUpgradeBuildSnapshot& Build, const FGuid& RunId,
    const FGirlSaviorUpgradeSourceKey& Source = FirstHearth)
{
    auto& Run = *NewObject<UGirlSaviorExpeditionUpgradeRun>();
    FText Error;
    if (!Run.TryInitialize(RunId, Catalog, Error) || !Run.TryQueueReward(RunId, Source)
        || !Run.TryResolveNextOffer(Build, Error))
    {
        return {};
    }
    return Run.GetPendingOffer()->CardIds;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorUpgradeCatalogAndSelectionTest,
    "GirlSavior.Expeditions.Upgrades.CatalogAndSelection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGirlSaviorUpgradeCatalogAndSelectionTest::RunTest(const FString& Parameters)
{
    auto& Catalog = MakeStarterCatalog();
    FText Error;
    TestTrue(TEXT("The starter catalog validates"), Catalog.ValidateCatalog(Error));
    auto Build = MakeStarterBuild();
    const auto FirstDraw = DrawOffer(Catalog, Build, TestRunId);
    TestEqual(TEXT("There are three cards"), FirstDraw.Num(), 3);
    TSet<FName> OfferedAcrossRuns;
    bool bDifferentOffer = false;
    for (uint32 Seed = 1; Seed <= 32; ++Seed)
    {
        const auto Draw = DrawOffer(Catalog, Build, FGuid(10, 4, 2, Seed));
        const TSet<FName> Unique(Draw);
        TestEqual(TEXT("Sampled offer has three distinct cards"), Unique.Num(), 3);
        TestFalse(TEXT("Liora's card is absent without her"), Unique.Contains(UpgradeTestStrongDischargeId));
        OfferedAcrossRuns.Append(Unique);
        bDifferentOffer |= Draw.ContainsByPredicate([&FirstDraw](FName CardId) { return !FirstDraw.Contains(CardId); });
    }
    TestEqual(TEXT("All four bronze cards can be offered without support"), OfferedAcrossRuns.Num(), 4);
    TestTrue(TEXT("Different runs can offer a different subset"), bDifferentOffer);
    Catalog.Cards.Swap(0, 4);
    TestTrue(TEXT("Catalog order and source identity case do not change the offer"), FirstDraw == DrawOffer(
        Catalog, Build, TestRunId, {EGirlSaviorUpgradeSourceKind::Campfire, TEXT("supply.first")}));

    Build.ConfirmedSupportSlots[0] = {TEXT("Ida"), TEXT("RuneTurret"), 12.0};
    Build.ConfirmedSupportSlots[1] = {TEXT("Saira"), TEXT("GuardianSeal"), 0.0};
    TestTrue(TEXT("Ida and Saira do not affect the starter draw"), DrawOffer(Catalog, Build, TestRunId) == FirstDraw);
    Build.ConfirmedSupportSlots[0] = {TEXT("Liora"), TEXT("StaticTrace"), 12.0};
    TestTrue(TEXT("Another ability key does not qualify"), DrawOffer(Catalog, Build, TestRunId) == FirstDraw);
    Build.ConfirmedSupportSlots[0] = {TEXT("Liora"), TEXT("ChainLightning"), 0.0};
    TestTrue(TEXT("Zero lightning damage does not qualify"), DrawOffer(Catalog, Build, TestRunId) == FirstDraw);
    Build.ConfirmedSupportSlots[0].ResolvedDamage = 12.0;
    TestEqual(TEXT("Strong Discharge can occupy the first card position"),
        DrawOffer(Catalog, Build, FGuid(10, 4, 2, 1)).Find(UpgradeTestStrongDischargeId), 0);
    TestEqual(TEXT("Strong Discharge can occupy the second card position"),
        DrawOffer(Catalog, Build, FGuid(10, 4, 2, 3)).Find(UpgradeTestStrongDischargeId), 1);
    TestEqual(TEXT("Strong Discharge can occupy the third card position"),
        DrawOffer(Catalog, Build, FGuid(10, 4, 2, 9)).Find(UpgradeTestStrongDischargeId), 2);
    Swap(Build.ConfirmedSupportSlots[0], Build.ConfirmedSupportSlots[1]);
    TestTrue(TEXT("Liora also qualifies in the second slot"),
        DrawOffer(Catalog, Build, TestRunId).Contains(UpgradeTestStrongDischargeId));

    Build = MakeStarterBuild();
    Build.ResolvedPhysicalResistance = 1.0;
    const auto CappedDraw = DrawOffer(Catalog, Build, TestRunId);
    TestEqual(TEXT("The capped build still gets three cards"), CappedDraw.Num(), 3);
    TestFalse(TEXT("Capped physical resistance removes Hard Skin"), CappedDraw.Contains(HardSkinId));
    Build.ResolvedTorchRadiusCm = 0.0;
    auto& Run = *NewObject<UGirlSaviorExpeditionUpgradeRun>();
    TestTrue(TEXT("Catalog admission is independent of the current build"), Run.TryInitialize(TestRunId, Catalog, Error));
    TestTrue(TEXT("The source queues"), Run.TryQueueReward(TestRunId, FirstHearth));
    TestFalse(TEXT("Fewer than three valid cards fail atomically"), Run.TryResolveNextOffer(Build, Error));
    TestFalse(TEXT("A diagnostic explains the shortage"), Error.IsEmpty());
    TestNull(TEXT("No partial offer"), Run.GetPendingOffer());
    TestTrue(TEXT("The same source can resolve after repairing fixture stats"),
        Run.TryResolveNextOffer(MakeStarterBuild(), Error));

    const auto Duplicate = Catalog.Cards[0];
    Catalog.Cards.Add(Duplicate);
    TestFalse(TEXT("Duplicate ID fails catalog validation"), Catalog.ValidateCatalog(Error));
    Catalog.Cards.Pop();
    Catalog.CampfireWeights.Bronze = -1;
    TestFalse(TEXT("Negative rarity weights fail validation"), Catalog.ValidateCatalog(Error));
    Catalog.CampfireWeights.Bronze = MAX_int32;
    TestFalse(TEXT("The total weight must fit the random roll"), Catalog.ValidateCatalog(Error));
    Catalog.CampfireWeights.Bronze = 65;
    Catalog.Cards[0].Icon = nullptr;
    TestFalse(TEXT("Missing icon fails catalog validation"), Catalog.ValidateCatalog(Error));
    auto& BadTuningCatalog = MakeStarterCatalog();
    BadTuningCatalog.Cards[0].Magnitude = 0.0;
    TestFalse(TEXT("Zero effect tuning fails validation"), BadTuningCatalog.ValidateCatalog(Error));

    FGirlSaviorExpeditionUpgradeCardDefinition PrecisionCard;
    PrecisionCard.Effect = EEffect::WalkSpeedBonus;
    PrecisionCard.Magnitude = 1e-10;
    TestFalse(TEXT("An increase lost at movement's float precision is ineligible"),
        GirlSavior::ExpeditionUpgrades::ProjectImprovedValue(MakeStarterBuild(), PrecisionCard).IsSet());
    PrecisionCard.Effect = EEffect::TorchRadiusMultiplier;
    PrecisionCard.Magnitude = 1e40;
    TestFalse(TEXT("A radius outside the light's float range is ineligible"),
        GirlSavior::ExpeditionUpgrades::ProjectImprovedValue(MakeStarterBuild(), PrecisionCard).IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorUpgradeRewardAndConfirmationTest,
    "GirlSavior.Expeditions.Upgrades.RewardAndConfirmation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGirlSaviorUpgradeRewardAndConfirmationTest::RunTest(const FString& Parameters)
{
    const auto& Catalog = MakeStarterCatalog();
    auto& Run = *NewObject<UGirlSaviorExpeditionUpgradeRun>();
    FText Error;
    TestTrue(TEXT("The run initializes"), Run.TryInitialize(TestRunId, Catalog, Error));
    TestFalse(TEXT("A stale run cannot queue a reward"), Run.TryQueueReward(FGuid::NewGuid(), FirstHearth));
    TestTrue(TEXT("First source queues"), Run.TryQueueReward(TestRunId, FirstHearth));
    TestFalse(TEXT("Queued source is admitted once"), Run.TryQueueReward(TestRunId, FirstHearth));
    TestTrue(TEXT("Second source queues behind the first"), Run.TryQueueReward(TestRunId, SecondHearth));
    const auto Build = MakeStarterBuild();
    if (!TestTrue(TEXT("The first offer resolves"), Run.TryResolveNextOffer(Build, Error)))
    {
        return false;
    }
    const auto Offer = *Run.GetPendingOffer();
    TestTrue(TEXT("The first source appears first"), Offer.Source == FirstHearth);
    TestFalse(TEXT("A visible source is admitted once"), Run.TryQueueReward(TestRunId, FirstHearth));
    TestFalse(TEXT("Reserving again cannot replace the visible offer"), Run.TryResolveNextOffer(Build, Error));

    const FName Choice = Offer.CardIds[0];
    int32 ApplyAttempts = 0;
    const auto Apply = [&](const FGirlSaviorExpeditionUpgradeCardDefinition& Card, FText& ApplyError)
    {
        ++ApplyAttempts;
        return Card.CardId == Choice;
    };
    TestFalse(TEXT("Unknown run is rejected"), Run.TryConfirmUpgrade(FGuid::NewGuid(), FirstHearth, Choice, Apply, Error));
    TestFalse(TEXT("Second source cannot confirm the first"), Run.TryConfirmUpgrade(TestRunId, SecondHearth, Choice, Apply, Error));
    TestFalse(TEXT("Unlisted card is rejected"), Run.TryConfirmUpgrade(TestRunId, FirstHearth, UpgradeTestStrongDischargeId, Apply, Error));
    TestEqual(TEXT("Rejected requests never apply"), ApplyAttempts, 0);
    TestFalse(TEXT("A failed application leaves the source available"), Run.TryConfirmUpgrade(TestRunId, FirstHearth, Choice,
        [](const FGirlSaviorExpeditionUpgradeCardDefinition&, FText&) { return false; }, Error));
    TestTrue(TEXT("The exact offer survives a failed application"), Run.GetPendingOffer()->CardIds == Offer.CardIds);
    TestEqual(TEXT("No card is acquired on failure"), Run.GetAcquiredCardIds().Num(), 0);

    TestTrue(TEXT("Confirm one card"), Run.TryConfirmUpgrade(TestRunId, FirstHearth, Choice,
        [&](const FGirlSaviorExpeditionUpgradeCardDefinition& Card, FText& ApplyError)
        {
            FText NestedError;
            TestFalse(TEXT("An application cannot confirm itself recursively"),
                Run.TryConfirmUpgrade(TestRunId, FirstHearth, Choice, Apply, NestedError));
            return Apply(Card, ApplyError);
        }, Error));
    TestEqual(TEXT("The effect applies once"), ApplyAttempts, 1);
    TestEqual(TEXT("One confirmed card is published"), Run.GetAcquiredCardIds().Num(), 1);
    TestNull(TEXT("The first offer is consumed"), Run.GetPendingOffer());
    TestFalse(TEXT("Consumed source cannot reward again"), Run.TryQueueReward(TestRunId, FirstHearth));
    TestFalse(TEXT("Stale button cannot double-apply"), Run.TryConfirmUpgrade(TestRunId, FirstHearth, Choice, Apply, Error));
    if (!TestTrue(TEXT("Second offer resolves after confirmation"), Run.TryResolveNextOffer(Build, Error)))
    {
        return false;
    }
    TestTrue(TEXT("The correct source resolves next"), Run.GetPendingOffer()->Source == SecondHearth);
    TestFalse(TEXT("The acquired card is excluded"), Run.GetPendingOffer()->CardIds.Contains(Choice));
    TestEqual(TEXT("Second offer has three remaining choices"), Run.GetPendingOffer()->CardIds.Num(), 3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorEliteUpgradeChanceTest,
    "GirlSavior.Expeditions.Upgrades.EliteChance",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGirlSaviorEliteUpgradeChanceTest::RunTest(const FString& Parameters)
{
    auto& Catalog = MakeStarterCatalog();
    const FName TargetId(TEXT("Hunt.Stonebreaker.Target"));
    const FName LowercaseTargetId(TEXT("hunt.stonebreaker.target"));
    FText Error;
    TestEqual(TEXT("Default elite chance is 35%"), Catalog.EliteDropChanceBasisPoints, 3500);
    TestEqual(TEXT("Default elite bronze weight"), Catalog.EliteWeights.Bronze, 45);
    TestEqual(TEXT("Default elite silver weight"), Catalog.EliteWeights.Silver, 40);
    TestEqual(TEXT("Default elite gold weight"), Catalog.EliteWeights.Gold, 15);
    Catalog.EliteDropChanceBasisPoints = -1;
    TestFalse(TEXT("Negative elite chance is rejected"), Catalog.ValidateCatalog(Error));
    Catalog.EliteDropChanceBasisPoints = 10001;
    TestFalse(TEXT("Elite chance above 100% is rejected"), Catalog.ValidateCatalog(Error));
    Catalog.EliteDropChanceBasisPoints = 3500;
    Catalog.EliteWeights.Gold = -1;
    TestFalse(TEXT("Negative elite weight is rejected"), Catalog.ValidateCatalog(Error));
    Catalog.EliteWeights.Gold = 15;

    const auto CheckRoll = [&](const TCHAR* Case, const FGuid& RunId, int32 ChanceBasisPoints, bool bExpected)
    {
        Catalog.EliteDropChanceBasisPoints = ChanceBasisPoints;
        auto& Run = *NewObject<UGirlSaviorExpeditionUpgradeRun>();
        if (!TestTrue(TEXT("The elite reward run initializes"), Run.TryInitialize(RunId, Catalog, Error)))
        {
            return;
        }
        TestFalse(TEXT("A stale run cannot consume the chance"), Run.TryRollEliteReward(FGuid(), TargetId));
        TestFalse(TEXT("The target starts unchecked"), Run.HasCheckedEliteReward(TargetId));
        TestEqual(Case, Run.TryRollEliteReward(RunId, TargetId), bExpected);
        TestTrue(TEXT("Both hits and misses consume the chance"), Run.HasCheckedEliteReward(LowercaseTargetId));
        TestFalse(TEXT("Repeated source checks cannot queue another reward"), Run.TryRollEliteReward(RunId, LowercaseTargetId));
        TestEqual(TEXT("Only a hit queues an offer"), Run.HasQueuedRewards(), bExpected);
    };

    CheckRoll(TEXT("Fixed GUID misses"), FGuid(10, 4, 2, 1), 3500, false);
    CheckRoll(TEXT("Changing the first GUID word changes the result"), FGuid(11, 4, 2, 1), 3500, true);
    CheckRoll(TEXT("Sample 3499 succeeds"), FGuid(10, 4, 2, 13837), 3500, true);
    CheckRoll(TEXT("Sample 3500 fails"), FGuid(10, 4, 2, 5458), 3500, false);
    CheckRoll(TEXT("Zero threshold never queues"), FGuid(10, 4, 2, 13837), 0, false);
    CheckRoll(TEXT("Full threshold always queues"), FGuid(10, 4, 2, 5458), 10000, true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorEliteUpgradeOfferTest,
    "GirlSavior.Expeditions.Upgrades.EliteOffer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGirlSaviorEliteUpgradeOfferTest::RunTest(const FString& Parameters)
{
    auto& Catalog = MakeStarterCatalog();
    Catalog.EliteDropChanceBasisPoints = 10000;
    const FGirlSaviorUpgradeSourceKey Elite{EGirlSaviorUpgradeSourceKind::Elite, TEXT("Hunt.Stonebreaker.Target")};
    const FText TargetDisplayName = FText::FromString(TEXT("Stonebreaker"));
    FText Error;
    auto& Run = *NewObject<UGirlSaviorExpeditionUpgradeRun>();
    auto Build = MakeStarterBuild();
    Build.ResolvedPhysicalResistance = 1.0;
    if (!TestTrue(TEXT("The elite reward run initializes"), Run.TryInitialize(TestRunId, Catalog, Error)))
    {
        return false;
    }

    TestTrue(TEXT("The capped build without support still qualifies"),
        Run.CanOfferThreeCards(Build, EGirlSaviorUpgradeSourceKind::Elite));
    TestFalse(TEXT("The guaranteed hearth path cannot queue Elite"), Run.TryQueueReward(TestRunId, Elite));
    TestTrue(TEXT("The successful elite roll enters the existing offer queue"),
        Run.TryRollEliteReward(TestRunId, Elite.InstanceId, TargetDisplayName));
    if (!TestTrue(TEXT("The queued elite offer resolves"), Run.TryResolveNextOffer(Build, Error)))
    {
        return false;
    }
    const auto& Offer = *Run.GetPendingOffer();
    TestTrue(TEXT("The offer retains the elite key"), Offer.Source == Elite);
    TestTrue(TEXT("The offer retains its display name"), Offer.SourceDisplayName.EqualTo(TargetDisplayName));
    TestEqual(TEXT("There are three distinct eligible cards"), TSet<FName>(Offer.CardIds).Num(), 3);
    TestFalse(TEXT("Capped physical resistance removes Hard Skin"), Offer.CardIds.Contains(HardSkinId));
    TestFalse(TEXT("Missing Liora removes Strong Discharge"), Offer.CardIds.Contains(UpgradeTestStrongDischargeId));

    FGirlSaviorExpeditionCheckpointUpgrades Saved;
    Run.CaptureCheckpoint(Saved);
    auto& Restored = *NewObject<UGirlSaviorExpeditionUpgradeRun>();
    TestTrue(TEXT("Initialize the same catalog and run for restore"), Restored.TryInitialize(TestRunId, Catalog, Error));
    const auto ResolveElite = [&](const FGirlSaviorUpgradeSourceKey& Source, FText& DisplayName)
    {
        DisplayName = TargetDisplayName;
        return Source == Elite;
    };
    TestTrue(TEXT("Restore the pending offer without drawing cards"), Restored.TryRestoreCheckpoint(Saved, ResolveElite));
    if (!TestNotNull(TEXT("The restored offer is pending"), Restored.GetPendingOffer())) { return false; }
    TestTrue(TEXT("Keep the exact order, elite source and display text"), Restored.GetPendingOffer()->CardIds == Offer.CardIds
        && Restored.GetPendingOffer()->Source == Elite && Restored.GetPendingOffer()->SourceDisplayName.EqualTo(TargetDisplayName));
    TestFalse(TEXT("An admitted roll cannot be performed twice"), Restored.TryRollEliteReward(TestRunId, Elite.InstanceId));

    Catalog.EliteWeights.Silver = 0;
    auto& BronzeOnlyRun = *NewObject<UGirlSaviorExpeditionUpgradeRun>();
    if (!TestTrue(TEXT("The catalog can exclude silver for Elite"), BronzeOnlyRun.TryInitialize(TestRunId, Catalog, Error)))
    {
        return false;
    }
    Build.ConfirmedSupportSlots[1] = {TEXT("Liora"), TEXT("ChainLightning"), 12.0};
    Build.ResolvedTorchRadiusCm = 0.0;
    TestTrue(TEXT("The corresponding build still qualifies at a hearth"), BronzeOnlyRun.CanOfferThreeCards(Build));
    TestFalse(TEXT("Source-specific weight removes the third eligible card"),
        BronzeOnlyRun.CanOfferThreeCards(Build, EGirlSaviorUpgradeSourceKind::Elite));
    TestTrue(TEXT("The elite reward enters the queue with its own weights"),
        BronzeOnlyRun.TryRollEliteReward(TestRunId, Elite.InstanceId));
    TestFalse(TEXT("Resolving the offer also honors the source-specific weight"), BronzeOnlyRun.TryResolveNextOffer(Build, Error));
    TestTrue(TEXT("An unresolved reward remains queued"), BronzeOnlyRun.HasQueuedRewards());
    return true;
}

#endif
