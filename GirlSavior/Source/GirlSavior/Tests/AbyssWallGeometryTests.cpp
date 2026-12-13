#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Rooms/GirlSaviorAbyssWallGeometry.h"
#include "Misc/AutomationTest.h"

namespace GirlSavior::AbyssWall::Tests
{
    bool CutsInsideArch(const FVector& A, const FVector& B)
    {
        const FVector2D Start(A.X, A.Z - 300);
        const FVector2D Edge(B.X - A.X, B.Z - A.Z);
        const double Along = Edge.IsNearlyZero() ? 0 : FMath::Clamp(-(Start | Edge) / Edge.SizeSquared(), 0., 1.);
        // A 15-segment semicircle has a minimum radius of 170 cos(6 degrees).
        return (Start + Edge * Along).Size() < 169.068;
    }

    bool IsValidSide(const FMesh& Mesh, double HalfSpanCm, ESideKind Kind, FAutomationTestBase& Test)
    {
        const int32 Count = Mesh.Positions.Num();
        if (Count == 0 || Count != Mesh.Normals.Num() || Count != Mesh.UVs.Num() || Count != Mesh.Colors.Num()
            || Mesh.Indices.IsEmpty() || Mesh.Indices.Num() % 3 != 0)
        {
            Test.AddError(TEXT("Missing or inconsistent wall buffers"));
            return false;
        }
        FBox Bounds(ForceInit);
        bool bHasBevel = false;
        bool bHasMortar = false;
        bool bHasLeftJamb = false;
        bool bHasRightJamb = false;
        bool bHasHead = false;
        bool bHasBaseAcrossCentre = false;
        const bool bOpen = Kind == ESideKind::Passage || Kind == ESideKind::Gate;
        int32 RevealTriangles = 0;
        double SpandrelArea = 0;
        for (int32 I = 0; I < Count; ++I)
        {
            const FVector& P = Mesh.Positions[I];
            const FLinearColor& Mask = Mesh.Colors[I];
            if (P.ContainsNaN() || Mesh.UVs[I].ContainsNaN() || !Mesh.Normals[I].IsNormalized()
                || !FMath::IsNearlyEqual(Mask.A, float(P.Z / 520), 0.0001f)
                || Mask.GetMin() < 0 || Mask.GetMax() > 1)
            {
                Test.AddError(FString::Printf(TEXT("Invalid vertex %d at %s with mask %s and normal %s"),
                    I, *P.ToString(), *Mask.ToString(), *Mesh.Normals[I].ToString()));
                return false;
            }
            Bounds += P;
            bHasBevel |= Mask.G > 0.9f;
            bHasMortar |= Mask.B < 0.2f;
        }
        for (int32 I = 0; I < Mesh.Indices.Num(); I += 3)
        {
            const int32 A = Mesh.Indices[I];
            const int32 B = Mesh.Indices[I+1];
            const int32 C = Mesh.Indices[I+2];
            if (!Mesh.Positions.IsValidIndex(A) || !Mesh.Positions.IsValidIndex(B) || !Mesh.Positions.IsValidIndex(C))
            {
                Test.AddError(FString::Printf(TEXT("Triangle %d indexes %d %d %d of %d"), I/3, A, B, C, Count));
                return false;
            }
            const FVector& P = Mesh.Positions[A];
            const FVector& Q = Mesh.Positions[B];
            const FVector& R = Mesh.Positions[C];
            const FVector Normal = FVector::CrossProduct(R - P, Q - P).GetSafeNormal();
            if ((Normal | Mesh.Normals[A]) < 0.9999 || (Normal | Mesh.Normals[B]) < 0.9999
                || (Normal | Mesh.Normals[C]) < 0.9999)
            {
                Test.AddError(FString::Printf(TEXT("Triangle %d at %s, %s, %s has normal %s but vertex normal %s"),
                    I/3, *P.ToString(), *Q.ToString(), *R.ToString(), *Normal.ToString(), *Mesh.Normals[A].ToString()));
                return false;
            }
            const double MinX = FMath::Min3(P.X, Q.X, R.X);
            const double MaxX = FMath::Max3(P.X, Q.X, R.X);
            const double MinZ = FMath::Min3(P.Z, Q.Z, R.Z);
            if (bOpen && MinX < 170 && MaxX > -170 && MinZ < 300)
            {
                Test.AddError(FString::Printf(TEXT("Triangle %d intrudes into passage at X %.2f..%.2f Z %.2f"),
                    I/3, MinX, MaxX, MinZ));
                return false;
            }
            if (Kind == ESideKind::Passage && MinX < 170 && MaxX > -170)
            {
                if (CutsInsideArch(P, Q) || CutsInsideArch(Q, R) || CutsInsideArch(R, P))
                {
                    Test.AddError(FString::Printf(TEXT("Triangle %d obstructs the semicircular opening"), I/3));
                    return false;
                }
                if (FMath::Min3(P.Y, Q.Y, R.Y) == 0 && FMath::Max3(P.Y, Q.Y, R.Y) == 12 && Normal.Z < -0.05)
                {
                    ++RevealTriangles;
                }
                if (P.Y == 12 && Q.Y == 12 && R.Y == 12 && Normal.Y > 0.99)
                {
                    SpandrelArea += FVector::CrossProduct(R - P, Q - P).Size() / 2;
                }
            }
            bHasLeftJamb |= MinX == -170 && MaxX == -170 && Normal.X > 0.99 && MinZ == 0;
            bHasRightJamb |= MinX == 170 && MaxX == 170 && Normal.X < -0.99 && MinZ == 0;
            bHasHead |= MinX < 0 && MaxX > 0 && MinZ == 300 && Normal.Z < -0.99;
            bHasBaseAcrossCentre |= MinX < 0 && MaxX > 0 && MinZ == 0 && Normal.Y > 0.99;
        }
        if (Kind == ESideKind::Passage)
        {
            const double ExpectedArea = 340 * 220 - 15 * 0.5 * 170 * 170 * FMath::Sin(UE_DOUBLE_PI / 15);
            if (!Test.TestEqual(TEXT("Fifteen continuous intrados facets"), RevealTriangles, 30)
                || !Test.TestTrue(TEXT("Complete spandrel area"), FMath::Abs(ExpectedArea - SpandrelArea) < 0.01))
            {
                return false;
            }
        }
        return Test.TestTrue(TEXT("Side bounds ") + Bounds.ToString(), Bounds.Min.Equals(FVector(-HalfSpanCm, 0, 0))
                && Bounds.Max.Equals(FVector(HalfSpanCm - 40, 40, 520)))
            && Test.TestTrue(TEXT("Bevel and mortar masks"), bHasBevel && bHasMortar)
            && (bOpen
                ? Test.TestTrue(TEXT("Both jamb returns and correct head reveal"),
                    bHasLeftJamb && bHasRightJamb && bHasHead == (Kind == ESideKind::Gate))
                : Test.TestTrue(TEXT("Solid backing at centre"), bHasBaseAcrossCentre));
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorAbyssWallGeometryTest, "GirlSavior.Expeditions.AbyssWalls.Geometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorAbyssWallGeometryTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::AbyssWall;
    FMesh Side;
    FMesh Repeat;
    for (double HalfSpanCm : {600., 900., 1200.})
    {
        int32 MaxTriangles = 0;
        for (const ESideKind Kind : {ESideKind::Solid, ESideKind::Capped, ESideKind::Passage, ESideKind::Gate})
        {
            TSet<int32> MotifCounts;
            for (const EMotif Motif : {EMotif::Plain, EMotif::NestedArches, EMotif::BentCourses,
                EMotif::RisingBench, EMotif::InvertedBay})
            {
                const FString Label = FString::Printf(TEXT("Half span %.0f cm, kind %d, motif %d"),
                    HalfSpanCm, int32(Kind), int32(Motif));
                if (!TestTrue(Label + TEXT(" generation"), TryBuildSide(HalfSpanCm, Kind, Motif, 0, Side))
                    || !TestTrue(Label, Tests::IsValidSide(Side, HalfSpanCm, Kind, *this)))
                {
                    return false;
                }
                TestTrue(Label + TEXT(" repeat"), TryBuildSide(HalfSpanCm, Kind, Motif, 0, Repeat)
                    && Repeat.Positions == Side.Positions && Repeat.Indices == Side.Indices
                    && Repeat.Normals == Side.Normals && Repeat.UVs == Side.UVs && Repeat.Colors == Side.Colors);
                TestTrue(Label + TEXT(" variation"), TryBuildSide(HalfSpanCm, Kind, Motif, MAX_uint32, Repeat)
                    && Tests::IsValidSide(Repeat, HalfSpanCm, Kind, *this)
                    && Repeat.Colors != Side.Colors && Repeat.Positions != Side.Positions);
                const int32 Triangles = Side.Indices.Num() / 3;
                MotifCounts.Add(Triangles);
                MaxTriangles = FMath::Max(MaxTriangles, Triangles);
            }
            TestEqual(TEXT("Five distinct motif recipes"), MotifCounts.Num(), 5);
        }
        AddInfo(FString::Printf(TEXT("%.0f cm complete wall with bays and piers: max %d triangles"), 2 * HalfSpanCm, MaxTriangles));
        TestTrue(TEXT("Entire assembled side fits major arch ceiling"), MaxTriangles <= 8000);
    }
    TestFalse(TEXT("Unsupported span"), TryBuildSide(800, ESideKind::Solid, EMotif::Plain, 0, Side));
    TestTrue(TEXT("Failure clears previous output"), Side.Positions.IsEmpty() && Side.Indices.IsEmpty());
    TestFalse(TEXT("Invalid side"), TryBuildSide(600, static_cast<ESideKind>(255), EMotif::Plain, 0, Side));
    TestFalse(TEXT("Invalid motif"), TryBuildSide(600, ESideKind::Solid, static_cast<EMotif>(255), 0, Side));
    return true;
}

#endif
