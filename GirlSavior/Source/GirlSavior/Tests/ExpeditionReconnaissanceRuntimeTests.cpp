#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"
#include "Misc/AutomationTest.h"

namespace
{
using EPoint = EGirlSaviorExpeditionInteractionKind;
using EInsert = EGirlSaviorRoomInsert;
using ESide = EGirlSaviorRoomSide;

struct FReconnaissanceRouteFixture
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    AGirlSaviorRoomConnectionLayout* Layout = World->SpawnActor<AGirlSaviorRoomConnectionLayout>();
    AGirlSaviorCombatEncounter* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    AGirlSaviorExpeditionRoute* Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
    AGirlSaviorCombatDoor* FinalGate = nullptr;
    FGirlSaviorExpeditionSpec Spec;

    FReconnaissanceRouteFixture()
    {
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        Layout->Standard = NewObject<UGirlSaviorRoomConnectionStandard>(Layout);
        Spec.Mode = EGirlSaviorExpeditionMode::Reconnaissance;
        Spec.MissionId = Route->MissionId = TEXT("Reconnaissance.Fixture");
        Spec.RegionId = TEXT("Abyss.Start");
        Spec.Reconnaissance.TargetRegionId = TEXT("Abyss.Borderland");
        Spec.Reconnaissance.ObjectiveId = TEXT("Reconnaissance.Fixture.Survey");
        Spec.Reconnaissance.FirstLandmarkId = TEXT("Reconnaissance.Fixture.First");
        Spec.Reconnaissance.SecondLandmarkId = TEXT("Reconnaissance.Fixture.Second");
        Spec.Reconnaissance.MapFindInstanceId = TEXT("Reconnaissance.Fixture.Map");

        constexpr int32 RoomCount = 5;
        constexpr double RoomSpanCm = 800.0;
        for (int32 Index = 0; Index < RoomCount; ++Index)
        {
            const FVector Center(Index * RoomSpanCm, 0, 0);
            auto* Module = World->SpawnActor<AGirlSaviorExpeditionRoomModule>(Center, FRotator::ZeroRotator);
            Module->GetRootComponent()->SetMobility(EComponentMobility::Movable);
            Module->RoomInstanceId = FName(*FString::Printf(TEXT("SurveyRoom%d"), Index));
            Module->TemplateId = Module->RoomInstanceId;
            Module->FootprintInGridSteps = {4, 4};
            Module->AllowedYawQuarterTurns = {0};
            Module->CombatRoom = World->SpawnActor<AGirlSaviorCombatRoom>(Center, FRotator::ZeroRotator);
            Module->CombatRoom->RoomId = Module->RoomInstanceId;
            Module->CombatRoom->Volume->SetBoxExtent(FVector(400, 400, 150));
            auto& OpeningSet = Module->AllowedActiveOpeningSets.AddDefaulted_GetRef();
            for (const bool bEast : {false, true})
            {
                if (bEast ? Index == RoomCount - 1 : Index == 0) { continue; }
                auto& Opening = Module->Openings.AddDefaulted_GetRef();
                Opening.OpeningId = bEast ? TEXT("East") : TEXT("West");
                Opening.Side = bEast ? ESide::East : ESide::West;
                Opening.FormatId = Layout->Standard->FormatId;
                Opening.AllowedInserts = {EInsert::Arch, EInsert::Gate, EInsert::Wall};
                Opening.EntryTransformLocal = FTransform(FRotator(0, bEast ? 180 : 0, 0),
                    FVector(bEast ? 200 : -200, 0, 88));
                OpeningSet.OpeningIds.Add(Opening.OpeningId);
            }
            Layout->Rooms.Add(Module);
            Encounter->Rooms.Add(Module->CombatRoom);
            Spec.Rooms.Add({Module->RoomInstanceId, EGirlSaviorExpeditionRoomRule::PassThrough});

            if (Index == 0) { continue; }
            const bool bFinalSeam = Index == RoomCount - 1;
            if (bFinalSeam)
            {
                FinalGate = World->SpawnActor<AGirlSaviorCombatDoor>(Center + FVector(-400, 0, 150), FRotator::ZeroRotator);
                FinalGate->Bounds->SetBoxExtent(FVector(30, 175, 155));
                FinalGate->bStartsOpen = false;
                FinalGate->SetOpen(false);
            }
            auto* Previous = Layout->Rooms[Index - 1].Get();
            auto& Link = Layout->Connections.AddDefaulted_GetRef();
            Link.ConnectionId = FName(*FString::Printf(TEXT("SurveySeam%d"), Index));
            Link.First = {Previous->RoomInstanceId, TEXT("East")};
            Link.Second = {Module->RoomInstanceId, TEXT("West")};
            Link.InsertKind = bFinalSeam ? EInsert::Gate : EInsert::Arch;
            Link.InsertActor = bFinalSeam ? FinalGate : World->SpawnActor<AActor>();
            Previous->CombatRoom->Neighbors.Add({Module->CombatRoom.Get(), FinalGate});
            Module->CombatRoom->Neighbors.Add({Previous->CombatRoom.Get(), FinalGate});
        }

        Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>();
        Encounter->SafeArea->SafeVolume->SetBoxExtent(FVector(50));
        Route->EarlyExtraction = SpawnPoint(EPoint::EarlyExtraction, TEXT("SurveyEarlyExit"), 1);
        Route->FinalExtraction = SpawnPoint(EPoint::FinalExtraction, TEXT("SurveyFinalExit"), 4);
        auto& Fixed = Route->FixedReconnaissanceRoute;
        Fixed.Layout = Layout;
        Fixed.EarlyHubRoomId = Spec.Rooms[1].RoomId;
        Fixed.FirstLandmarkRoomId = Spec.Rooms[2].RoomId;
        Fixed.SecondLandmarkRoomId = Spec.Rooms[3].RoomId;
        Fixed.FinalGateConnectionId = Layout->Connections.Last().ConnectionId;
        Fixed.FirstLandmark = SpawnPoint(EPoint::ReconnaissanceLandmark, Spec.Reconnaissance.FirstLandmarkId, 2);
        Fixed.SecondLandmark = SpawnPoint(EPoint::ReconnaissanceLandmark, Spec.Reconnaissance.SecondLandmarkId, 3);
        Route->CheckpointLandmarks.Add(Fixed.FirstLandmark->SourceId, Fixed.FirstLandmark->GetActorTransform());
        Route->CheckpointLandmarks.Add(Fixed.SecondLandmark->SourceId, Fixed.SecondLandmark->GetActorTransform());
    }

    ~FReconnaissanceRouteFixture()
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    }

    AGirlSaviorExpeditionInteractionPoint* SpawnPoint(EPoint Kind, FName Id, int32 RoomIndex) const
    {
        auto* Point = World->SpawnActor<AGirlSaviorExpeditionInteractionPoint>(
            Layout->Rooms[RoomIndex]->GetActorLocation() + FVector(0, 0, 88), FRotator::ZeroRotator);
        Point->InteractionKind = Kind;
        Point->SourceId = Id;
        Point->InteractionVolume->SetBoxExtent(FVector(40, 40, 55));
        return Point;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorReconnaissanceRouteBindingTest,
    "GirlSavior.Expeditions.Reconnaissance.Route.Binding",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorReconnaissanceRouteBindingTest::RunTest(const FString& Parameters)
{
    {
        FReconnaissanceRouteFixture Fixture;
        Swap(Fixture.Encounter->Rooms[1], Fixture.Encounter->Rooms[2]);
        FText Error;
        const bool bBound = Fixture.Route->BindRoute(*Fixture.Encounter, Fixture.Spec, nullptr, false, Error);
        TestTrue(FString::Printf(TEXT("Binds by trusted room order [%s]"), *Error.ToString()), bBound);
        TestFalse(TEXT("New survey has an incomplete objective"), Fixture.Route->IsObjectiveComplete());
        TestFalse(TEXT("New survey leaves the final gate closed"), Fixture.FinalGate->IsOpen());
    }
    const auto Reject = [this](const TCHAR* Label, const auto& Mutate)
    {
        FReconnaissanceRouteFixture Fixture;
        Mutate(Fixture);
        FText Error;
        TestFalse(Label, Fixture.Route->BindRoute(*Fixture.Encounter, Fixture.Spec, nullptr, false, Error));
        TestFalse(TEXT("Invalid bindings have a diagnostic"), Error.IsEmpty());
    };
    Reject(TEXT("A missing landmark rejects admission"), [](auto& Fixture)
        { Fixture.Route->FixedReconnaissanceRoute.FirstLandmark = nullptr; });
    Reject(TEXT("Swapping the landmarks rejects admission"), [](auto& Fixture)
        { Swap(Fixture.Route->FixedReconnaissanceRoute.FirstLandmark, Fixture.Route->FixedReconnaissanceRoute.SecondLandmark); });
    Reject(TEXT("A duplicate landmark rejects admission"), [](auto& Fixture)
        { Fixture.SpawnPoint(EPoint::ReconnaissanceLandmark, Fixture.Spec.Reconnaissance.FirstLandmarkId, 2); });
    Reject(TEXT("An oversized action zone rejects admission"), [](auto& Fixture)
        { Fixture.Route->FixedReconnaissanceRoute.FirstLandmark->InteractionVolume->SetBoxExtent(FVector(500)); });
    Reject(TEXT("A missing checkpoint marker rejects admission"), [](auto& Fixture)
        { Fixture.Route->CheckpointLandmarks.Remove(Fixture.Spec.Reconnaissance.FirstLandmarkId); });
    Reject(TEXT("A lost retreat connection rejects admission"), [](auto& Fixture)
        { Fixture.Layout->Rooms[1]->CombatRoom->Neighbors.Reset(); });
    Reject(TEXT("A bypass around the gate rejects admission"), [](auto& Fixture)
        { Fixture.Layout->Rooms[1]->CombatRoom->Neighbors.Add({Fixture.Layout->Rooms[4]->CombatRoom.Get(), nullptr}); });
    return true;
}

#endif
