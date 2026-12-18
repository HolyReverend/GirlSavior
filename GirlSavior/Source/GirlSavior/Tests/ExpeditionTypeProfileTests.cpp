#if WITH_DEV_AUTOMATION_TESTS

#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSavedExpeditionTypeProfiles,
    "GirlSavior.ExpeditionTypeProfiles.SavedCatalogAndBaseline", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSavedExpeditionTypeProfiles::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionSelection;
    const auto* Catalog = LoadObject<UGirlSaviorExpeditionCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionCatalog.DA_ExpeditionCatalog"));
    if (!TestNotNull(TEXT("Saved Camp expedition catalog"), Catalog)
        || !TestEqual(TEXT("Five saved type profile bindings"), Catalog->TypeProfiles.Num(), 5))
    {
        return false;
    }

    const FGirlSaviorExpeditionProgressInputs ProgressInputs[] = {
        {}, {5, 2, 1, 6, 4, 4}, {10, 3, 3, 18, 18, 12},
    };
    int32 TypedCards = 0;
    TSet<EGirlSaviorExpeditionSelectionProfile> ResolvedTypes;
    for (const UGirlSaviorExpeditionDefinition* Card : Catalog->Expeditions)
    {
        const auto Type = UGirlSaviorExpeditionCatalog::GetExpeditionType(Card->Mode);
        if (!Type.IsSet())
        {
            continue;
        }
        ++TypedCards;
        ResolvedTypes.Add(*Type);
        FText Error;
        FGirlSaviorExpeditionTypeSnapshot Snapshot;
        if (!TestTrue(Card->MissionId.ToString(), Catalog->TryResolveDepartureType(Card->Mode, Snapshot, Error))
            || !TestTrue(TEXT("Valid saved snapshot"), Snapshot.IsValid()))
        {
            AddError(Error.ToString());
            continue;
        }
        TestEqual(TEXT("Card uses its own type"), Snapshot.Tuning.Type, *Type);
        TestEqual(TEXT("Saved revision starts at 1"), Snapshot.Revision, 1);
        TestTrue(TEXT("All saved tuning equals the baseline"), Snapshot.Tuning == MakeLegacyExpeditionTypeTuning(*Type));
        for (const auto& Inputs : ProgressInputs)
        {
            const auto Before = ResolveExpeditionLaunchBudget(*Type, Inputs);
            const auto After = ResolveExpeditionLaunchBudget(Snapshot, Inputs);
            TestEqual(TEXT("Budget"), After.DifficultyBudget, Before.DifficultyBudget);
            for (bool bRisk : {false, true})
            {
                TestEqual(TEXT("Tier"), ResolveExpeditionContentTier(After, bRisk), ResolveExpeditionContentTier(Before, bRisk));
                TestTrue(TEXT("Ordinary wave settings"), ResolveExpeditionWaveSettings(After, bRisk, {})
                    == ResolveExpeditionWaveSettings(Before, bRisk, {}));
            }
        }
    }
    TestEqual(TEXT("Three rescues, two searches, two gathering records, hunt and survey"), TypedCards, 9);
    TestEqual(TEXT("All five types are used"), ResolvedTypes.Num(), 5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionTypeProfileEdit,
    "GirlSavior.ExpeditionTypeProfiles.EditAndFrozenBudget", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionTypeProfileEdit::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionSelection;
    using namespace GirlSavior::ExpeditionAssembly;
    auto* Profile = LoadObject<UGirlSaviorExpeditionTypeProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/TypeProfiles/DA_ExpeditionType_Rescue.DA_ExpeditionType_Rescue"));
    if (!TestNotNull(TEXT("Saved Rescue type profile"), Profile))
    {
        return false;
    }
    const auto Original = Profile->Settings;
    ON_SCOPE_EXIT { Profile->Settings = Original; };
    auto Invalid = Original;
    Invalid.Tuning.WaveRefillVacancies = 0;
    TestFalse(TEXT("Refill threshold cannot equal the target count"), Invalid.IsValid());
    ++Profile->Settings.Revision;
    Profile->Settings.Tuning.EarlyWaveIntervalSeconds += 2.0;
    Profile->Settings.Tuning.LateWaveIntervalSeconds += 2.0;
    TestTrue(TEXT("Edited type is valid"), Profile->Settings.IsValid());

    const auto Before = ResolveExpeditionLaunchBudget(Original, {});
    const auto After = ResolveExpeditionLaunchBudget(Profile->Settings, {});
    TestTrue(TEXT("An issued budget keeps the original tuning"), Before.TypeSnapshot == Original);
    TestTrue(TEXT("New budgets use the edited settings"), After.TypeSnapshot == Profile->Settings);
    const auto ResolveOrdinaryInterval = [](const FGirlSaviorExpeditionLaunchBudget& Budget)
    {
        FGirlSaviorExpeditionWaveLimits Limits;
        Limits.BaseIntervalSeconds = Budget.GetTypeTuning().EarlyWaveIntervalSeconds;
        return ResolveExpeditionWaveSettings(Budget, false, Limits).IntervalSeconds;
    };
    TestEqual(TEXT("Only new waves use the edited interval"),
        ResolveOrdinaryInterval(After), ResolveOrdinaryInterval(Before) + 2.0);
    return true;
}

#endif
