#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootTypes.h"
#include "Expeditions/Puzzles/GirlSaviorMirrorBoard.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleRewards.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "Materials/MaterialInstance.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMirrorCircuitTest, "GirlSavior.Expeditions.MagicMirrors.Circuit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMirrorCircuitTest::RunTest(const FString&)
{
    using namespace GirlSavior::Mirrors;
    for (int32 Tier = 1; Tier <= 3; ++Tier)
    {
        const uint8 Win = Tier == 1 ? 3 : Tier == 2 ? 6 : 5;
        int32 Count = 0;
        for (int32 Raw = 0; Raw <= 255; ++Raw)
        {
            const uint8 Pose = uint8(Raw);
            const bool bLegal = Tier == 1 ? Raw < 4 : Raw < 8 && (Tier != 2 || (Raw != 5 && Raw != 7));
            TestEqual(TEXT("Only specified angles are valid"), IsValidPose(Tier, Pose), bLegal);
            if (!bLegal) { continue; }
            ++Count;
            const auto Projection = GirlSavior::Mirrors::Trace(Tier, Pose);
            TestEqual(TEXT("Exactly one complete circuit"), Projection.IsSolved(Tier), Pose == Win);
            TestEqual(TEXT("Reset preserves the layout"), AfterAction(Tier, Pose, FrameCount(Tier)), uint8(0));
            for (int32 Index = 0; Index < FrameCount(Tier); ++Index)
            {
                uint8 Next = Pose;
                const int32 Stops = Tier == 2 && !Index ? 3 : 2;
                for (int32 Step = 1; Step <= Stops; ++Step)
                {
                    Next = AfterAction(Tier, Next, Index);
                    TestTrue(TEXT("Cycle returns only after its last detent"), IsValidPose(Tier, Next) && (Next == Pose) == (Step == Stops));
                }
            }
            for (const auto& Leg : Projection.Rays)
            {
                const int32 Index = int32(Leg.From);
                if (Index >= FrameCount(Tier)) { continue; }
                const ENode Source = Index ? ENode::A : Leg.Sign == ESign::Circle ? ENode::CircleLamp : ENode::TriangleLamp;
                const FVector Pivot = Anchor(Tier, Leg.From);
                const FVector Incoming = (Pivot-Anchor(Tier, Source)).GetSafeNormal();
                const FVector Outgoing = (Anchor(Tier, Leg.To)-Pivot).GetSafeNormal();
                const FVector Normal = FRotator(0,FrameYaw(Tier,Index,Detent(Tier,Pose,Index)),0).Vector();
                TestTrue(TEXT("Settled glass reflects toward the projected endpoint"), Incoming.MirrorByVector(Normal).Equals(Outgoing,.0001));
            }
            if (Tier == 3)
            {
                TestEqual(TEXT("Six signed legs"), Projection.Rays.Num(), 6);
                TestTrue(TEXT("Upper sign and dummy"), Projection.Top == (Pose & 2 ? ESign::None :
                    Pose & 1 ? ESign::Circle : ESign::Triangle) && Projection.Hits(ENode::Dummy) == bool(Pose & 2));
                TestTrue(TEXT("Lower sign and vase"), Projection.Bottom == (Pose & 4 ?
                    (Pose & 1 ? ESign::Triangle : ESign::Circle) : ESign::None) && Projection.Hits(ENode::Vase) == !(Pose & 4));
                TestEqual(TEXT("Only source legs focused with wrong lanes"),
                    Projection.Rays.FilterByPredicate([](const auto& Leg) { return Leg.bFocused; }).Num(),
                    Pose & 1 ? 4 + int32(!(Pose & 2)) + int32(bool(Pose & 4)) : 2);
            }
            else
            {
                const bool bLinked = (Pose & (Tier == 1 ? 1 : 4)) != 0;
                TestEqual(TEXT("Link control"), Projection.Hits(ENode::B), bLinked);
                TestEqual(TEXT("Dummy"), Projection.Hits(ENode::Dummy), !(Pose & 5));
                TestEqual(TEXT("Absorber"), Projection.Hits(ENode::Absorber), Tier == 2 && bool(Pose & 1));
                TestEqual(TEXT("Vase"), Projection.Hits(ENode::Vase), bLinked && !(Pose & 2));
            }
        }
        TestEqual(TEXT("Board cardinality"), Count, 2+Tier*2);
        for (const bool bReverse : {false,true})
        {
            const int32 Last = Tier == 3 ? 2 : 1;
            uint8 Pose = bReverse ? AfterAction(Tier, 0, Last) : 0;
            Pose = AfterAction(Tier, Pose, 0);
            if (Tier == 2) { Pose = AfterAction(Tier, Pose, 0); }
            if (!bReverse) { Pose = AfterAction(Tier, Pose, Last); }
            TestEqual(TEXT("GDD solution in either order"), Pose, Win);
        }

        FGirlSaviorSideChallenge Challenge;
        Challenge.Role = TEXT("MagicMirrors");
        Challenge.MirrorTier = Tier;
        Challenge.RoomId = TEXT("Room");
        Challenge.VariantId = Tier == 1 ? TEXT("Runtime.MagicMirrors") : Tier == 2 ? TEXT("Runtime.MagicMirrorsII") : TEXT("Runtime.MagicMirrorsIII");
        FGirlSaviorExpeditionCheckpointRoute Route;
        auto& Row = Route.Runtime.Puzzles.AddDefaulted_GetRef();
        Row.RoomId = Challenge.RoomId;
        Row.Tier = Tier;
        Row.VariantId = Challenge.VariantId;
        Row.FamilyId = Challenge.Role;
        Row.SwitchMask = Win;
        FGirlSaviorRunLootInit Init;
        TestFalse(TEXT("Misreported win rejected"), Challenge.Read(Route, Init));
        Row.bSolved = true;
        TestTrue(TEXT("Completed circuit restored"), Challenge.Read(Route, Init));
        Row.Tier = Tier + 1;
        TestFalse(TEXT("Mismatched tier rejected"), Challenge.Read(Route, Init));
        const auto Awards = GirlSavior::Puzzles::TieredSideAwards({{TEXT("TwilightAlloyShard"), 2}}, true, Tier);
        TestTrue(TEXT("Side uses its own tier and the exact middle bracket"), Awards.Num() == (Tier == 1 ? 1 : 2)
            && Awards.Last().Count == Tier + 2 && (Tier == 1 || (Awards[0].Count == Tier - 1 && Awards[0].MaterialId == TEXT("HardenedCore"))));
        TestTrue(TEXT("Independent of primary puzzle tier"), Awards == GirlSavior::Puzzles::TieredSideAwards(
            {{TEXT("HardenedCore"), 2}, {TEXT("TwilightAlloyShard"), 5}}, false, Tier));
    }
    FGirlSaviorExpeditionCheckpointRoute Legacy;
    auto& Main = Legacy.Runtime.Puzzles.AddDefaulted_GetRef();
    Main.Role = EGirlSaviorExpeditionPuzzleRole::Side;
    Main.FamilyId = TEXT("MusicalPlates");
    Main.Awards = {{TEXT("EchoThread"), 4}, {TEXT("ResonancePrism"), 1}};
    auto& Saved = Legacy.Runtime.Puzzles.AddDefaulted_GetRef();
    Saved.Tier = 1;
    Saved.RoomId = TEXT("LegacyRoom");
    Saved.CacheId = FGirlSaviorSideChallenge::Cache(Saved.RoomId);
    Saved.VariantId = TEXT("Runtime.Transit.MagicMirrors");
    Saved.FamilyId = TEXT("MagicMirrors");
    Saved.Awards = Legacy.Runtime.Puzzles[0].Awards;
    auto Binding = Legacy;
    Binding.Runtime.Puzzles[1].Awards = {{TEXT("EchoThread"), 3}};
    auto Altered = Legacy;
    Altered.Runtime.Puzzles[1].Awards[0].Count = 99;
    GirlSavior::Puzzles::PreserveLegacyMirrorAward(Altered, Binding);
    TestEqual(TEXT("An unrelated award cannot replace the admitted tier"),Binding.Runtime.Puzzles[1].Awards[0].Count,3);
    GirlSavior::Puzzles::PreserveLegacyMirrorAward(Legacy, Binding);
    TestTrue(TEXT("Historical tier I inherits the exact frozen primary award"), Binding.MatchesFrozenRuntimeRoute(Legacy)
        && Binding.Runtime.Puzzles[1].Awards == Saved.Awards);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMirrorBoardMotionTest, "GirlSavior.Expeditions.MagicMirrors.Motion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMirrorBoardMotionTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Mirror world"), World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    for (int32 Tier = 1; Tier <= 3; ++Tier)
    {
        auto* Cache = World->SpawnActor<AGirlSaviorLootCache>();
        auto* Board = World->SpawnActor<AGirlSaviorMirrorBoard>(FVector(800,200,0), FRotator(0,45,0));
        if (!TestTrue(TEXT("Installs complete board"), Board && Cache && Board->Install(Tier, 87, TEXT("MirrorRoom"), *Cache))) { break; }
        Board->DispatchBeginPlay();
        TestTrue(TEXT("Assembly has an active teardown path"),Board->IsActorInitialized() && Board->HasActorBegunPlay());
        if (Tier == 1)
        {
            FGirlSaviorSideChallenge Challenge;
            Challenge.RoomId = TEXT("OldRoom");
            Challenge.Role = TEXT("MagicMirrors");
            Challenge.VariantId = TEXT("Runtime.MagicMirrors");
            Challenge.MirrorTier = 1;
            Challenge.Reward = Cache;
            FGirlSaviorExpeditionCheckpointRoute Route;
            auto& Row = Route.Runtime.Puzzles.AddDefaulted_GetRef();
            Row.FamilyId = Challenge.Role;
            Row.RoomId = Challenge.RoomId;
            Row.Tier = 1;
            Row.VariantId = Challenge.VariantId;
            Row.CacheId = FGirlSaviorSideChallenge::Cache(Challenge.RoomId);
            Row.Awards = {{TEXT("EchoThread"),4},{TEXT("ResonancePrism"),1}};
            Row.SwitchMask = 2;
            FGirlSaviorRunLootInit Init;
            Init.RuntimePuzzleCacheAwards.Add(Row.CacheId, {{TEXT("EchoThread"),3}});
            TestTrue(TEXT("Historical reward enters the live ledger"), Challenge.Read(Route,Init)
                && Init.RuntimePuzzleCacheAwards.FindChecked(Row.CacheId) == Row.Awards);
            FGirlSaviorRunLootSnapshot Loot;
            Loot.Caches.Add(Row.CacheId).ResolvedAwards = Init.RuntimePuzzleCacheAwards.FindChecked(Row.CacheId);
            Challenge.SwitchMask = GirlSavior::Mirrors::AfterAction(1,Challenge.SwitchMask,1);
            TestTrue(TEXT("Recapture keeps the inherited reward"), Challenge.Capture(Route,Loot) && Row.SwitchMask == 0);
            FGirlSaviorRunLootInit Reload;
            TestTrue(TEXT("Second restore after a turn"), Challenge.Read(Route,Reload)
                && Reload.RuntimePuzzleCacheAwards.FindChecked(Row.CacheId) == Row.Awards);
        }
        const FVector Home = Cache->GetActorLocation();
        const uint8 Solution = Tier == 1 ? 3 : Tier == 2 ? 6 : 5;
        TInlineComponentArray<UProceduralMeshComponent*> Pieces(Board);
        for (const auto* Piece : Pieces)
        {
            TestTrue(TEXT("One cosmetic section with instance and no collision or navigation"), Piece->IsRegistered()
                && Piece->GetNumSections() == 1 && Cast<UMaterialInstance>(Piece->GetMaterial(0))
                && !Piece->CanEverAffectNavigation() && Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
        }
        Board->ShowBlockedAction(0);
        Board->Tick(.18f);
        TestTrue(TEXT("Local block response leaves the reward locked"),Board->IsActorTickEnabled() && !Board->IsRewardReady());
        Board->Tick(.5f);
        TestFalse(TEXT("Blocked cue retires"),Board->IsActorTickEnabled());
        Board->Project(1,true,0);
        Board->Tick(.07f);
        Board->Project(0,true,Tier == 3 ? 3 : 2);
        Board->Tick(.1f);
        Board->Project(Solution,true);
        Board->Tick(.425f);
        TestTrue(TEXT("Claim locked at half travel"), !Board->IsRewardReady()
            && FMath::IsNearlyEqual(FVector::Distance(Home, Cache->GetActorLocation()),47.5,.1));
        Board->Project(Solution,false);
        TestTrue(TEXT("Silent restore cancels travel"), Board->IsRewardReady() && Cache->GetActorLocation().Equals(Home)
            && !Board->IsActorTickEnabled());
        Board->SetClaimed(true);
        Board->Project(0,false);
        TestFalse(TEXT("Rewound board is not claimable"), Board->IsRewardReady());
        TestEqual(TEXT("No components added by projection"), TInlineComponentArray<UProceduralMeshComponent*>(Board).Num(), Pieces.Num());
        Board->Project(1,true,0);
        TestTrue(TEXT("Teardown during a turn"), Board->Destroy());
        TestTrue(TEXT("The cache has independent ownership"),IsValid(Cache));
        Cache->Destroy();
    }
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}
#endif
