#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Rooms/GirlSaviorAbyssDoorGeometry.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace GirlSavior::AbyssDoor::Tests
{
    bool CheckGate(const FMesh& Mesh, FAutomationTestBase& Test)
    {
        const int32 Count = Mesh.Positions.Num();
        if (Count == 0 || Mesh.Normals.Num() != Count || Mesh.Colors.Num() != Count || Mesh.UVs.Num() != Count
            || Mesh.Motion.Num() != Count || Mesh.Indices.IsEmpty() || Mesh.Indices.Num() % 3 != 0)
        {
            Test.AddError(TEXT("Incomplete gate buffers"));
            return false;
        }

        FBox Bounds(ForceInit);
        // The bottom corner of the mounting diamond touches the tube. Distinguish shared
        // loop vertices from the separate hard faces there, even at identical positions.
        TArray<int32> IncidentTriangles;
        IncidentTriangles.SetNumZeroed(Count);
        for (const int32 Index : Mesh.Indices)
        {
            if (!IncidentTriangles.IsValidIndex(Index))
            {
                Test.AddError(TEXT("Gate index out of range"));
                return false;
            }
            ++IncidentTriangles[Index];
        }
        TSet<int32> TubeVertices;
        TSet<FIntPoint> TubeEdges;
        int32 TubeCounts[2][2] = {};
        float TubeWear[2][2] = {};
        int32 SurfaceMask = 0;
        bool bHasBevel = false;
        for (int32 I = 0; I < Count; ++I)
        {
            const FVector& P = Mesh.Positions[I];
            const FVector2D& Motion = Mesh.Motion[I];
            const FLinearColor& Color = Mesh.Colors[I];
            const int32 Surface = FMath::RoundToInt(Color.B * 4);
            const bool bFixed = Motion.Y == 0;
            if (P.ContainsNaN() || Mesh.UVs[I].ContainsNaN() || Motion.ContainsNaN() || !Mesh.Normals[I].IsNormalized()
                || !FMath::IsFinite(Color.R) || !FMath::IsFinite(Color.G) || !FMath::IsFinite(Color.B)
                || Color.GetMin() < 0 || Color.GetMax() > 1 || Color.B * 4 != Surface
                || !FMath::IsNearlyEqual(Color.A, static_cast<float>(P.Z / 330), .00001f)
                || Motion.X != FMath::Abs(P.Y)
                || (bFixed && Motion.X < 170 && P.Z < 300)
                || (!bFixed && (FMath::Abs(Motion.Y) != 1 || Motion.Y * P.Y < 0 || Motion.X > 170
                    || FMath::Abs(P.X) > 20 || P.Z > 300))
                || (FMath::Abs(Mesh.Normals[I].X) > .99999 && Mesh.UVs[I] != FVector2D(P.Y, P.Z)))
            {
                Test.AddError(FString::Printf(TEXT("Invalid gate vertex %d at %s, motion %s, mask %s"),
                    I, *P.ToString(), *Motion.ToString(), *Color.ToString()));
                return false;
            }
            Bounds += P;
            if (!bFixed && Color.B == .75f && IncidentTriangles[I] == 6)
            {
                const FVector Centre(FMath::Sign(P.X) * 16., Motion.Y * 64., 119.);
                const FVector Radial(0, P.Y - Centre.Y, P.Z - Centre.Z);
                const FVector Offset = P - (Centre + 18. * Radial.GetSafeNormal());
                if (FMath::IsNearlyEqual(Offset.Size(), 3., 1.e-6))
                {
                    const int32 Face = P.X > 0 ? 1 : 0;
                    const int32 Leaf = Motion.Y > 0 ? 1 : 0;
                    if (TubeCounts[Face][Leaf]++ == 0)
                    {
                        TubeWear[Face][Leaf] = Color.R;
                    }
                    if (!Mesh.Normals[I].Equals(Offset / 3., 1.e-6) || Color.R != TubeWear[Face][Leaf]
                        || Color.G != .5f || Mesh.UVs[I] != FVector2D(P.Y, P.Z))
                    {
                        Test.AddError(TEXT("Knocker tube must have radial normals and continuous bronze wear"));
                        return false;
                    }
                    TubeVertices.Add(I);
                }
            }
            SurfaceMask |= 1 << Surface;
            bHasBevel |= Color.G == 1;
        }

        double BackingArea[2][2] = {};
        double BronzeShoeTopArea[2][2] = {};
        bool bHasSeam[2][2] = {};
        bool bHasRing[2][2] = {};
        for (int32 I = 0; I < Mesh.Indices.Num(); I += 3)
        {
            const int32 A = Mesh.Indices[I];
            const int32 B = Mesh.Indices[I+1];
            const int32 C = Mesh.Indices[I+2];
            const FVector& P = Mesh.Positions[A];
            const FVector& Q = Mesh.Positions[B];
            const FVector& R = Mesh.Positions[C];
            const FVector Cross = FVector::CrossProduct(R - P, Q - P);
            const FVector Normal = Cross.GetSafeNormal();
            const double Travel = Mesh.Motion[A].Y;
            const double MinZ = FMath::Min3(P.Z, Q.Z, R.Z);
            const double MinY = FMath::Min3(P.Y, Q.Y, R.Y);
            const double MaxY = FMath::Max3(P.Y, Q.Y, R.Y);
            const bool bTube = TubeVertices.Contains(A);
            // Half a hexagonal section plus half a loop step gives at most ~31 degrees.
            const double MinAlignment = bTube ? .85 : .99999;
            if (bTube != TubeVertices.Contains(B) || bTube != TubeVertices.Contains(C)
                || (Normal | Mesh.Normals[A]) < MinAlignment || (Normal | Mesh.Normals[B]) < MinAlignment
                || (Normal | Mesh.Normals[C]) < MinAlignment || Mesh.Motion[B].Y != Travel || Mesh.Motion[C].Y != Travel
                || (Travel == 0 && MinZ < 300 && MinY < 170 && MaxY > -170))
            {
                Test.AddError(FString::Printf(TEXT("Gate triangle %d at %s / %s / %s has invalid winding, motion or clearance"),
                    I/3, *P.ToString(), *Q.ToString(), *R.ToString()));
                return false;
            }
            if (bTube)
            {
                for (const FIntPoint Edge : {FIntPoint(A,B), FIntPoint(B,C), FIntPoint(C,A)})
                {
                    if (TubeEdges.Contains(Edge) || FVector::Dist(Mesh.Positions[Edge.X], Mesh.Positions[Edge.Y]) > 6.3)
                    {
                        Test.AddError(TEXT("Repeated or oversized knocker triangle edge"));
                        return false;
                    }
                    TubeEdges.Add(Edge);
                }
            }
            if (Travel != 0)
            {
                const double NearY = FMath::Min3(Mesh.Motion[A].X, Mesh.Motion[B].X, Mesh.Motion[C].X);
                const double FarY = FMath::Max3(Mesh.Motion[A].X, Mesh.Motion[B].X, Mesh.Motion[C].X);
                if (FarY - NearY > 29.9)
                {
                    Test.AddError(FString::Printf(TEXT("Moving triangle %d spans %.3f cm across the 30 cm jamb"),
                        I/3, FarY - NearY));
                    return false;
                }
                // Mirror the material travel at rest, mid-slide and parked. Any triangle still
                // visible through the 340 cm opening must retain its full projected width.
                for (double Distance : {0., 87., 174.})
                {
                    const double MovedNear = NearY + FMath::Min(200. - NearY, Distance);
                    const double MovedFar = FarY + FMath::Min(200. - FarY, Distance);
                    if (MovedNear < Distance || MovedFar > 200. || (MovedNear < 170.
                        && !FMath::IsNearlyEqual(MovedFar - MovedNear, FarY - NearY, 1.e-6)))
                    {
                        Test.AddError(FString::Printf(TEXT("Gate triangle %d deforms in the opening at %.0f cm"), I/3, Distance));
                        return false;
                    }
                }
                const int32 Face = P.X + Q.X + R.X > 0 ? 1 : 0;
                const int32 Leaf = Travel > 0 ? 1 : 0;
                if (Mesh.Colors[A].B == 1 && P.X == Q.X && Q.X == R.X && FMath::Abs(P.X) == 4 && Normal.X * P.X > 0)
                {
                    BackingArea[Face][Leaf] += Cross.Size() * .5;
                }
                bHasSeam[Face][Leaf] |= P.Y == 0 && Q.Y == 0 && R.Y == 0 && Normal.Y * Travel < -.99;
                bHasRing[Face][Leaf] |= Mesh.Colors[A].B == .75f && FMath::Abs(P.X) >= 18
                    && MinZ > 90 && MinZ < 105 && Normal.X * P.X > 0;
                if (Mesh.Colors[A].B == .75f && Normal.Z > .99999 && MinZ >= 20 && MinZ <= 22)
                {
                    if (NearY < 5 || FarY > 166)
                    {
                        Test.AddError(TEXT("Bronze shoe must leave the centre split and outer edge visible"));
                        return false;
                    }
                    BronzeShoeTopArea[Face][Leaf] += Cross.Z * .5;
                }
            }
        }
        for (const FIntPoint Edge : TubeEdges)
        {
            if (!TubeEdges.Contains(FIntPoint(Edge.Y, Edge.X)))
            {
                Test.AddError(TEXT("Open seam in the knocker loop or tube section"));
                return false;
            }
        }
        if (!Test.TestEqual(TEXT("Closed triangulated tubes share all edges"), TubeEdges.Num(), TubeVertices.Num() * 6))
        {
            return false;
        }
        for (int32 Face : {0, 1})
        {
            for (int32 Leaf : {0, 1})
            {
                if (!Test.TestTrue(TEXT("Each knocker samples a 24 by 6 round tube"), TubeCounts[Face][Leaf] >= 24 * 6)
                    || !Test.TestTrue(TEXT("Solid outward-facing half-door in square cm"),
                        FMath::IsNearlyEqual(BackingArea[Face][Leaf], 170. * 300., 1.e-6))
                    || !Test.TestTrue(TEXT("Meeting edge and knocker on each leaf"), bHasSeam[Face][Leaf] && bHasRing[Face][Leaf]))
                {
                    return false;
                }
                if (!Test.TestTrue(TEXT("Broad upward bronze ledge survives the foreground cut on each face"),
                        BronzeShoeTopArea[Face][Leaf] >= 2000.))
                {
                    return false;
                }
            }
        }
        return Test.TestTrue(TEXT("Frame projects into both rooms within the insert reserve"),
            Bounds.Min == FVector(-60, -200, 0) && Bounds.Max == FVector(60, 200, 330))
            && Test.TestTrue(TEXT("All five surface classes and bevels"), SurfaceMask == 31 && bHasBevel);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorAbyssDoorGeometryTest, "GirlSavior.Expeditions.AbyssDoors.Geometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorAbyssDoorGeometryTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::AbyssDoor;
    FMesh Gate;
    FMesh Repeat;
    int32 MaxTriangles = 0;
    int32 MaxVertices = 0;
    double TotalSeconds = 0;
    TSet<EMotif> Motifs;
    constexpr int32 Samples = 64;
    for (int32 I = 0; I < Samples; ++I)
    {
        const uint32 Seed = I == Samples-1 ? MAX_uint32 : static_cast<uint32>(I);
        const double Start = FPlatformTime::Seconds();
        const bool bBuilt = TryBuildGate(Seed, Gate);
        TotalSeconds += FPlatformTime::Seconds() - Start;
        if (!bBuilt || !Tests::CheckGate(Gate, *this))
        {
            AddError(FString::Printf(TEXT("Gate generation or validation failed for seed %u"), Seed));
            return false;
        }
        Motifs.Add(Gate.Motif);
        MaxTriangles = FMath::Max(MaxTriangles, Gate.Indices.Num()/3);
        MaxVertices = FMath::Max(MaxVertices, Gate.Positions.Num());
        if (I > 0 && (Repeat.Positions == Gate.Positions || Repeat.Colors == Gate.Colors))
        {
            AddError(FString::Printf(TEXT("Seed %u did not vary shape and wear"), Seed));
            return false;
        }
        if (!TryBuildGate(Seed, Repeat) || Repeat.Motif != Gate.Motif || Repeat.Positions != Gate.Positions
            || Repeat.Normals != Gate.Normals || Repeat.Colors != Gate.Colors || Repeat.UVs != Gate.UVs
            || Repeat.Indices != Gate.Indices || Repeat.Motion != Gate.Motion)
        {
            AddError(FString::Printf(TEXT("Repeat mismatch for seed %u"), Seed));
            return false;
        }
    }
    AddInfo(FString::Printf(TEXT("%d gates, max %d triangles, %d vertices, mean %.3f ms for CPU construction"),
        Samples, MaxTriangles, MaxVertices, TotalSeconds * 1000 / Samples));
    return TestEqual(TEXT("All relief families"), Motifs.Num(), 4)
        && TestTrue(TEXT("Single gate fits the large arch target"), MaxTriangles < 5000);
}

#endif
