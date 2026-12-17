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

    bool CheckPart(const FMesh& Mesh, bool bLid, bool bExpectPaint, FAutomationTestBase& Test)
    {
        const int32 Count = Mesh.Positions.Num();
        if (!Count || Mesh.Normals.Num() != Count || Mesh.Colors.Num() != Count || Mesh.UVs.Num() != Count
            || Mesh.LidCoords.Num() != Count || Mesh.Indices.IsEmpty() || Mesh.Indices.Num() % 3 != 0)
        {
            Test.AddError(TEXT("Missing chest attributes"));
            return false;
        }
        FBox Bounds(ForceInit);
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
            if (!Mesh.Positions.IsValidIndex(A) || !Mesh.Positions.IsValidIndex(B) || !Mesh.Positions.IsValidIndex(C))
            {
                Test.AddError(TEXT("Chest index out of bounds"));
                return false;
            }
            const FVector& P = Mesh.Positions[A];
            const FVector& Q = Mesh.Positions[B];
            const FVector& R = Mesh.Positions[C];
            const FVector Normal = FVector::CrossProduct(R - P, Q - P).GetSafeNormal();
            if ((Normal | Mesh.Normals[A]) < .99999 || (Normal | Mesh.Normals[B]) < .99999
                || (Normal | Mesh.Normals[C]) < .99999)
            {
                Test.AddError(FString::Printf(TEXT("Degenerate or reversed chest triangle %d"), I / 3));
                return false;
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
        return true;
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
            if (!bBuilt || Triangles > 3000 || !Tests::CheckPart(Body, false, false, *this)
                || !Tests::CheckPart(Lid, true, bPainted, *this) || !Tests::CheckSweep(Lid, *this))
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
