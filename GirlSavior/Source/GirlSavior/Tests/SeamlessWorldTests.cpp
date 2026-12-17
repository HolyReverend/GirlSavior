#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPreparation.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Passages/GirlSaviorPassageSession.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeamlessAdmission, "GirlSavior.Seamless.Admission",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeamlessAdmission::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::Passage;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    UWorld* Other = UWorld::CreateWorld(EWorldType::Game, false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); Other->DestroyWorld(false); };
    FSession Session;
    FGirlSaviorDoorProjection View;
    View.Door = {TEXT("ResourceGathering.Weapon"), TEXT("ResourceGathering.Weapon"), TEXT("Abyss.Start"),
        TEXT("Gathering"), EGirlSaviorExpeditionResultRunType::ResourceGathering};
    View.CampaignId = FGuid::NewGuid();
    const FName Door = View.Door.DoorId;
    TestFalse(TEXT("Unavailable"), Session.Begin(*World, View, Door));
    View.Availability = EGirlSaviorVisitAvailability::Available;
    TestFalse(TEXT("Wrong door"), Session.Begin(*World, View, TEXT("Other")));
    TestFalse(TEXT("Tangency"), CrossesOpening({-1., 110.}, {-1., 30.}, 34.));
    TestFalse(TEXT("Wrong way"), CrossesOpening({5., 0.}, {-50., 0.}, 34.));
    TestFalse(TEXT("Outside jamb"), CrossesOpening({-1., 160.}, {90., 100.}, 34.));
    TestTrue(TEXT("Swept lane before diagonal exit"), CrossesOpening({-15., 117.}, {80., 150.}, 34.));
    TestFalse(TEXT("Held across the seal"), CanSeal(66., 34., 32.));
    TestTrue(TEXT("Cleared inbound"), CanSeal(-69., 34., 32.));
    FTicket Last;
    for (int32 Cycle = 0; Cycle < 12; ++Cycle)
    {
        TestTrue(TEXT("Single admission"), Session.Begin(*World, View, Door));
        const FTicket Current = Session.Ticket();
        TestFalse(TEXT("Duplicate"), Session.Begin(*World, View, Door));
        TestFalse(TEXT("Stale after teardown"), Session.Accepts(Last, *World, View.CampaignId, 0));
        TestFalse(TEXT("Wrong world"), Session.Accepts(Current, *Other, View.CampaignId, 0));
        TestFalse(TEXT("Different generation"), Session.Accepts(Current, *World, View.CampaignId, 1));
        TestFalse(TEXT("Wrong campaign"), Session.Accepts(Current, *World, FGuid::NewGuid(), 0));
        FTicket Wrong = Current;
        Wrong.TransitionId = FGuid::NewGuid();
        TestFalse(TEXT("Different transition"), Session.Accepts(Wrong, *World, View.CampaignId, 0));
        TestTrue(TEXT("Matching response"), Session.Accepts(Current, *World, View.CampaignId, 0));
        TestFalse(TEXT("No direct combat"), Session.Advance(GirlSavior::Passage::EPhase::Active));
        if (Cycle % 3 == 2)
        {
            TestTrue(TEXT("Isolate"), Session.Advance(GirlSavior::Passage::EPhase::IsolatedEntry));
            TestTrue(TEXT("Mock arrival"), Session.Advance(GirlSavior::Passage::EPhase::Active));
            TestTrue(TEXT("Return"), Session.Advance(GirlSavior::Passage::EPhase::IsolatedReturn));
        }
        if (Cycle % 3 != 0)
        {
            TestTrue(TEXT("Cancel or return"), Session.Advance(GirlSavior::Passage::EPhase::Inbound));
            TestFalse(TEXT("Cancelled callback"), Session.Accepts(Current, *World, View.CampaignId, 0));
            TestFalse(TEXT("Inbound locked"), Session.Begin(*World, View, Door));
        }
        Last = Current;
        Session.Invalidate(*World);
        TestTrue(TEXT("No pending ticket"), Session.Phase() == GirlSavior::Passage::EPhase::Camp && !Session.Ticket().TransitionId.IsValid());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeamlessThresholds, "GirlSavior.Seamless.Thresholds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeamlessThresholds::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::Passage;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    for (bool bTurn : {false, true})
    {
        const FTransform First(FVector(0, bTurn ? 5000. : 0., 0));
        const FTransform Second = AttachSecondGallery(First, bTurn);
        const FVector Join = First.TransformPosition({2400,0,0});
        TestTrue(TEXT("Shared midpoint"), Join.Equals(Second.GetLocation()));
        TestTrue(TEXT("Attachment direction"), Second.GetUnitAxis(EAxis::X).Equals(bTurn ? FVector::RightVector : FVector::ForwardVector));
        const auto CheckFloor = [&](FTransform Frame)
        {
            AActor* Owner = World->SpawnActor<AActor>();
            auto* Slab = NewObject<UBoxComponent>(Owner);
            Owner->SetRootComponent(Slab);
            Slab->SetBoxExtent(FVector(1200,400,20));
            Slab->SetCollisionProfileName(TEXT("BlockAll"));
            Slab->SetWorldLocationAndRotation(Frame.TransformPosition({1200,0,-20}), Frame.GetRotation());
            Slab->RegisterComponent();
        };
        CheckFloor(First);
        CheckFloor(Second);
        auto* Gate = World->SpawnActor<AGirlSaviorCombatDoor>(Join + FVector(0,0,150), First.Rotator());
        Gate->SetOpen(false);
        FVector A = Join + FVector(-200,0,92);
        FVector B = Join + FVector(200,0,92);
        const auto Blocked = [&](ECollisionChannel Channel)
        {
            return World->SweepTestByChannel(A, B, FQuat::Identity, Channel, FCollisionShape::MakeCapsule(34.f, 88.f));
        };
        TestTrue(TEXT("Closed gate blocks sweep, targeting, projectiles and navigation"),
            Blocked(ECC_Pawn) && Blocked(GirlSaviorCombatChannels::HeroProjectile)
            && Blocked(GirlSaviorCombatChannels::EnemyProjectile) && Blocked(GirlSaviorCombatChannels::Occluder)
            && Gate->Crosses(A, B, 34.f) && Gate->FindComponentByClass<UGirlSaviorDoorNavModifier>()->IsNavigationRelevant());
        Gate->SetOpen(true);
        TestFalse(TEXT("Open passage"), Blocked(ECC_Pawn));
        for (const FTransform& Frame : {First, Second})
        {
            for (double Lane : {-350., 0., 350.})
            {
                for (int32 X = 5; X < 2400; X += 40)
                {
                    const FVector Point = Frame.TransformPosition({double(X), Lane, 5});
                    if (!World->LineTraceTestByChannel(Point, Point - FVector(0,0,10), ECC_Pawn))
                    {
                        AddError(TEXT("Missing support under gallery"));
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeamlessCardPreference, "GirlSavior.Seamless.CardPreference",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeamlessCardPreference::RunTest(const FString& Parameters)
{
    auto* Catalog = LoadObject<UGirlSaviorCampDefinition>(nullptr, TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Camp"), Catalog)) return false;
    FGirlSaviorCampPreparation Draft;
    Draft.Begin(*Catalog);
    Draft.bKeepGatheringPreference = true;
    FText Error;
    const FName Gathering = TEXT("ResourceGathering.Weapon");
    TestTrue(TEXT("Gathering"), Draft.SelectMission(Gathering, *Catalog, Error));
    Draft.bSearchForLioraRing = true;
    bool bInspected = false;
    for (const FName Mission : Catalog->GetListedMissionIds())
    {
        if (Mission != Gathering && Draft.SelectMission(Mission, *Catalog, Error)) { bInspected = true; break; }
    }
    TestTrue(TEXT("Inspection preserves request"), bInspected && Draft.SelectMission(Gathering, *Catalog, Error)
        && Draft.bSearchForLioraRing);
    return true;
}
#endif
