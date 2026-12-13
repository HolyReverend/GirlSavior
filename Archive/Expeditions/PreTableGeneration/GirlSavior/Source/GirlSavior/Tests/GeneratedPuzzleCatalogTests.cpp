#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutPlanner.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGeneratedPuzzleCatalogTest,
    "GirlSavior.ExpeditionRoomSelection.Layout.SavedPuzzleCatalog",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGeneratedPuzzleCatalogTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    using namespace GirlSavior::ExpeditionSelection;
    using EPuzzleRole = EGirlSaviorExpeditionPuzzleRole;
    using EGatePurpose = EGirlSaviorExpeditionGatePurpose;

    const auto* Catalog = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraPuzzles.DA_ExpeditionAssembly_RescueLioraPuzzles"));
    if (!TestNotNull(TEXT("Load the saved Step 15 catalog"), Catalog))
    {
        return false;
    }
    for (const FString& Error : Catalog->GetAssemblyValidationErrors())
    {
        AddError(Error);
    }
    TestEqual(TEXT("Step 15 has a distinct catalog revision"), Catalog->Revision, 2);

    FGirlSaviorExpeditionAssemblyRequest Request;
    Request.MissionId = Catalog->MissionId;
    Request.ObjectiveId = Catalog->ObjectiveId;
    Request.Budget = ResolveExpeditionLaunchBudget(Catalog->Profile, {});
    TOptional<int32> SideSeed;
    TOptional<int32> GateSeed;
    TOptional<int32> OrdinarySeed;
    for (int32 Seed = 0; Seed < 256 && (!SideSeed.IsSet() || !GateSeed.IsSet() || !OrdinarySeed.IsSet()); ++Seed)
    {
        Request.Seed = Seed;
        FGirlSaviorResolvedExpeditionLayout Layout;
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        if (!TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics))
        {
            AddError(FString::Printf(TEXT("Saved puzzle catalog seed %d: %s"), Seed, *Diagnostics.Reason));
            return false;
        }
        TestTrue(TEXT("Admit each saved placement on replay"), ValidateResolvedExpeditionLayout(Layout, *Catalog, Diagnostics));
        if (Layout.PathLength == 12 && Layout.Puzzle.IsSet() && !GateSeed.IsSet())
        {
            TestTrue(TEXT("Long witness selects Gate I"),
                Layout.Puzzle->Role == EPuzzleRole::Blocking && Layout.Puzzle->Tier == 1
                && Layout.Connections.ContainsByPredicate([&Layout](const auto& Connection)
                    { return Connection.ConnectionId == Layout.Puzzle->GateConnectionId && Connection.GatePurpose == EGatePurpose::Puzzle; }));
            GateSeed = Seed;
        }
        if (Layout.PathLength == 11 && Layout.Puzzle.IsSet() && !SideSeed.IsSet())
        {
            TestTrue(TEXT("Short witness selects the closest compatible side tier"),
                Layout.bHasPocket && Layout.Puzzle->Role == EPuzzleRole::Side && Layout.Puzzle->Tier == 1);
            SideSeed = Seed;
        }
        if (Layout.PathLength == 11 && !Layout.Puzzle.IsSet() && !OrdinarySeed.IsSet())
        {
            OrdinarySeed = Seed;
        }
    }
    TestTrue(TEXT("Find a short side witness, long gate witness, and short ordinary control"),
        SideSeed.IsSet() && GateSeed.IsSet() && OrdinarySeed.IsSet());
    if (SideSeed.IsSet() && GateSeed.IsSet() && OrdinarySeed.IsSet())
    {
        AddInfo(FString::Printf(TEXT("15D SAVED PUZZLE SEEDS side=%d gate=%d ordinary=%d"),
            SideSeed.GetValue(), GateSeed.GetValue(), OrdinarySeed.GetValue()));
        auto* InvalidSideCatalog = DuplicateObject(Catalog, GetTransientPackage());
        for (auto& Variant : InvalidSideCatalog->Variants)
        {
            if (Variant.PuzzleRole == EPuzzleRole::Side)
            {
                Variant.PuzzleAnchors.Plates[1] = Variant.PuzzleAnchors.Plates[0];
            }
        }
        Request.Seed = SideSeed.GetValue();
        FGirlSaviorResolvedExpeditionLayout Layout;
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        TestTrue(TEXT("Overlapping optional puzzle anchors substitute an ordinary pocket before travel"),
            TryBuildExpeditionLayout(Request, *InvalidSideCatalog, Layout, Diagnostics)
            && Layout.bHasPocket && !Layout.Puzzle.IsSet());
    }
    FGirlSaviorExpeditionProgressInputs LateProgress;
    LateProgress.HeroLevel = 7;
    Request.Budget = ResolveExpeditionLaunchBudget(Catalog->Profile, LateProgress);
    TOptional<int32> TierIIISeed;
    for (int32 Seed = 0; Seed < 128 && !TierIIISeed.IsSet(); ++Seed)
    {
        Request.Seed = Seed;
        FGirlSaviorResolvedExpeditionLayout Layout;
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        if (TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics) && Layout.PathLength == 11
            && Layout.Puzzle.IsSet() && Layout.Puzzle->Role == EPuzzleRole::Side && Layout.Puzzle->Tier == 3)
        {
            TierIIISeed = Seed;
        }
    }
    TestTrue(TEXT("Raised launch budget admits a generated III pocket"), TierIIISeed.IsSet());
    if (TierIIISeed.IsSet())
    {
        AddInfo(FString::Printf(TEXT("15D SAVED PUZZLE TIER III SEED side=%d"), TierIIISeed.GetValue()));
    }
    return true;
}

#endif
