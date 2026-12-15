#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Loot/GirlSaviorChestGeometry.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace GirlSavior::Chest::Tests
{
    bool Identical(const FMesh& A, const FMesh& B)
    {
        return A.Positions == B.Positions && A.Indices == B.Indices && A.Normals == B.Normals
            && A.Colors == B.Colors && A.UVs == B.UVs && A.LidCoords == B.LidCoords;
    }

    using EStyle = EGirlSaviorChestStyle;

    bool CheckGripVertex(const FMesh& Mesh, int32 I)
    {
        const FVector& P = Mesh.Positions[I];
        const double Side = FMath::Sign(P.X);
        FVector Centre(Side * 5, FMath::Sign(P.Y) * 47.8, 27);
        if (P.Z >= 27)
        {
            Centre.X = Side * 13;
            Centre.Z = P.Z;
        }
        else if (FMath::Abs(P.X) <= 5)
        {
            Centre.X = P.X;
            Centre.Z = 19;
        }
        else
        {
            Centre += FVector(P.X - Centre.X, 0, P.Z - Centre.Z).GetSafeNormal() * 8;
        }
        return Mesh.Normals[I].Equals((P - Centre) / 2., 1.e-6)
            && Mesh.UVs[I] == FVector2D(P.X, P.Z) && Mesh.Colors[I] == FLinearColor(1, .42f, 0, .98f)
            && FMath::Abs(P.Y) >= 45.79 && FMath::Abs(P.Y) <= 49.81 && P.Z <= 30.001;
    }

    bool CheckPart(const FMesh& Mesh, EStyle Style, bool bLid, bool bExpectPaint, FAutomationTestBase& Test)
    {
        const int32 Count = Mesh.Positions.Num();
        if (!Count || Mesh.Normals.Num() != Count || Mesh.Colors.Num() != Count || Mesh.UVs.Num() != Count
            || Mesh.LidCoords.Num() != Count || Mesh.Indices.IsEmpty() || Mesh.Indices.Num() % 3 != 0)
        {
            Test.AddError(TEXT("Missing chest attributes"));
            return false;
        }
        FBox Bounds(ForceInit);
        TArray<int32> Incident;
        Incident.SetNumZeroed(Count);
        for (const int32 Index : Mesh.Indices)
        {
            if (!Incident.IsValidIndex(Index))
            {
                Test.AddError(TEXT("Chest index out of bounds"));
                return false;
            }
            ++Incident[Index];
        }
        TSet<FIntPoint> GripEdges;
        int32 MountEnds[2][2] = {};
        int32 BarrelVertices = 0;
        int32 SealVertices = 0;
        int32 CurvedBandTriangles = 0;
        int32 ArchShoulders[2][2] = {};
        bool bPaint = false;
        bool bBronze = false;
        bool bRubbed = false;
        bool bDarkWood = false;
        int32 HingeSides = 0;
        for (int32 I = 0; I < Count; ++I)
        {
            const FVector& P = Mesh.Positions[I];
            const FLinearColor& Mask = Mesh.Colors[I];
            if (P.ContainsNaN() || Mesh.UVs[I].ContainsNaN() || Mesh.LidCoords[I] != FVector2D(P.X, P.Y)
                || !Mesh.Normals[I].IsNormalized() || !FMath::IsFinite(Mask.R + Mask.G + Mask.B + Mask.A)
                || Mask.GetMin() < 0 || Mask.GetMax() > 1 || Mask.A <= 0 || Mask.A > 1
                || (Mask.R != 0 && Mask.R != .5f && Mask.R != 1) || (Mask.B > 0 && Mask.R != 0))
            {
                Test.AddError(FString::Printf(TEXT("Invalid chest vertex %d at %s"), I, *P.ToString()));
                return false;
            }
            const double OffsetY = FMath::Abs(FMath::Abs(P.Y) - 26);
            const double PivotRadius = bLid ? FVector2D(P.X, P.Z).Size() : FVector2D(P.X + 32.5, P.Z - 42).Size();
            const bool bBarrel = !bLid && Mask.R == 1 && OffsetY <= 6.001 && PivotRadius <= 3.001;
            if (bLid && Style == EStyle::Final && Mask.R == 1 && Mask.G == .82f
                && FMath::IsNearlyEqual(P.X, 32.5, 1.e-6) && Mesh.UVs[I] == FVector2D(P.X, P.Z))
            {
                // At each pointed crown both bevels meet their mirrored shoulder.
                for (int32 Arch = 0; Arch < 2; ++Arch)
                {
                    if (FMath::IsNearlyEqual(FMath::Abs(P.Y), Arch == 0 ? 47.4 : 46.65, 1.e-6)
                        && FMath::Abs(P.Z - (28 + 8 * Arch)) < 2. && Mesh.Normals[I].Y * P.Y > 0)
                    {
                        const int32 Quadrant = (Mesh.Normals[I].X > 0 ? 1 : 0) + (Mesh.Normals[I].Z > 0 ? 2 : 0);
                        ArchShoulders[P.Y > 0][Arch] |= 1 << Quadrant;
                    }
                }
            }
            if (Mask.G == .42f)
            {
                if (bLid || Style != EStyle::Expedition || !CheckGripVertex(Mesh, I))
                {
                    Test.AddError(TEXT("Grip detached, pinched, or discontinuous at a bend"));
                    return false;
                }
                if (P.Z == 30)
                {
                    ++MountEnds[P.Y > 0][P.X > 0];
                }
            }
            const bool bLatchPin = bLid && FMath::Abs(P.Y) == 10 && FMath::IsNearlyEqual(
                FVector2D(P.X - 62.2, P.Z - 2.9).Size(), 2.3, 1.e-6);
            if ((bBarrel || bLatchPin) && Mask.G == .82f && Incident[I] == 3)
            {
                const FVector AxisPoint = bLid ? FVector(62.2, P.Y, 2.9) : FVector(-32.5, P.Y, 42);
                if (!Mesh.Normals[I].Equals((P - AxisPoint) / (bLid ? 2.3 : 3.), 1.e-6)
                    || Mesh.UVs[I] != FVector2D(P.Y, P.Z))
                {
                    Test.AddError(TEXT("Knuckle normal must point away from the hinge axis"));
                    return false;
                }
                ++BarrelVertices;
            }
            if (bLid && Style == EStyle::Sealed && Mask.G == .82f && Incident[I] == 3
                && (P.X == 61 || FMath::IsNearlyEqual(P.X, 63.3, 1.e-6)))
            {
                const FVector Radial(0, P.Y, P.Z - 1);
                const FVector Expected = (Radial.GetSafeNormal() + FVector(1.5 / 2.3, 0, 0)).GetSafeNormal();
                if (!FMath::IsNearlyEqual(Radial.Size(), P.X == 61 ? 15. : 13.5, 1.e-6)
                    || !Mesh.Normals[I].Equals(Expected, 1.e-6) || Mesh.UVs[I] != FVector2D(-P.Y, -P.Z))
                {
                    Test.AddError(TEXT("Seal must follow the circular tapered rim"));
                    return false;
                }
                ++SealVertices;
            }
            if (!bBarrel)
            {
                Bounds += P;
            }
            if ((bBarrel && PivotRadius > 2.99 && P.Z > 42)
                || (bLid && Mask.R == 1 && OffsetY <= 4.36 && PivotRadius < 2.9))
            {
                HingeSides |= P.Y > 0 ? 1 : 2;
            }
            bPaint |= Mask.B > 0;
            bBronze |= Mask.R == 1;
            bRubbed |= Mask.G > 0;
            bDarkWood |= Mask.R == 0 && Mask.A < .55f;
        }
        if (HingeSides != 3 || bPaint != bExpectPaint || !bBronze || !bRubbed || !bDarkWood
            || Bounds.Min.Y < -50.001 || Bounds.Max.Y > 50.001
            || (bLid && (Bounds.Min.X < 0 || Bounds.Max.X > 65.001 || Bounds.Min.Z < -21 || Bounds.Max.Z > 45))
            || (!bLid && (Bounds.Min.X < -32.501 || Bounds.Max.X > 32.501
                || Bounds.Min.Z != 0 || Bounds.Max.Z != 42)))
        {
            Test.AddError(FString::Printf(TEXT("Chest surface or bounds invalid, lid %d, %s"), bLid, *Bounds.ToString()));
            return false;
        }
        for (int32 I = 0; I < Mesh.Indices.Num(); I += 3)
        {
            const int32 A = Mesh.Indices[I];
            const int32 B = Mesh.Indices[I + 1];
            const int32 C = Mesh.Indices[I + 2];
            const FVector& P = Mesh.Positions[A];
            const FVector& Q = Mesh.Positions[B];
            const FVector& R = Mesh.Positions[C];
            const FVector Normal = FVector::CrossProduct(R - P, Q - P).GetSafeNormal();
            const FLinearColor& Mask = Mesh.Colors[A];
            const bool bUniform = Mask == Mesh.Colors[B] && Mask == Mesh.Colors[C];
            const bool bGrip = bUniform && Mask.G == .42f;
            // A closed boss side joins two circular rims. Hard plates use independent face vertices.
            const bool bBoss = bUniform && Mask.R == 1 && Mask.G == .82f
                && Incident[A] == 3 && Incident[B] == 3 && Incident[C] == 3;
            const bool bBand = bUniform && (Mask.R == .5f || Mask.R == 1)
                && (Style == EStyle::TrapTrial || (bLid && (Style == EStyle::Supply || Style == EStyle::Final)))
                && FMath::Min3(FMath::Abs(P.Y), FMath::Abs(Q.Y), FMath::Abs(R.Y)) >= 27
                && FMath::Max3(Incident[A], Incident[B], Incident[C]) == 3
                && ((Mesh.UVs[A].X == P.Y && Mesh.UVs[B].X == Q.Y && Mesh.UVs[C].X == R.Y)
                    || (Style == EStyle::Final && Mesh.UVs[A] == FVector2D(P.X, P.Z)
                        && Mesh.UVs[B] == FVector2D(Q.X, Q.Z) && Mesh.UVs[C] == FVector2D(R.X, R.Z)));
            const double MinDot = FMath::Min3(Normal | Mesh.Normals[A], Normal | Mesh.Normals[B], Normal | Mesh.Normals[C]);
            if (MinDot < (bGrip || bBoss || bBand ? .88 : .99999))
            {
                Test.AddError(FString::Printf(TEXT("Degenerate or reversed chest triangle %d"), I / 3));
                return false;
            }
            CurvedBandTriangles += bBand && !bBoss && MinDot < .99999;
            if (bGrip)
            {
                for (const FIntPoint Edge : {FIntPoint(A,B), FIntPoint(B,C), FIntPoint(C,A)})
                {
                    if (GripEdges.Contains(Edge))
                    {
                        Test.AddError(TEXT("Repeated grip edge"));
                        return false;
                    }
                    GripEdges.Add(Edge);
                }
            }
            if (!bLid && FMath::Max3(P.Z, Q.Z, R.Z) > 5 && FMath::Min3(P.Z, Q.Z, R.Z) < 43)
            {
                FBox Triangle(ForceInit);
                Triangle += P;
                Triangle += Q;
                Triangle += R;
                if (Triangle.Intersect(FBox(FVector(-12, -34, 5), FVector(12, 34, 43))))
                {
                    Test.AddError(TEXT("Timber or fittings obstruct the hollow case"));
                    return false;
                }
            }
        }
        if (!bLid && Style == EStyle::Expedition)
        {
            for (const FIntPoint Edge : GripEdges)
            {
                if (!GripEdges.Contains(FIntPoint(Edge.Y, Edge.X))
                    && (Mesh.Positions[Edge.X].Z != 30 || Mesh.Positions[Edge.Y].Z != 30))
                {
                    Test.AddError(TEXT("Grip tube is open away from its mounts"));
                    return false;
                }
            }
            for (const auto& Side : MountEnds)
            {
                if (!Test.TestTrue(TEXT("Both grip ends enter their mounts"), Side[0] >= 8 && Side[1] >= 8))
                {
                    return false;
                }
            }
        }
        if (bLid && Style == EStyle::Final)
        {
            for (const auto& End : ArchShoulders)
            {
                if (!Test.TestTrue(TEXT("Both nested arches meet at each end of the vault"), End[0] == 15 && End[1] == 15))
                {
                    return false;
                }
            }
        }
        const bool bHasLatchPin = Style != EStyle::Final && Style != EStyle::Sealed;
        const bool bHasBand = Style == EStyle::TrapTrial || (bLid && (Style == EStyle::Supply || Style == EStyle::Final));
        return Test.TestEqual(TEXT("Closed smooth pin rims"), BarrelVertices, bLid ? (bHasLatchPin ? 24 : 0) : 48)
            && Test.TestEqual(TEXT("Smooth seal rim"), SealVertices, bLid && Style == EStyle::Sealed ? 64 : 0)
            && Test.TestTrue(TEXT("Rounded hoops carry changing normals"), !bHasBand || CurvedBandTriangles >= 12);
    }

    bool CheckSweep(const FMesh& Lid, FAutomationTestBase& Test)
    {
        for (int32 Degrees = 0; Degrees <= 105; Degrees += 3)
        {
            const FQuat Rotation = FRotator(Degrees, 0, 0).Quaternion();
            for (const FVector& Local : Lid.Positions)
            {
                const FVector P = Rotation.RotateVector(Local) + FVector(-32.5, 0, 42);
                if (P.X < -95 || P.X > 38 || P.Z > 113 || P.Z < 20
                    || (P.Z < 41.999 && P.X > -28 && P.X < 28))
                {
                    Test.AddError(FString::Printf(TEXT("Lid out of sweep at %d degrees, %s"), Degrees, *P.ToString()));
                    return false;
                }
            }
        }
        return true;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorChestGeometryTest, "GirlSavior.Expeditions.AbyssChests.Geometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorChestGeometryTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::Chest;
    using EStyle = EGirlSaviorChestStyle;
    FMesh Body;
    FMesh Lid;
    FMesh RepeatBody;
    FMesh RepeatLid;
    constexpr int32 Samples = 24;
    for (EStyle Style : {EStyle::Supply, EStyle::Expedition, EStyle::Final, EStyle::Sealed, EStyle::Puzzle, EStyle::TrapTrial})
    {
        const bool bPainted = Style == EStyle::Supply || Style == EStyle::Expedition || Style == EStyle::TrapTrial;
        double Elapsed = 0;
        int32 MaxTriangles = 0;
        for (int32 I = 0; I < Samples; ++I)
        {
            const uint32 Seed = I == Samples - 1 ? MAX_uint32 : static_cast<uint32>(I);
            const double Start = FPlatformTime::Seconds();
            const bool bBuilt = TryBuildChest(Style, Seed, Body, Lid);
            Elapsed += FPlatformTime::Seconds() - Start;
            const int32 Triangles = (Body.Indices.Num() + Lid.Indices.Num()) / 3;
            MaxTriangles = FMath::Max(MaxTriangles, Triangles);
            if (!bBuilt || Triangles > 3000 || !Tests::CheckPart(Body, Style, false, false, *this)
                || !Tests::CheckPart(Lid, Style, true, bPainted, *this) || !Tests::CheckSweep(Lid, *this))
            {
                AddError(FString::Printf(TEXT("Invalid chest style %d seed %u"), static_cast<int32>(Style), Seed));
                return false;
            }
            if (I > 0 && (Body.Positions == RepeatBody.Positions || Lid.Positions == RepeatLid.Positions
                || Body.Colors == RepeatBody.Colors || Lid.Colors == RepeatLid.Colors))
            {
                AddError(TEXT("Seed did not vary case wear, lid hardware and shade"));
                return false;
            }
            if (!TryBuildChest(Style, Seed, RepeatBody, RepeatLid)
                || !Tests::Identical(Body, RepeatBody) || !Tests::Identical(Lid, RepeatLid))
            {
                AddError(TEXT("Chest buffers changed on repeat"));
                return false;
            }
        }
        AddInfo(FString::Printf(TEXT("Style %d, %d seeds, two sections, max %d triangles, mean %.3f ms CPU build"),
            static_cast<int32>(Style), Samples, MaxTriangles, 1000 * Elapsed / Samples));
    }
    return TestFalse(TEXT("Reject unknown style"), TryBuildChest(static_cast<EStyle>(255), 0, Body, Lid))
        && TestTrue(TEXT("Failure preserves both outputs"), Tests::Identical(Body, RepeatBody) && Tests::Identical(Lid, RepeatLid));
}

#endif
