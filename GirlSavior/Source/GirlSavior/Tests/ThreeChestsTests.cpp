#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Puzzles/GirlSaviorThreeChestsPresentation.h"
#include "Expeditions/Puzzles/ThreeChestsLayout.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThreeChestsLayoutTest, "GirlSavior.Expeditions.ThreeChests.Layout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FThreeChestsLayoutTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ThreeChests;
    const FVector Center(8000,-13000,0);
    TSet<int32> Orders;
    for (int32 Seed = 0; Seed < 256; ++Seed)
    {
        const FLayout Layout(Center,Seed);
        const FLayout Restored(Center,Seed);
        int32 Order = 0;
        for (int32 Role = 0; Role < 3; ++Role)
        {
            const FVector Seat = Layout.Seats[Role].GetLocation();
            const FVector Action = Layout.Actions[Role].GetLocation();
            const double Across = FRotator(0,45,0).UnrotateVector(Seat - Center).Y;
            Order = Order * 3 + FMath::RoundToInt(Across / 290.) + 1;
            TestTrue(TEXT("Repeatable choice"),Layout.Choice(Role).Equals(Restored.Choice(Role)));
            TestTrue(TEXT("Within compact room, looking at player"),(Seat-Center).GetAbsMax() < 500
                && (Layout.Seats[Role].GetUnitAxis(EAxis::X) | (Action-Seat).GetSafeNormal2D()) > .99);
            for (int32 Other = 0; Other < Role; ++Other)
            {
                // A circle enclosing each reach box plus the 42 cm hero capsule is a conservative separation test.
                TestTrue(TEXT("Choice volumes cannot share a hero"),FVector::Dist2D(Action,Layout.Actions[Other].GetLocation())
                    > 2 * (ActionExtentCm.Size2D() + 42));
            }
        }
        Orders.Add(Order);
    }
    TestEqual(TEXT("All six seat orders"),Orders.Num(),6);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThreeChestsProjectionTest, "GirlSavior.Expeditions.ThreeChests.Projection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FThreeChestsProjectionTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ThreeChests;
    auto* World = UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    if (!TestNotNull(TEXT("Encounter"),Encounter)) { return false; }
    for (int32 Pass = 0; Pass < 2; ++Pass)
    {
        const FLayout Layout(FVector(1000,2000,0),Pass);
        auto* Scenery = World->SpawnActor<AStaticMeshActor>();
        Scenery->GetRootComponent()->SetMobility(EComponentMobility::Movable);
        FGirlSaviorSideChallenge Row;
        Row.Role = TEXT("ThreeChests");
        Row.RoomId = TEXT("Trial.End");
        Row.Reward = World->SpawnActor<AGirlSaviorLootCache>();
        Row.Reward->SetActorTransform(Layout.Reward);
        const FGuid Run(51,1,1,Pass);
        const double Start = FPlatformTime::Seconds();
        for (int32 Role = 0; Role < 3; ++Role)
        {
            auto* Chest = World->SpawnActor<AGirlSaviorLootCache>();
            Chest->SetActorTransform(Layout.Choice(Role));
            Chest->SetActorEnableCollision(false);
            auto* Point = World->SpawnActor<AGirlSaviorExpeditionInteractionPoint>();
            Point->SetActorTransform(Layout.Actions[Role]);
            Point->InteractionVolume->SetBoxExtent(ActionExtentCm);
            Point->SourceId = FName(*FString::Printf(TEXT("Trial.Action%d"),Role));
            Row.Actions.Add(Point);
            Row.Indicators.Add(Chest);
            if (!TestTrue(TEXT("Choice geometry"),Chest->TryInstallPuzzleChoiceVisual(Point->SourceId,Role,Run))) { return false; }
        }
        auto* Art = NewObject<UGirlSaviorThreeChestsPresentation>(Scenery);
        Art->RegisterComponent();
        if (!TestTrue(TEXT("Kit installation"),Art->Install(Layout,Row,*Encounter))) { return false; }
        Row.ChestPresentation = Art;
        AddInfo(FString::Printf(TEXT("Three choices and scenery install %.3f ms"),(FPlatformTime::Seconds()-Start)*1000.));
        TestFalse(TEXT("Refuses duplicate scenery"),Art->Install(Layout,Row,*Encounter));
        const auto Part = [&](FName Tag)
        {
            return Cast<UProceduralMeshComponent>(Scenery->FindComponentByTag(UProceduralMeshComponent::StaticClass(),Tag));
        };
        auto* Boot = Part(TEXT("JunkBoot"));
        auto* Eyes = Part(TEXT("MimicEyes"));
        auto* Pulse = Part(TEXT("ChestSealPulse"));
        if (!TestTrue(TEXT("Moving parts mounted"),Boot && Eyes && Pulse)) { return false; }
        const auto Advance = [Art](float Seconds)
        {
            Art->TickComponent(Seconds,LEVELTICK_All,nullptr);
        };
        Row.Refresh();
        TestTrue(TEXT("Initial"),!Eyes->IsVisible() && !Pulse->IsVisible() && Row.Reward->IsHidden());
        UGirlSaviorExpeditionLootComponent* Loot = NewObject<UGirlSaviorExpeditionLootComponent>(Encounter);
        const int32 First = Pass ? Mimic : Junk;
        const int32 Second = Pass ? Junk : Mimic;
        TestFalse(TEXT("Missing loot binding rejects solve"),Row.TryUse(Seal,*Loot));
        TestTrue(TEXT("First mistake"),Row.TryUse(First,*Loot));
        Advance(.22f);
        TestFalse(TEXT("No duplicate"),Row.TryUse(First,*Loot));
        TestTrue(TEXT("Second mistake during first"),Row.TryUse(Second,*Loot));
        Advance(.24f);
        TestTrue(TEXT("Both active"),Eyes->IsVisible() && Boot->GetRelativeLocation().Z > 60 && Row.Errors == 2);
        Row.bSolved = true;
        Row.Refresh(true);
        Advance(.42f);
        TestTrue(TEXT("Pulse before reveal"),Pulse->IsVisible() && Row.Reward->IsHidden());
        Advance(.38f);
        TestTrue(TEXT("Slide"),!Pulse->IsVisible() && !Row.Reward->IsHidden()
            && !Row.Reward->GetActorLocation().Equals(Layout.Reward.GetLocation()));
        Art->FinishRewardSlide();
        TestTrue(TEXT("Early claim parks reward"),Row.Reward->GetActorLocation().Equals(Layout.Reward.GetLocation()));
        Advance(.5f);
        TestFalse(TEXT("No idle animation"),Art->IsComponentTickEnabled());
        FGirlSaviorExpeditionCheckpointRoute Route;
        auto& Saved = Route.Runtime.Puzzles.AddDefaulted_GetRef();
        Saved.RoomId = Row.RoomId;
        for (int32 Mask : {0,1,4,5,2,7})
        {
            Saved.SwitchMask = Mask;
            Saved.ErrorCount = (Mask&1) + ((Mask>>2)&1);
            Saved.bHintUnlocked = Saved.ErrorCount == 2;
            for (bool bSolved : {false,true})
            {
                Saved.bSolved = bSolved;
                FGirlSaviorRunLootInit Init;
                const bool bValid = Row.Read(Route,Init);
                TestEqual(TEXT("Only error bits allowed"),bValid,(Mask&2)==0);
                if (!bValid) { continue; }
                Row.Refresh();
                TestTrue(TEXT("Restore stable pose"),Eyes->IsVisible() == !!(Mask&1) && !Pulse->IsVisible()
                    && Row.Reward->IsHidden() != bSolved && Boot->GetRelativeLocation().Z == (Mask&4 ? 8. : 24.));
                TestEqual(TEXT("Only untouched rooms await first approach"),Art->IsComponentTickEnabled(),!bSolved && Mask == 0);
                for (int32 Role = 0; Role < 3; ++Role)
                {
                    TestEqual(TEXT("Action available after restore"),Row.ActionIndex(Row.Actions[Role].Get()),
                        (bSolved || (Mask & (1<<Role))) ? INDEX_NONE : Role);
                }
            }
        }
        Scenery->Destroy();
        TestFalse(TEXT("Scenery releases presentation"),Row.ChestPresentation.IsValid());
        for (auto& Actor : Row.Indicators) { Actor->Destroy(); }
        for (auto& Point : Row.Actions) { Point->Destroy(); }
        Row.Reward->Destroy();
    }
    return true;
}
#endif
