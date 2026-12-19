#include "Enemies/GirlSaviorEnemyCharacter.h"

#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace RiftWeaverVisual
{
    constexpr int32 StitchCount = 9;
    enum EPart
    {
        LeftArm, LeftForearm, RightArm, RightForearm, Thread,
        Fill, LeftRail, RightRail, Spine, StartCap, EndCap, FirstDash,
        FirstStitch = FirstDash + StitchCount * 2,
        Source = FirstStitch + StitchCount,
        Destination = Source + 3, Slit, PullA, PullB, Count
    };

    FTransform Bar(const FVector& A, const FVector& B, double Thickness)
    {
        return FTransform((B - A).Rotation(), (A + B) * .5, FVector((B - A).Size(), Thickness, Thickness) / 100.);
    }

    // Keep the outside edges exactly at the clipped limits even for a very short remnant.
    FTransform EndMarker(const FVector& Center, const FRotator& Heading, double HalfLength, int32 Side)
    {
        const double Width = FMath::Min(6., HalfLength);
        const FVector Offset(Side * (HalfLength - Width * .5), 0, 5);
        return FTransform(Heading, Center + Heading.RotateVector(Offset), {Width * .01, 1., .012});
    }

    void Sound(AActor* Owner, const FVector& Location, bool bAir, float Pitch)
    {
        auto* Cue = LoadObject<USoundBase>(nullptr, bAir
            ? TEXT("/Game/Audio/Combat/SW_PursuerSwing.SW_PursuerSwing")
            : TEXT("/Game/Audio/Combat/SW_ImpactWood.SW_ImpactWood"));
        if (Cue)
        {
            UGameplayStatics::PlaySoundAtLocation(Owner, Cue, Location, bAir ? .47f : .65f, Pitch);
        }
    }
}

void AGirlSaviorEnemyCharacter::RefreshRiftWeaverVisuals()
{
    using namespace RiftWeaverVisual;
    if (GetNetMode() == NM_DedicatedServer || !GetWorld() || !BodyVisual)
    {
        return;
    }
    const double HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    if (RiftVisuals.IsEmpty())
    {
        auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
        auto* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
        auto* Surface = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/Art/Materials/Combat/M_CombatEnemySurface.M_CombatEnemySurface"));
        auto* Glow = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/Art/Materials/Expeditions/M_ExpeditionHearthWard.M_ExpeditionHearthWard"));
        if (!ensure(Cube && Sphere && Surface && Glow))
        {
            return;
        }

        auto Paint = [this, Glow, Surface](FLinearColor Color, bool bGlow = false)
        {
            auto* Finish = UMaterialInstanceDynamic::Create(bGlow ? Glow : Surface, this);
            Finish->SetVectorParameterValue(bGlow ? TEXT("Tint") : TEXT("BaseTint"), Color);
            return Finish;
        };
        auto* Plum = Paint({.33f, .12f, .24f});
        auto* Slate = Paint({.19f, .16f, .29f});
        auto* Bone = Paint({.79f, .55f, .45f});
        auto* Cuff = Paint({1.56f, .97f, 1.31f}, true);
        auto* Silk = Paint({5.2f, 3.25f, 7.3f}, true);
        auto* Edge = Paint({8.f, 4.1f, 6.7f}, true);
        auto* Shadow = Paint({.15f, .038f, .112f}, true);

        // Only the figure inherits the combat presenter's recoil and fall.
        BodyVisual->SetStaticMesh(Sphere);
        BodyVisual->SetRelativeLocation({0., 0., 110. - HalfHeight});
        BodyVisual->SetRelativeScale3D({.48, .58, .92});
        auto* Rig = NewObject<USceneComponent>(this);
        Rig->SetupAttachment(BodyVisual);
        Rig->SetRelativeScale3D(BodyVisual->GetRelativeScale3D().Reciprocal());
        Rig->RegisterComponent();
        auto Piece = [this, Rig](UStaticMesh* Shape, UMaterialInterface* Finish, FTransform Pose, bool bWorld = false)
        {
            auto* Part = NewObject<UStaticMeshComponent>(this);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCastShadow(false);
            Part->SetStaticMesh(Shape);
            Part->SetMaterial(0, Finish);
            Part->SetupAttachment(bWorld ? GetRootComponent() : Rig);
            Part->SetAbsolute(bWorld, bWorld, bWorld);
            Part->SetRelativeTransform(Pose);
            Part->SetVisibility(!bWorld);
            Part->RegisterComponent();
            return Part;
        };
        Piece(Sphere, Slate, FTransform(FRotator(14, 0, 0), {5, 0, 55}, {.57, .56, .71}));
        Piece(Sphere, Cuff, FTransform(FRotator(14, 0, 0), {5, 0, 59}, {.59, .58, .08}));
        Piece(Sphere, Plum, FTransform(FRotator::ZeroRotator, {0, 0, 21}, {.56, .91, .39}));
        for (int32 Side : {-1, 1})
        {
            Piece(Cube, Slate, Bar({0, 12. * Side, -22}, {0, 29. * Side, -105}, 15));
            Piece(Cube, Plum, Bar({0, 12. * Side, -1}, {-9, 32. * Side, -65}, 23));
        }
        RiftVisuals.Reserve(Count);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            auto* Finish = Index == LeftForearm || Index == RightForearm ? Cuff
                : Index < Thread ? Bone : Index >= Fill && Index <= RightRail ? Shadow
                : Index >= StartCap && Index < Source ? Edge : Silk;
            RiftVisuals.Add(Piece(Index == Slit ? Sphere : Cube, Finish, FTransform::Identity, Index >= Fill));
        }
    }

    const bool bAlive = DamageReceiver->IsAlive();
    const bool bWarning = bAlive && bSeamWarning;
    const bool bActive = bAlive && bSeamActive;
    const bool bStep = bAlive && bRiftStepping;
    const bool bWasStep = RiftVisuals[Slit]->IsVisible();
    const FVector Origin = GetActorLocation();
    if (bWarning && !RiftVisuals[StartCap]->IsVisible())
    {
        Sound(this, Origin, true, .65f);
    }
    const double Pull = 1. - (GetWorld()->GetTimeSeconds() - RiftContactTime) / .13;
    const bool bContact = bAlive && Pull > 0. && Pull <= 1.;
    // Standing in the warning can resolve release and contact in a single update.
    if ((bActive || (bContact && RiftVisuals[StartCap]->IsVisible())) && !RiftVisuals[Fill]->IsVisible())
    {
        Sound(this, SeamCenter, false, 1.35f);
    }
    if (bStep && !bWasStep)
    {
        Sound(this, Origin, false, 1.6f);
        Sound(this, RiftExit, true, .86f);
    }
    else if (!bStep && bWasStep && bAlive && RiftRecoveryRemaining > 0.f)
    {
        Sound(this, Origin, FVector::Dist2D(Origin, RiftVisuals[Slit]->GetComponentLocation()) < 10., 1.22f);
    }

    const double Draw = bWarning ? FMath::Clamp(1. - RiftPhaseRemaining / .9, 0., 1.) : 0.;
    const double Lower = RiftRecoveryRemaining > 0.f ? 28. : 0.;
    const double HandWidth = 66. - 38. * Draw;
    const double HandZ = -13. + 33. * Draw - Lower;
    for (int32 Side : {-1, 1})
    {
        const int32 Arm = Side < 0 ? LeftArm : RightArm;
        const FVector Elbow(6, Side * 68., 6.);
        RiftVisuals[Arm]->SetRelativeTransform(Bar({0, Side * 32., 24}, Elbow, 13));
        RiftVisuals[Arm + 1]->SetRelativeTransform(Bar(Elbow, {52, Side * HandWidth, HandZ}, 11));
    }
    RiftVisuals[Thread]->SetVisibility(bAlive && Lower == 0.);
    RiftVisuals[Thread]->SetRelativeTransform(Bar({52, -HandWidth, HandZ}, {52, HandWidth, HandZ}, bWarning ? 4. : 2.));

    auto Show = [this](int32 Index, bool bShow, const FTransform& Pose)
    {
        auto* Part = RiftVisuals[Index].Get();
        if (bShow)
        {
            Part->SetWorldTransform(Pose);
        }
        Part->SetVisibility(bShow);
    };
    if (bWarning || bActive)
    {
        const FRotator Heading = SeamAxis.Rotation();
        const double Length = SeamHalfLength * 2.;
        auto Strip = [&](int32 Index, double X, double Y, double Z, double Width, double Depth)
        {
            Show(Index, true, FTransform(Heading, SeamCenter + Heading.RotateVector({X, Y, Z}), {Width * .01, Depth * .01, .012}));
        };
        const double Cell = Length / StitchCount;
        for (int32 Side : {-1, 1})
        {
            // A dark inner keyline keeps the dashes readable across the Torch hotspot.
            Strip(Side < 0 ? LeftRail : RightRail, 0, Side * 44., 3., Length, 12.);
            Show(Side < 0 ? StartCap : EndCap, true, EndMarker(SeamCenter, Heading, SeamHalfLength, Side));
            for (int32 Index = 0; Index < StitchCount; ++Index)
            {
                const double X = (Index + .5) * Cell - SeamHalfLength;
                Strip(FirstDash + (Side > 0 ? StitchCount : 0) + Index, X, Side * 47., 5., Cell * (bActive ? 1. : .63), 6.);
            }
        }
        for (int32 Index = 0; Index < StitchCount; ++Index)
        {
            auto* Stitch = RiftVisuals[FirstStitch + Index].Get();
            if (bActive || Index % 2 == 0)
            {
                Strip(FirstStitch + Index, (Index + .5) * Cell - SeamHalfLength, 0, 4., FMath::Min(4., Cell), 88.);
            }
            else
            {
                Stitch->SetVisibility(false);
            }
        }
        if (bActive)
        {
            Strip(Fill, 0, 0, 2, Length, 100);
            Strip(Spine, 0, 0, 6, Length, 10. * FMath::Clamp(SeamRemaining / .45f, .15f, 1.f));
        }
    }
    else if (RiftVisuals[StartCap]->IsVisible())
    {
        for (int32 Index = Fill; Index < Source; ++Index)
        {
            RiftVisuals[Index]->SetVisibility(false);
        }
    }

    const FVector FloorOffset(0, 0, 5. - HalfHeight);
    const double Progress = FMath::Clamp(1. - RiftPhaseRemaining / .6, 0., 1.);
    for (int32 Index = 0; Index < 3; ++Index)
    {
        Show(Source + Index, bStep, FTransform(FRotator(0, Index * 60., 0), Origin + FloorOffset,
            {1.15 - .81 * Progress, .06, .02}));
    }
    Show(Destination, bStep, FTransform(FRotator::ZeroRotator, RiftExit + FloorOffset, {.52, .52, .02}));
    const double Height = 110. + 66. * Progress;
    Show(Slit, bStep, FTransform(FRotator::ZeroRotator, RiftExit + FloorOffset + FVector(0, 0, Height * .5),
        {.098, .098, Height * .01}));

    for (int32 Side : {-1, 1})
    {
        const FVector Tip = RiftContactPoint + FVector(0, 0, 12.);
        Show(Side == 1 ? PullA : PullB, bContact,
            Bar(Tip, Tip + SeamAxis * (Side * 95. * FMath::Clamp(Pull, 0., 1.)), 4.));
    }
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiftWeaverSeamMarkerTest, "GirlSavior.Enemies.RiftWeaver.ClippedMarkers",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRiftWeaverSeamMarkerTest::RunTest(const FString& Parameters)
{
    const FVector Midpoint(275, 341, -100);
    const FRotator Heading(0, 53, 0);
    for (double HalfLength : {3., 75., 225.})
    {
        for (int32 Side : {-1, 1})
        {
            const FTransform Marker = RiftWeaverVisual::EndMarker(Midpoint, Heading, HalfLength, Side);
            const FVector OuterCorner = Marker.TransformPosition({Side * 50., 50., 0.});
            const FVector Local = Heading.UnrotateVector(OuterCorner - Midpoint);
            TestTrue(TEXT("End cap meets both boundaries"), Local.Equals({Side * HalfLength, 50., 5.}, .001));
        }
    }
    return true;
}
#endif
