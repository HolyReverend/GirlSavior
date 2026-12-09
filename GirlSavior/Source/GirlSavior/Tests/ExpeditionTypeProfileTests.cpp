#if WITH_DEV_AUTOMATION_TESTS

#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutPlanner.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSavedExpeditionTypeProfiles,
    "GirlSavior.ExpeditionTypeProfiles.SavedCatalogAndBaseline", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSavedExpeditionTypeProfiles::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionSelection;
    using EType = EGirlSaviorExpeditionSelectionProfile;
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
    TSet<EType> ResolvedTypes;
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
            for (int32 Delta : {-1, 0, 1})
            {
                TestEqual(TEXT("Main path length"), ResolveExpeditionPathLength(After, 9, Delta),
                    ResolveExpeditionPathLength(Before, 9, Delta));
            }
            for (bool bRisk : {false, true})
            {
                TestEqual(TEXT("Tier"), ResolveExpeditionContentTier(After, bRisk), ResolveExpeditionContentTier(Before, bRisk));
                TestTrue(TEXT("Ordinary wave settings"), ResolveExpeditionWaveSettings(After, bRisk, {})
                    == ResolveExpeditionWaveSettings(Before, bRisk, {}));
            }
        }
    }
    TestEqual(TEXT("Two Gathering, two Weapon Search and three other production cards"), TypedCards, 7);
    TestEqual(TEXT("All five types are used"), ResolvedTypes.Num(), 5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionTypeProfileEdit,
    "GirlSavior.ExpeditionTypeProfiles.EditAndRecordedLayout", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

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

    const TCHAR* AssemblyPaths[] = {
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLiora.DA_ExpeditionAssembly_RescueLiora"),
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraPuzzles.DA_ExpeditionAssembly_RescueLioraPuzzles"),
    };
    for (const TCHAR* Path : AssemblyPaths)
    {
        const auto* Assembly = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr, Path);
        if (!TestNotNull(FString(Path), Assembly))
        {
            continue;
        }
        FString Reason;
        Invalid = Original;
        Invalid.Tuning.MaximumPathLength = 10;
        TestFalse(TEXT("Profile cannot exclude the shortest mandatory Rescue route"),
            ValidateExpeditionTypeForAssembly(Invalid, *Assembly, Reason));
        Invalid = Original;
        Invalid.Tuning.MaximumGroupSize = 1;
        TestFalse(TEXT("The mandatory repeat must fit Pursuer plus the introduced role"),
            ValidateExpeditionTypeForAssembly(Invalid, *Assembly, Reason));
        TestTrue(TEXT("Saved profile compatible with this saved assembly catalog"),
            ValidateExpeditionTypeForAssembly(Original, *Assembly, Reason));
        bool bSawAdjustedWave = false;
        for (const int32 Seed : {2, 7, 11, 24})
        {
            FGirlSaviorExpeditionAssemblyRequest Request;
            Request.MissionId = Assembly->MissionId;
            Request.ObjectiveId = Assembly->ObjectiveId;
            Request.Seed = Seed;
            Request.Budget = ResolveExpeditionLaunchBudget(Assembly->Profile, {});
            FGirlSaviorResolvedExpeditionLayout Legacy, Recorded, Edited;
            FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
            if (!TryBuildExpeditionLayout(Request, *Assembly, Legacy, Diagnostics))
            {
                continue;
            }
            Request.Budget = ResolveExpeditionLaunchBudget(Original, {});
            if (!TestTrue(TEXT("Baseline type builds same seed"), TryBuildExpeditionLayout(Request, *Assembly, Recorded, Diagnostics)))
            {
                continue;
            }
            TestTrue(TEXT("Identical baseline room and connection records"), Recorded.Rooms == Legacy.Rooms
                && Recorded.Connections == Legacy.Connections && Recorded.Puzzle == Legacy.Puzzle);
            Request.Budget = ResolveExpeditionLaunchBudget(Profile->Settings, {});
            if (!TestTrue(TEXT("Edited profile admits a fresh run"), TryBuildExpeditionLayout(Request, *Assembly, Edited, Diagnostics)))
            {
                continue;
            }
            TestTrue(TEXT("Recorded layout admits using frozen settings"), ValidateResolvedExpeditionLayout(Recorded, *Assembly, Diagnostics));
            TestEqual(TEXT("Recorded revision remains 1"), Recorded.Request.Budget.TypeSnapshot.Revision, 1);
            TestEqual(TEXT("New run uses edited revision"), Edited.Request.Budget.TypeSnapshot.Revision, 2);
            bSawAdjustedWave |= Edited.Rooms != Recorded.Rooms;
        }
        TestTrue(TEXT("The edit affects at least one resolved wave"), bSawAdjustedWave);
    }
    return true;
}

#endif
