#include "Camp/CampHearth.h"

#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace CampHearth
{
namespace RecipeV1
{
using GirlSavior::PuzzleArt::FMesh;
const FVector Up = FVector::UpVector;
const FName SurfaceTag(TEXT("CampHearth.Stone"));
const FName FlameTag(TEXT("CampHearth.Flame"));
constexpr int32 Seed = 7201;

FLinearColor Shade(FLinearColor Color, float Factor)
{
    return {Color.R * Factor, Color.G * Factor, Color.B * Factor, Color.A};
}

void Quad(FMesh& Mesh, FVector A, FVector B, FVector C, FVector D, FVector Exterior, FLinearColor Color)
{
    Mesh.Triangle(A,B,C,Exterior,Color);
    Mesh.Triangle(A,C,D,Exterior,Color);
}

// Each wedge has its own dressed corners, worn lip and a chip cut out of the outer arris.
// Measure widths at each apothem to maintain a narrow joint even on the sloping sides.
void Wedge(FMesh& Mesh, int32 Sector, FRandomStream& Wear)
{
    const FVector Radial = FVector::ForwardVector.RotateAngleAxis(45.*Sector, Up);
    const FVector Across = Up ^ Radial;
    const double Height = Wear.FRandRange(22.5f,24.5f);
    const double Break = Wear.FRandRange(-.52f,.52f);
    const double Depth = Wear.FRandRange(1.6f,3.8f);
    const double Cut = Wear.FRandRange(2.1f,4.2f);
    const FLinearColor Stone = Shade({.105f,.068f,.061f,.05f},Wear.FRandRange(.78f,1.12f));
    constexpr int32 Count = 13;
    FVector Loop[4][Count];
    for (int32 Band=0; Band<4; ++Band)
    {
        const double Outer[] = {101.,103.,98.,96.};
        const double Inner[] = {74.,72.,74.,76.};
        const double Elevation[] = {-.8,1.5,Height-2.,Height};
        const double X = Outer[Band], Y = Inner[Band], Z = Elevation[Band];
        const double Joint = Band == 3 ? 2. : .78;
        const auto Point = [&](double Distance, double Side, double Inset=0.)
        {
            return Radial*Distance + Across*(Side*(Distance*.41421356237-Joint-Inset)) + Up*Z;
        };
        FVector* P = Loop[Band];
        P[0] = Point(X,-1,Cut);
        P[1] = Point(X,Break-.105);
        P[2] = Point(X,Break-.025);
        P[3] = Point(X,Break+.075);
        P[4] = Point(X,1,Cut);
        P[5] = Point(X-Cut,1);
        P[6] = Point(Y+2.,1);
        P[7] = Point(Y,1,2.5);
        P[8] = Point(Y,.32);
        P[9] = Point(Y,-.46);
        P[10] = Point(Y,-1,2.5);
        P[11] = Point(Y+2.,-1);
        P[12] = Point(X-Cut,-1);
        if (Band == 2)
        {
            P[2] -= Up*Depth + Radial*1.35;
            P[8] -= Up*1.4;
        }
        if (Band == 3)
        {
            P[2] -= Radial*Depth;
            P[9] += Radial*1.35;
        }
    }
    const FVector Peak = Radial*86. + Across*(Break*36.) + Up*(Height+.48);
    for (int32 I=0; I<Count; ++I)
    {
        const int32 J = (I+1)%Count;
        const FVector Exterior = (Loop[1][J]-Loop[1][I]) ^ Up;
        for (int32 Band=0; Band<3; ++Band)
        {
            const float Light = Band == 2 ? (I>=7 && I<10 ? 2.85f : 1.85f) : Band ? .77f : .45f;
            Quad(Mesh,Loop[Band][I],Loop[Band][J],Loop[Band+1][J],Loop[Band+1][I],
                Exterior,Shade(Stone,Light));
        }
        Mesh.Triangle(Loop[3][I],Loop[3][J],Peak,Up,Shade(Stone,Wear.FRandRange(.97f,1.08f)));
    }
}

// Stagger the seam heights so the face towards the player has a deep amber V.
// The two narrow shoulders are the broken stone itself, not decals over the seam.
void Artifact(FMesh& Mesh)
{
    FVector Profile[7][8];
    for (int32 I=0; I<8; ++I)
    {
        const FVector Axis = FVector::ForwardVector.RotateAngleAxis(225.+45.*I, Up);
        const double Seam = I%2 ? 22. : 14.;
        Profile[0][I] = Axis*18. + Up*.1;
        Profile[1][I] = Axis*24. + Up*9.;
        Profile[2][I] = Axis*(25.-Seam*.24) + Up*(Seam-1.6);
        Profile[3][I] = Axis*(24.-Seam*.24) + Up*(Seam-1.10);
        Profile[4][I] = Axis*(23.8-Seam*.24) + Up*(Seam+1.10);
        Profile[5][I] = Axis*(24.5-Seam*.24) + Up*(Seam+1.65);
        Profile[6][I] = Axis*(I%2 ? 11. : 13.) + Up*(I%2 ? 31. : 28.);
    }
    const FLinearColor Obsidian(.039f,.026f,.031f,.05f);
    const FLinearColor Amber(.85f,.37f,.032f,.71f);
    const FLinearColor Glint(.26f,.094f,.022f,.95f);
    for (int32 I=0; I<8; ++I)
    {
        const int32 J = (I+1)%8;
        const FVector Exterior = Profile[0][I] + Profile[0][J];
        for (int32 Band=0; Band<6; ++Band)
        {
            const FLinearColor Color = Band == 3 ? Amber : Band == 2 || Band == 4 ? Glint :
                Shade(Obsidian,(I%2 ? .78f : 1.35f)*(Band == 5 ? 1.52f : 1.f));
            Quad(Mesh,Profile[Band][I],Profile[Band][J],Profile[Band+1][J],Profile[Band+1][I],Exterior,Color);
        }
        Mesh.Triangle(Profile[6][I], Profile[6][J], Up*36., Up, Shade(Glint,I%2 ? .52f : .27f));
    }
}

// Scorched pavers cover the bright courtyard floor inside the octagon. Space the
// bevels over a continuous bed of ash so no bright floor leaks through the joints.
void Firebed(FMesh& Mesh, FRandomStream& Wear)
{
    for (int32 I=0; I<8; ++I)
    {
        const FVector Axis = FVector::ForwardVector.RotateAngleAxis(45.*I, Up);
        const FVector Tangent = Up ^ Axis;
        const auto Point = [&](double Radius, double Side, double Height)
        {
            return Axis * Radius + Tangent * (Radius * .41421356237 * Side) + Up * Height;
        };
        Mesh.Triangle(Up*.72,Point(74.,-1.,.72),Point(74.,1.,.72),Up,{.022f,.014f,.012f,.05f});
        for (int32 Band=0; Band<3; ++Band)
        {
            const double Inner = 9.+Band*21.5, Outer = Inner+21.5;
            const int32 Count = Band+1;
            for (int32 J=0; J<Count; ++J)
            {
                const double Start = -1.+2.*J/Count, End = -1.+2.*(J+1)/Count;
                const FVector Base[] = {Point(Inner,Start,.72),Point(Outer,Start,.72),
                    Point(Outer,End,.72),Point(Inner,End,.72)};
                const FVector Centre = (Base[0]+Base[1]+Base[2]+Base[3])*.25;
                const FLinearColor Color = Shade({.085f,.047f,.035f,.05f}, Wear.FRandRange(.72f,1.24f));
                const double Rise = Wear.FRandRange(.65f,1.12f);
                for (int32 K=0; K<4; ++K)
                {
                    const FVector A = Base[K], B = Base[(K+1)%4];
                    const FVector C = FMath::Lerp(B,Centre,.044)+Up*Rise;
                    const FVector D = FMath::Lerp(A,Centre,.044)+Up*Rise;
                    Quad(Mesh,A,B,C,D,Up,Shade(Color,.63f));
                    Mesh.Triangle(C,D,Centre+Up*Rise,Up,Color);
                }
            }
        }
    }
}

void Generate(FMesh& Mesh, int32 WearSeed)
{
    FRandomStream Wear(WearSeed);
    for (int32 Sector=0; Sector<8; ++Sector) { Wedge(Mesh,Sector,Wear); }
    Firebed(Mesh,Wear);
    Artifact(Mesh);
}
}

void Build(AActor& Owner, bool bFirstIgnition, UPointLightComponent* EmberLight)
{
    using namespace RecipeV1;
    UWorld* World = Owner.GetWorld();
    if (!World || !Owner.GetRootComponent() || !Owner.GetComponentsByTag(
        UProceduralMeshComponent::StaticClass(), SurfaceTag).IsEmpty()) { return; }

    auto* Stone = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Campfire/MI_CampHearth.MI_CampHearth"));
    auto* Fire = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Campfire/MI_CampFlame.MI_CampFlame"));
    if (!ensure(Stone && Fire)) { return; }

    // Centre of the platform roundel relative to Camp.Campfire.Upgrades, not its prompt.
    const FVector Centre(0.,110.,-90.);
    const float Heat = bFirstIgnition ? 0.f : 1.f;
    FMesh Mesh;
    Generate(Mesh,Seed);
    auto* Rim = NewObject<UProceduralMeshComponent>(&Owner);
    GirlSavior::PuzzleArt::Configure(*Rim);
    Rim->SetupAttachment(Owner.GetRootComponent());
    Rim->SetRelativeLocation(Centre);
    Rim->ComponentTags.Add(SurfaceTag);
    if (!ensure(GirlSavior::PuzzleArt::InstallSection(*Rim, Mesh, Stone, Seed)))
    {
        Rim->DestroyComponent();
        return;
    }
    Rim->SetCustomPrimitiveDataFloat(1, Heat);
    Rim->RegisterComponent();

    // A single, two-sided card just behind the amber cut. Its shader uses world centimetres
    // and game time for the tongue and drifting sparks, so no idle component tick is needed.
    auto* Flame = NewObject<UProceduralMeshComponent>(&Owner);
    GirlSavior::PuzzleArt::Configure(*Flame);
    Flame->SetupAttachment(Owner.GetRootComponent());
    Flame->SetCastShadow(false);
    Flame->ComponentTags.Add(FlameTag);
    // The shader samples offsets from the bounds centre rather than UVs. Keep
    // the full 172 cm span, with a narrow root eclipsed by the lower facets.
    FMesh Card;
    const FVector Across = FVector(-1,1,0).GetSafeNormal();
    const FVector2D Profile[] = {{9.,-86.},{14.,-76.},{21.,-69.},{31.,-63.},
        {37.,-57.},{42.,-49.},{49.,-37.},{66.,-21.},{66.,86.}};
    for (int32 I=1; I<int32(UE_ARRAY_COUNT(Profile)); ++I)
    {
        const FVector2D A = Profile[I-1], B = Profile[I];
        Quad(Card,Up*A.Y-Across*A.X,Up*A.Y+Across*A.X,Up*B.Y+Across*B.X,
            Up*B.Y-Across*B.X,FVector(-1,-1,0),FLinearColor::White);
    }
    Flame->SetRelativeLocation(Centre + FVector(2.,2.,88.));
    if (!ensure(GirlSavior::PuzzleArt::InstallSection(*Flame, Card, Fire, Seed)))
    {
        Flame->DestroyComponent();
        Rim->DestroyComponent();
        return;
    }
    Flame->SetCustomPrimitiveDataFloat(1, Heat);
    Flame->RegisterComponent();

    UE_LOG(LogTemp, Log, TEXT("Camp hearth ignition=%d heat=%.2f light=%d"), bFirstIgnition, Heat, IsValid(EmberLight));
    if (bFirstIgnition)
    {
        const double Start = World->GetTimeSeconds() + .45;
        const TWeakObjectPtr<UPointLightComponent> Light(EmberLight);
        const float Intensity = Light.IsValid() ? Light->Intensity : 0.f;
        if (Light.IsValid()) { Light->SetIntensity(Intensity*.15f); }
        const auto Timer = MakeShared<FTimerHandle>();
        const TWeakObjectPtr<UProceduralMeshComponent> WeakRim(Rim);
        World->GetTimerManager().SetTimer(*Timer, FTimerDelegate::CreateWeakLambda(Flame,
            [World, Start, Flame, WeakRim, Timer, Light, Intensity]
            {
                const float Fraction = FMath::SmoothStep(0.f, 1.35f, float(World->GetTimeSeconds()-Start));
                if (WeakRim.IsValid()) { WeakRim->SetCustomPrimitiveDataFloat(1, Fraction); }
                Flame->SetCustomPrimitiveDataFloat(1, Fraction);
                if (Light.IsValid()) { Light->SetIntensity(Intensity*(.15f+.85f*Fraction)); }
                if (Fraction >= 1.f)
                {
                    UE_LOG(LogTemp, Log, TEXT("Camp hearth lit heat=%.2f lumens=%.1f"), Fraction, Intensity);
                    World->GetTimerManager().ClearTimer(*Timer);
                }
            }), 1.f/60.f, true);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCampHearthRecipeTest, "GirlSavior.Camp.Hearth.Recipe",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCampHearthRecipeTest::RunTest(const FString&)
{
    using namespace RecipeV1;
    FMesh A, Repeat, Other;
    Generate(A,Seed);
    Generate(Repeat,Seed);
    Generate(Other,Seed+1);
    TestTrue(TEXT("Valid stone and artifact buffers"), A.IsValid() && Other.IsValid());
    TestTrue(TEXT("Rebuilding preserves topology and finish"), A.Positions == Repeat.Positions
        && A.Normals == Repeat.Normals && A.Indices == Repeat.Indices
        && A.UVs == Repeat.UVs && A.Colors == Repeat.Colors);
    TestTrue(TEXT("Cosmetic wear changes without changing topology"),
        A.Positions != Other.Positions && A.Indices.Num() == Other.Indices.Num());
    for (const FMesh* Sample : {&A,&Other})
    {
        int32 SeamVertices = 0;
        for (int32 I=0; I<Sample->Positions.Num(); ++I)
        {
            const FVector P = Sample->Positions[I];
            if (P.SizeSquared2D() >= 114.*114. || P.Z > 36. || (P.Z > 25. && P.SizeSquared2D() > 25.*25.))
            {
                AddError(TEXT("Hearth escapes the platform roundel or obstructs the approach"));
                return false;
            }
            if (Sample->Colors[I].A > .625f && Sample->Colors[I].A < .78f) { ++SeamVertices; }
        }
        TestEqual(TEXT("One luminous seam per artifact face"), SeamVertices, 8*6);
    }
    return true;
}
#endif
}
