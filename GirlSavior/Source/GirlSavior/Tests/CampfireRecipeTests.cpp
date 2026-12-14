#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Campfire/GirlSaviorCampfireRecipe.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampfireRecipeTest, "GirlSavior.Expeditions.Campfire.Recipe",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampfireRecipeTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::PuzzleArt;
    using GirlSavior::CampfireArt::BuildHearth;
    const auto SeedForRun = [](uint32 Run)
    {
        return CosmeticSeed(TEXT("Campfire.Recipe"), {210,175,90}, 1, FGuid(48,1,1,Run));
    };
    const uint32 Typical = SeedForRun(1);
    TestNotEqual(TEXT("Run identity contributes to cosmetic seed"), Typical, SeedForRun(2));
    TSet<int32> MotifCounts;
    TSet<double> CornerCuts;
    for (const uint32 Seed : {0u, 1u, 17u, 0x80000000u, 0xffffffffu, Typical, SeedForRun(2)})
    {
        FMesh Ready;
        const double Start = FPlatformTime::Seconds();
        BuildHearth(Ready, Seed, false);
        const double ElapsedMs = (FPlatformTime::Seconds() - Start) * 1000.;
        FMesh Spent;
        BuildHearth(Spent, Seed, true);
        for (const bool bSpent : {false,true})
        {
            const FMesh& Mesh = bSpent ? Spent : Ready;
            FMesh Replay;
            BuildHearth(Replay, Seed, bSpent);
            if (!TestTrue(TEXT("Finite complete streams, normalized normals and in-range triangle indices"),
                Mesh.IsValid() && Replay.IsValid())) { return false; }
            TestTrue(TEXT("Replay matches all five buffers"), Mesh.Positions == Replay.Positions
                && Mesh.Indices == Replay.Indices && Mesh.Colors == Replay.Colors
                && Mesh.Normals == Replay.Normals && Mesh.UVs == Replay.UVs);
            TestTrue(TEXT("Opaque prop budget"), Mesh.Indices.Num() <= 3000 * 3);
            const FBox Bounds(Mesh.Positions);
            TestTrue(TEXT("Centred footing on the floor"), Bounds.Min.Equals({-59,-59,0},.001)
                && Bounds.Max.X == 59. && Bounds.Max.Y == 59.);
            TestTrue(TEXT("Fuel silhouette"), bSpent ? Bounds.Max.Z == 81. : (Bounds.Max.Z > 100. && Bounds.Max.Z < 115.));
            int32 Curved = 0, Upper = 0, Lower = 0, Relief = 0;
            bool bFacing = true, bOuterWall = true, bInnerWall = true, bGrain = true, bBevels = true;
            bool bSawOuter = false, bSawInner = false, bSawBark = false, bSawCut = false;
            bool bSawAsh = false, bSawCoal = false;
            for (int32 I = 0; I < Mesh.Indices.Num(); I += 3)
            {
                const int32 A = Mesh.Indices[I], B = Mesh.Indices[I+1], C = Mesh.Indices[I+2];
                const FVector Face = FVector::CrossProduct(Mesh.Positions[C]-Mesh.Positions[A],
                    Mesh.Positions[B]-Mesh.Positions[A]).GetSafeNormal();
                const float Finish = Mesh.Colors[A].A;
                if (Finish == .05f && FMath::Abs(Face.Z) > .3 && FMath::Abs(Face.Z) < .99)
                {
                    if (Face.Z > 0) { ++Upper; } else { ++Lower; }
                    const double Z = (Mesh.Positions[A].Z + Mesh.Positions[B].Z + Mesh.Positions[C].Z) / 3.;
                    const double Mid = Z < 12. ? 6. : (Z < 38. ? 25. : 44.);
                    bBevels &= (Z - Mid)*Face.Z > 0.;
                    // Hard stone quads must have the same normal on both triangles.
                    if (I + 3 < Mesh.Indices.Num() && Mesh.Positions[A] == Mesh.Positions[Mesh.Indices[I+3]])
                    {
                        bBevels &= Face.Equals(Mesh.Normals[Mesh.Indices[I+3]], .0001);
                    }
                }
                if (Finish == .95f) { ++Relief; }
                if (Finish == .45f)
                {
                    bSawBark = true;
                    const double Length = FMath::Abs(Mesh.UVs[A].X-Mesh.UVs[B].X)
                        + FMath::Abs(Mesh.UVs[A].X-Mesh.UVs[C].X);
                    bGrain &= Length > 30.;
                }
                bSawCut |= Finish == .55f;
                bSawAsh |= Finish == .85f;
                bSawCoal |= Finish == .70f;
                for (const int32 Vertex : {A,B,C})
                {
                    const FVector P = Mesh.Positions[Vertex];
                    const FVector N = Mesh.Normals[Vertex];
                    const double Alignment = Face | N;
                    bFacing &= Alignment > (Finish == .25f ? .75 : .99999);
                    if (Finish == .25f)
                    {
                        if (Alignment < .999) { ++Curved; }
                        const FVector Radial(P.X,P.Y,0.);
                        if (P.Z == 69.) { bSawOuter = true; bOuterWall &= (Radial | N) > 0.; }
                        if (P.Z == 71.) { bSawInner = true; bInnerWall &= (Radial | N) < 0.; }
                    }
                    if (Finish == .05f && P.X == 59. && P.Y > 50.) { CornerCuts.Add(P.Y); }
                }
            }
            TestTrue(TEXT("Both bevel slopes and consistent winding at every triangle corner"),
                bBevels && bFacing && Upper > 80 && Lower > 80);
            TestTrue(TEXT("Smooth turned bowl faces outward and into cavity"), Curved > 300
                && bSawOuter && bOuterWall && bSawInner && bInnerWall);
            TestTrue(TEXT("Split grain, end cuts and correct bed finish"), bSawBark && bSawCut && bGrain
                && bSawAsh == bSpent && bSawCoal != bSpent);
            MotifCounts.Add(Relief);
        }
        const int32 FuelStart = Ready.Colors.IndexOfByPredicate([](FLinearColor C) { return C.A == .70f; });
        if (!TestTrue(TEXT("Same masonry and bowl span"),
            FuelStart > 0 && FuelStart == Spent.Colors.IndexOfByPredicate([](FLinearColor C) { return C.A == .85f; })))
        {
            return false;
        }
        bool bSame = true;
        for (int32 I = 0; I < FuelStart; ++I)
        {
            bSame &= Ready.Positions[I] == Spent.Positions[I] && Ready.Normals[I] == Spent.Normals[I]
                && Ready.Colors[I] == Spent.Colors[I] && Ready.UVs[I] == Spent.UVs[I];
        }
        const int32 FirstFuelIndex = Ready.Indices.Find(FuelStart);
        TestTrue(TEXT("Spent leaves plinth and bronze untouched"), bSame && FirstFuelIndex > 0
            && FirstFuelIndex == Spent.Indices.Find(FuelStart)
            && FMemory::Memcmp(Ready.Indices.GetData(), Spent.Indices.GetData(), FirstFuelIndex*sizeof(int32)) == 0);
        AddInfo(FString::Printf(TEXT("Seed %u ready/spent triangles %d/%d, heights %.2f/%.2f cm, ready build %.3f ms"),
            Seed, Ready.Indices.Num()/3, Spent.Indices.Num()/3, FBox(Ready.Positions).Max.Z, FBox(Spent.Positions).Max.Z, ElapsedMs));
    }
    TestTrue(TEXT("Cosmetic seeds vary the carved pattern and chipped silhouette"),
        MotifCounts.Num() > 1 && CornerCuts.Num() > 1);
    return true;
}

#endif
