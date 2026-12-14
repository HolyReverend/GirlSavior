#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzlePropRecipes.h"
#include "Expeditions/Puzzles/Presentation/MusicalPuzzleArt.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPuzzleVisualRecipeTest, "GirlSavior.Expeditions.PuzzleVisuals.Recipes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPuzzleVisualRecipeTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::PuzzleArt;
    const uint32 Seed = CosmeticSeed(TEXT("Test.Action1"), {210,175,0}, 3);
    TestEqual(TEXT("Restored actor identity"), Seed, CosmeticSeed(TEXT("Test.Action1"), {210,175,0}, 3));
    TestNotEqual(TEXT("Cosmetic part discriminator"), Seed, CosmeticSeed(TEXT("Test.Action1"), {210,175,0}, 4));
    TestNotEqual(TEXT("Fresh departures vary a fixed prop at the same anchor"),
        CosmeticSeed(TEXT("Vase"), {}, 0, FGuid(47,1,1,1)), CosmeticSeed(TEXT("Vase"), {}, 0, FGuid(47,1,1,2)));
    const auto Check = [&](const TCHAR* Name, const auto& Build, bool bSmooth = false)
    {
        FMesh First, Again, Other;
        Build(First, Seed);
        Build(Again, Seed);
        Build(Other, Seed + 101u);
        if (!TestTrue(FString::Printf(TEXT("%s valid streams and <=5000 triangles"), Name),
            First.IsValid() && Again.IsValid() && Other.IsValid())) { return; }
        TestTrue(FString::Printf(TEXT("%s restored identical"), Name),
            First.Positions == Again.Positions && First.Indices == Again.Indices && First.Colors == Again.Colors
            && First.UVs == Again.UVs && First.Normals == Again.Normals);
        bool bOutward = true;
        int32 SmoothedCorners = 0;
        for (int32 I = 0; I < First.Indices.Num(); I += 3)
        {
            const int32 A = First.Indices[I], B = First.Indices[I+1], C = First.Indices[I+2];
            const FVector Normal = FVector::CrossProduct(First.Positions[C]-First.Positions[A],
                First.Positions[B]-First.Positions[A]).GetSafeNormal();
            for (int32 Corner : {A, B, C})
            {
                const double Alignment = First.Normals[Corner] | Normal;
                bOutward &= Alignment > (bSmooth ? .90 : .999);
                SmoothedCorners += int32(Alignment < .999);
            }
        }
        if (bSmooth)
        {
            TestTrue(TEXT("Curved clay uses interpolated normals"), SmoothedCorners > 300);
            TestTrue(TEXT("Urn fits the puzzle node target"), First.Indices.Num() <= 9000);
        }
        TestTrue(FString::Printf(TEXT("%s winding matches normals"), Name), bOutward);
        AddInfo(FString::Printf(TEXT("%s triangles=%d changed-geometry=%d"), Name, First.Indices.Num()/3,
            int32(First.Positions != Other.Positions)));
    };
    Check(TEXT("RequestPlaque"), BuildRequestPlaque);
    Check(TEXT("ComparisonSeal"), BuildChestCluePlate);
    Check(TEXT("MimicFeet"), BuildMimicFeet);
    Check(TEXT("Mirror"), BuildMirror);
    Check(TEXT("Source"), BuildLightSource);
    for (double LengthCm : {520.,560.})
    {
        for (bool bMiss : {false,true})
        {
            FMesh Beam;
            BuildLightBeam(Beam, LengthCm, bMiss);
            if (!TestTrue(TEXT("Valid optical shaft"), Beam.IsValid())) { return false; }
            const FBox Bounds(Beam.Positions);
            TestTrue(TEXT("Shaft covers the recorded path"), FMath::IsNearlyEqual(Bounds.Min.X,-LengthCm*.5)
                && FMath::IsNearlyEqual(Bounds.Max.X,LengthCm*.5));
            for (int32 I = 0; I < Beam.Positions.Num(); ++I)
            {
                const FVector P = Beam.Positions[I];
                const FVector Radial(0,P.Y,P.Z);
                const double ExpectedRadius = P.X < 0 ? 5. : (bMiss ? 38. : 22.);
                TestTrue(TEXT("Beam starts narrow and encodes the correct fade direction"),
                    FMath::IsNearlyEqual(Radial.Size(),ExpectedRadius)
                    && Beam.Normals[I].Equals(Radial.GetSafeNormal(), .001)
                    && Beam.UVs[I].X == (P.X < 0 ? 0. : 1.) && Beam.Colors[I].A == float(bMiss));
            }
        }
    }
    for (bool bAlternate : {false,true})
    {
        Check(bAlternate ? TEXT("RightFace") : TEXT("LeftFace"),
            [&](FMesh& Mesh,uint32 S){ BuildDoorFace(Mesh,bAlternate,S); });
        Check(bAlternate ? TEXT("Shards") : TEXT("Urn"),
            [&](FMesh& Mesh,uint32 S){ BuildVase(Mesh,bAlternate,S); }, !bAlternate);
        Check(bAlternate ? TEXT("FilledReceiver") : TEXT("EmptyReceiver"),
            [&](FMesh& Mesh,uint32 S){ BuildReceiver(Mesh,bAlternate,S); });
        Check(bAlternate ? TEXT("PhraseIII") : TEXT("PhraseI"),
            [&](FMesh& Mesh,uint32 S){ Mesh = BuildMusicalResonator(S,bAlternate ? 6 : 2,bAlternate ? 3 : 2); });
        Check(bAlternate ? TEXT("StuddedSlab") : TEXT("PlainSlab"),
            [&](FMesh& Mesh,uint32 S){ Mesh = BuildMusicalPlateFace(S,bAlternate); });
    }
    Check(TEXT("PlateBed"), [](FMesh& Mesh,uint32 S){ Mesh = BuildMusicalPlateBase(S); });
    FMesh Clues[3];
    for (int32 I = 0; I < 3; ++I)
    {
        Check(*FString::Printf(TEXT("ChestClue%d"),I), [&](FMesh& Mesh,uint32 S){ BuildChestClue(Mesh,I,S); });
        BuildChestClue(Clues[I],I,Seed);
    }
    TestTrue(TEXT("Three physical clues with distinct shapes"), Clues[0].Positions != Clues[1].Positions
        && Clues[1].Positions != Clues[2].Positions && Clues[0].Positions != Clues[2].Positions);
    FMesh Idle, Lit;
    BuildReceiver(Idle,false,Seed);
    BuildReceiver(Lit,true,Seed);
    TestTrue(TEXT("Solved receiver changes shape"), Idle.Positions != Lit.Positions);
    const FMesh Face = BuildMusicalPlateFace(Seed,false);
    TestTrue(TEXT("Wear changes the stone outline"),
        Face.Positions != BuildMusicalPlateFace(Seed+101u,false).Positions);
    TestFalse(TEXT("Cosmetic slab fits the existing foot test"),
        Face.Positions.ContainsByPredicate([](FVector Point){return Point.SizeSquared2D() > 82.*82.;}));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPuzzleDoorReliefTest, "GirlSavior.Expeditions.PuzzleVisuals.GateRelief",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPuzzleDoorReliefTest::RunTest(const FString& Parameters)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Fixture world"), World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Door = World->SpawnActor<AGirlSaviorCombatDoor>();
    if (!TestNotNull(TEXT("Fixed gate actor"), Door)) { return false; }
    Door->RestoreOpenState(false);
    Door->InstallCapriciousDoorFace(TEXT("Test.Gate"));
    Door->InstallCapriciousDoorFace(TEXT("Test.Gate"));
    TestEqual(TEXT("Authored opening also gets one pair of sliding leaves"),
        Door->GetComponentsByTag(UProceduralMeshComponent::StaticClass(), TEXT("AbyssGate")).Num(), 1);
    const auto Halves = Door->GetComponentsByTag(UProceduralMeshComponent::StaticClass(), TEXT("CapriciousDoorFace"));
    if (!TestEqual(TEXT("Repeated binding retains one pair of halves"), Halves.Num(), 2)) { return false; }
    Door->SetFaceHiddenByCamera(true);
    for (auto* Entry : Halves)
    {
        const auto* Half = CastChecked<UProceduralMeshComponent>(Entry);
        TestTrue(TEXT("Camera hides a closed relief"), Half->bHiddenInGame && !Half->IsVisible());
        TestTrue(TEXT("Relief is cosmetic"), Half->GetCollisionEnabled() == ECollisionEnabled::NoCollision
            && !Half->CanEverAffectNavigation() && Half->GetNumSections() == 1);
        TestTrue(TEXT("Uses the cooked puzzle finish"), IsValid(Half->GetMaterial(0))
            && Half->GetMaterial(0)->GetName() == TEXT("M_AbyssPuzzleSurface"));
    }
    Door->SetFaceHiddenByCamera(false);
    for (auto* Entry : Halves)
    {
        TestTrue(TEXT("Clearing the camera exposes a closed relief"), CastChecked<USceneComponent>(Entry)->IsVisible());
    }
    Door->SetOpen(true);
    Door->Tick(.175f);
    const FVector First = CastChecked<USceneComponent>(Halves[0])->GetRelativeLocation();
    const FVector Second = CastChecked<USceneComponent>(Halves[1])->GetRelativeLocation();
    TestTrue(TEXT("Relief follows the two eased leaves halfway through the slide"),
        FMath::IsNearlyEqual(FMath::Abs(First.Y), 130.5, .01) && FMath::IsNearlyEqual(Second.Y, -First.Y, .01));
    Door->SetFaceHiddenByCamera(true);
    Door->RestoreOpenState(true);
    Door->SetFaceHiddenByCamera(false);
    for (auto* Entry : Halves)
    {
        auto* Half = CastChecked<UProceduralMeshComponent>(Entry);
        TestTrue(TEXT("Camera restoration keeps solved face parked"), !Half->bHiddenInGame && !Half->IsVisible());
    }
    Door->RestoreOpenState(false);
    TestTrue(TEXT("Reverse restore exposes both original halves"), CastChecked<USceneComponent>(Halves[0])->IsVisible()
        && CastChecked<USceneComponent>(Halves[1])->IsVisible());
    return true;
}
#endif
