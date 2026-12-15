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
    enum class EShading { Flat, Urn, Organ, PlateBed, Studs };
    const auto Check = [&](const TCHAR* Name, const auto& Build, EShading Shading = EShading::Flat)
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
        const bool bSmooth = Shading == EShading::Urn;
        bool bOutward = true;
        int32 WallTriangles[4] = {};
        int32 SmoothedCorners = 0;
        for (int32 I = 0; I < First.Indices.Num(); I += 3)
        {
            const int32 A = First.Indices[I], B = First.Indices[I+1], C = First.Indices[I+2];
            const FVector Normal = FVector::CrossProduct(First.Positions[C]-First.Positions[A],
                First.Positions[B]-First.Positions[A]).GetSafeNormal();
            const bool bBedWall = Shading == EShading::PlateBed && FMath::IsNearlyZero(Normal.Z)
                && (First.Colors[A] == DarkStone || First.Colors[A] == Iron);
            const bool bStudWall = Shading == EShading::Studs && FMath::IsNearlyZero(Normal.Z)
                && First.Colors[A] == Brass;
            if (bBedWall || bStudWall)
            {
                const FVector P = First.Positions[A];
                const FVector Axis = bBedWall ? FVector::ZeroVector : FVector(P.X < 0 ? -52 : 52, P.Y < 0 ? -33 : 33, 0);
                const int32 Wall = bBedWall ? int32(First.Colors[A] == Iron) : int32(P.X > 0)*2 + int32(P.Y > 0);
                ++WallTriangles[Wall];
                for (int32 V : {A,B,C})
                {
                    const FVector Radial = (First.Positions[V]-Axis).GetSafeNormal2D();
                    bOutward &= First.Normals[V].Equals(Radial,.0001) && (Radial | Normal) > (bBedWall ? .995 : .98);
                }
                continue;
            }
            for (int32 Corner : {A, B, C})
            {
                const double Alignment = First.Normals[Corner] | Normal;
                const bool bTurned = Shading == EShading::Organ && (!First.Normals[A].Equals(First.Normals[B],.001)
                    || !First.Normals[A].Equals(First.Normals[C],.001));
                bOutward &= Alignment > (bSmooth ? .90 : bTurned ? .98 : .999);
                SmoothedCorners += int32(Alignment < .999);
            }
        }
        if (Shading == EShading::PlateBed)
        {
            TestTrue(TEXT("Both 32-sided plate bed walls are smooth"), WallTriangles[0] == 64 && WallTriangles[1] == 64 && bOutward);
        }
        if (Shading == EShading::Studs)
        {
            for (int32 Count : WallTriangles)
            {
                TestTrue(TEXT("Each brass stud has a smooth wall and a flat cap"), Count == 32 && bOutward);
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
            [&](FMesh& Mesh,uint32 S){ BuildVase(Mesh,bAlternate,S); }, bAlternate ? EShading::Flat : EShading::Urn);
        Check(bAlternate ? TEXT("FilledReceiver") : TEXT("EmptyReceiver"),
            [&](FMesh& Mesh,uint32 S){ BuildReceiver(Mesh,bAlternate,S); });
        Check(bAlternate ? TEXT("StuddedSlab") : TEXT("PlainSlab"),
            [&](FMesh& Mesh,uint32 S){ Mesh = BuildMusicalPlateFace(S,bAlternate); }, bAlternate ? EShading::Studs : EShading::Flat);
    }
    for (const int32 Count : {2,3,6})
    {
        const int32 PhraseLength = FMath::Min(3,Count);
        const int32 BankCount = Count == 6 ? 2 : 1;
        for (int32 Bank = 0; Bank < BankCount; ++Bank)
        {
            const FString Name = FString::Printf(TEXT("Organ%dBank%d"),Count,Bank);
            const auto BuildBank = [=](FMesh& Mesh,uint32 S){ Mesh = BuildMusicalOrganBank(S,Count,PhraseLength,Bank); };
            Check(*Name,BuildBank,EShading::Organ);
            constexpr int32 Samples = 24;
            const double Started = FPlatformTime::Seconds();
            int32 TotalVertices = 0;
            for (int32 Sample = 0; Sample < Samples; ++Sample)
            {
                const FMesh SampleMesh = BuildMusicalOrganBank(Seed + Sample, Count, PhraseLength, Bank);
                if (!SampleMesh.IsValid()) { AddError(TEXT("Invalid bank in seed sweep")); return false; }
                TotalVertices += SampleMesh.Positions.Num();
            }
            AddInfo(FString::Printf(TEXT("%s build+validate samples=%d meanMs=%.4f vertices=%d sections=1"),
                *Name, Samples, (FPlatformTime::Seconds() - Started) * 1000. / Samples, TotalVertices / Samples));
            const FMesh Choir = BuildMusicalOrganBank(Seed,Count,PhraseLength,Bank);
            if (!Choir.IsValid()) { return false; }
            const FBox Bounds(Choir.Positions);
            TestTrue(TEXT("Carved singers and pipes stand on the floor within the layout budget"),
                Bounds.IsValid && FMath::IsNearlyZero(Bounds.Min.Z) && Bounds.Max.Z <= 176.01
                && !Choir.Positions.ContainsByPredicate([Count](const FVector& Point)
                {
                    return Count == 6 ? (Point.X < -194.01 || Point.X > 242.01) : Point.SizeSquared2D() > 146.*146.;
                }));
            const FVector Pedestal = MusicalHintAnchorCm(Count);
            TestTrue(TEXT("Only the last bank has the hint cap on the action anchor"),
                Pedestal.Equals(FVector(Count == 2 ? 86 : Count == 3 ? 116 : 217,5,0))
                && Choir.Positions.Contains(Pedestal+FVector(0,0,35)) == (Bank == BankCount-1));
            const FMesh Other = BuildMusicalOrganBank(Seed+101u,Count,PhraseLength,Bank);
            TestTrue(TEXT("Seed changes carved relief and palette"), Choir.Positions != Other.Positions && Choir.Colors != Other.Colors);
            for (int32 Slot = 0; Slot < Count; ++Slot)
            {
                const FTransform Pose = ChoirMaskTransform(Slot,Count);
                const FVector Brow = Pose.TransformPosition(FVector(-17,15,15));
                const bool bPresent = Choir.Positions.ContainsByPredicate(
                    [&Brow](const FVector& Point){ return Point.Equals(Brow, .001); });
                TestTrue(TEXT("Each singer belongs to exactly one bank behind its slot"), bPresent == (Slot/3 == Bank) && Brow.Y < -35.);
            }

            // Probe every shaft, the return wall inside each pipe and both hard edges of its horizontal lip.
            const int32 PipeCount = Count == 2 ? 7 : Count == 3 ? 11 : 9;
            const double Pitch = (Count == 2 ? 114. : 174.) / PipeCount;
            const double Radius = Pitch*.38;
            const double BankX = Count == 6 ? (Bank == 0 ? -101. : 101.) : 0.;
            for (int32 Pipe = 0; Pipe < PipeCount; ++Pipe)
            {
                const int32 Offset = Pipe - PipeCount/2;
                const FVector Axis(BankX+Offset*Pitch,-96.,0.);
                const double Top = 106. + (PipeCount/2-FMath::Abs(Offset))*14.;
                int32 Outer = 0, Inner = 0, Lip = 0;
                TMap<int32,int32> WallCornerUses;
                bool bContinuous = true;
                for (int32 I = 0; I < Choir.Indices.Num(); I += 3)
                {
                    const int32 A = Choir.Indices[I], B = Choir.Indices[I+1], C = Choir.Indices[I+2];
                    const auto OnCircle = [&](int32 V, double R)
                    {
                        return FMath::IsNearlyEqual(FVector::Dist2D(Choir.Positions[V],Axis),R,.001);
                    };
                    const bool bOuter = OnCircle(A,Radius) && OnCircle(B,Radius) && OnCircle(C,Radius);
                    const bool bInner = OnCircle(A,Radius*.76) && OnCircle(B,Radius*.76) && OnCircle(C,Radius*.76);
                    const bool bLip = FMath::IsNearlyEqual(Choir.Positions[A].Z,Top,.001)
                        && FMath::IsNearlyEqual(Choir.Positions[B].Z,Top,.001)
                        && FMath::IsNearlyEqual(Choir.Positions[C].Z,Top,.001)
                        && FVector::Dist2D(Choir.Positions[A],Axis) < Radius+1.;
                    if (!bOuter && !bInner && !bLip) { continue; }
                    Outer += int32(bOuter);
                    Inner += int32(bInner);
                    Lip += int32(bLip);
                    for (int32 V : {A,B,C})
                    {
                        const FVector Radial = (Choir.Positions[V]-Axis).GetSafeNormal2D();
                        const FVector Expected = bLip ? FVector::UpVector : bOuter ? Radial : -Radial;
                        bContinuous &= Choir.Normals[V].Equals(Expected,.0001);
                        if (!bLip)
                        {
                            ++WallCornerUses.FindOrAdd(V);
                            bContinuous &= Choir.UVs[V].Equals(FVector2D(Choir.Positions[V].X,Choir.Positions[V].Z),.001)
                                && Choir.Colors[V] == (bOuter ? Brass : Iron);
                        }
                    }
                }
                // Each end of a shared vertical edge occurs in three triangles, including the wrap at 2 pi.
                for (const auto& Entry : WallCornerUses) { bContinuous &= Entry.Value == 3; }
                bContinuous &= WallCornerUses.Num() == Outer + Inner;
                TestTrue(FString::Printf(TEXT("%s pipe %d closed seams, radial highlights and crisp mouth"),*Name,Pipe),
                    bContinuous && Outer >= 32 && Inner == Outer && Lip == Outer);
            }
        }
        TestFalse(TEXT("Reject a bank beyond the authored phrase count"),
            BuildMusicalOrganBank(Seed,Count,PhraseLength,BankCount).IsValid());
    }
    for (const FIntPoint Shape : {FIntPoint(1,1), FIntPoint(3,2), FIntPoint(4,4), FIntPoint(6,6), FIntPoint(7,3)})
    {
        TestFalse(TEXT("Reject unsupported banks and phrase splits"),
            BuildMusicalOrganBank(Seed,Shape.X,Shape.Y,0).IsValid());
    }
    Check(TEXT("PlateBed"), [](FMesh& Mesh,uint32 S){ Mesh = BuildMusicalPlateBase(S); }, EShading::PlateBed);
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
