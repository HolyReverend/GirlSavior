#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Puzzles/Presentation/ThreeChestsArt.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzlePropRecipes.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThreeChestsArtTest, "GirlSavior.Expeditions.ThreeChests.Art",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FThreeChestsArtTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::PuzzleArt;
    const auto CheckPart = [&](const TCHAR* Name, const auto& Build, bool bSmooth = false)
    {
        FMesh First, Again, Other;
        Build(First,123u);
        Build(Again,123u);
        Build(Other,224u);
        if (!TestTrue(FString::Printf(TEXT("%s valid streams"),Name),
            First.IsValid() && Again.IsValid() && Other.IsValid())) { return FBox(ForceInit); }
        TestTrue(FString::Printf(TEXT("%s repeatable"),Name), First.Positions == Again.Positions
            && First.Normals == Again.Normals && First.UVs == Again.UVs && First.Colors == Again.Colors
            && First.Indices == Again.Indices);
        TestTrue(FString::Printf(TEXT("%s seed changes geometry"),Name), First.Positions != Other.Positions);
        double MinAlignment = 1.;
        int32 CurvedCorners = 0;
        for (int32 I = 0; I < First.Indices.Num(); I += 3)
        {
            const int32 A = First.Indices[I], B = First.Indices[I+1], C = First.Indices[I+2];
            const FVector Normal = ((First.Positions[C]-First.Positions[A]) ^
                (First.Positions[B]-First.Positions[A])).GetSafeNormal();
            for (int32 Vertex : {A,B,C})
            {
                const double Alignment = First.Normals[Vertex] | Normal;
                MinAlignment = FMath::Min(MinAlignment,Alignment);
                CurvedCorners += int32(Alignment < .999);
            }
        }
        TestTrue(FString::Printf(TEXT("%s normals outward"),Name),MinAlignment > (bSmooth ? .75 : .999));
        TestTrue(FString::Printf(TEXT("%s within 3000 triangle target"),Name),First.Indices.Num() <= 9000);
        if (bSmooth) { TestTrue(TEXT("Interpolated leather highlights"),CurvedCorners > 1000); }
        const FBox Bounds(First.Positions);
        AddInfo(FString::Printf(TEXT("%s triangles=%d vertices=%d alignment=%.3f bounds=%s"),
            Name,First.Indices.Num()/3,First.Positions.Num(),MinAlignment,*Bounds.ToString()));
        return Bounds;
    };
    const FBox Plinth = CheckPart(TEXT("Plinth"),BuildChestPlinth);
    TestTrue(TEXT("Plinth supports the case at 20 cm"),Plinth.Min.Equals({-60,-75,0},.01)
        && Plinth.Max.Equals({60,75,20},.01));
    const FBox Feet = CheckPart(TEXT("Feet"),BuildMimicFeet);
    TestTrue(TEXT("Paws stay on the plinth"),Feet.Min.Z == 0 && Feet.Max.Z == 16 && Feet.Max.X <= 60);
    const FBox Eyes = CheckPart(TEXT("Eyes"),BuildMimicEyes);
    TestTrue(TEXT("Eyes peek above the rim"),Eyes.Min.Z > 30 && Eyes.Max.Z > 48 && Eyes.Max.Z < 56);
    const FBox Boot = CheckPart(TEXT("Boot"),BuildJunkBoot,true);
    TestTrue(TEXT("Sole pivot and boot envelope"),Boot.Min.Equals({-22,-11,0},.01)
        && Boot.Max.Equals({22,11,45},.01));
    const FBox Tablet = CheckPart(TEXT("Tablet"),BuildChestCluePlate);
    TestTrue(TEXT("Tablet leans from a floor base"),Tablet.Min.Z >= 0 && Tablet.Max.Z > 52);
    for (int32 Role = 0; Role < 3; ++Role)
    {
        CheckPart(*FString::Printf(TEXT("Clue%d"),Role),[Role](FMesh& Mesh,uint32 Seed)
        {
            BuildChestClue(Mesh,Role,Seed);
        });
    }
    FMesh Seal, Plate;
    BuildChestClue(Seal,1,123u);
    BuildChestCluePlate(Plate,123u);
    const auto WaxPoints = [](const FMesh& Mesh, FVector Origin)
    {
        TArray<FVector> Result;
        for (int32 I = 0; I < Mesh.Positions.Num(); ++I)
        {
            if (Mesh.Colors[I].A == Clay.A) { Result.Add(Mesh.Positions[I]-Origin); }
        }
        return Result;
    };
    const TArray<FVector> LockWax = WaxPoints(Seal,{56,0,20});
    const TArray<FVector> TabletWax = WaxPoints(Plate,FVector(0,0,34)+FVector(1,0,1).GetSafeNormal());
    bool bMatches = !LockWax.IsEmpty() && LockWax.Num() == TabletWax.Num();
    for (int32 I = 0; bMatches && I < LockWax.Num(); ++I)
    {
        bMatches = LockWax[I].Equals(TabletWax[I],.001);
    }
    TestTrue(TEXT("Raised seal and tablet share the entire wax profile"),bMatches);
    CheckPart(TEXT("Niche"),BuildRewardNiche);
    FMesh Niche;
    BuildRewardNiche(Niche,123u);
    bool bClear = true;
    for (int32 I = 0; I < Niche.Indices.Num(); I += 3)
    {
        FBox Triangle(ForceInit);
        for (int32 J = 0; J < 3; ++J) { Triangle += Niche.Positions[Niche.Indices[I+J]]; }
        bClear &= !Triangle.Intersect(FBox(FVector(-136,-55,0),FVector(34,55,82)));
    }
    TestTrue(TEXT("Closed cache can slide 95 cm without crossing any stone"),bClear);
    FMesh Pulse;
    BuildChestPulse(Pulse);
    const FBox Light(Pulse.Positions);
    TestTrue(TEXT("Floor strip uses a 100 cm local path"),Pulse.IsValid() && Light.Min.Equals({0,-4,0})
        && Light.Max.Equals({100,4,0}) && Pulse.Normals[0].Equals(FVector::UpVector));
    return true;
}
#endif
