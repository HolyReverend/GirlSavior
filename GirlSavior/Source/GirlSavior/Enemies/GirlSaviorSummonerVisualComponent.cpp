#include "Enemies/GirlSaviorSummonerVisualComponent.h"

#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace SummonerVisual
{
    constexpr int32 SegmentCount = 12;
    constexpr float FinishSeconds = .20f;

    // Reserve the closing segment for confirmed arrivals, including when a tick hits the deadline exactly.
    int32 VisibleProgress(bool bPreparing, float Progress, bool bClosing)
    {
        if (bPreparing)
        {
            return FMath::Clamp(1 + FMath::FloorToInt(Progress * (SegmentCount - 1)), 1, SegmentCount - 1);
        }
        return bClosing ? SegmentCount : 0;
    }
}

UGirlSaviorSummonerVisualComponent::UGirlSaviorSummonerVisualComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    static ConstructorHelpers::FObjectFinder<USoundBase> Cue(TEXT("/Game/Audio/Combat/SW_ImpactStone.SW_ImpactStone"));
    Stone = Cue.Object;
}

void UGirlSaviorSummonerVisualComponent::InitializeVisual()
{
    auto* Enemy = CastChecked<AGirlSaviorEnemyCharacter>(GetOwner());
    if (Disk || !Enemy->IsSummoner() || Enemy->GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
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

    auto Paint = [Enemy, Surface, Glow](FLinearColor Color, bool bGlow = false)
    {
        auto* Material = UMaterialInstanceDynamic::Create(bGlow ? Glow : Surface, Enemy);
        Material->SetVectorParameterValue(bGlow ? TEXT("Tint") : TEXT("BaseTint"), Color);
        return Material;
    };
    auto Part = [Enemy](USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Finish,
        FVector Center, FVector Size, FRotator Rotation = FRotator::ZeroRotator)
    {
        auto* Piece = NewObject<UStaticMeshComponent>(Enemy);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetCastShadow(false);
        Piece->SetStaticMesh(Mesh);
        Piece->SetMaterial(0, Finish);
        Piece->SetupAttachment(Parent);
        Piece->SetRelativeTransform(FTransform(Rotation, Center, Size / 100.));
        Piece->RegisterComponent();
        return Piece;
    };

    // Preserve the shared hit and death pose. The rig below the torso uses centimetres.
    const double FloorZ = -Enemy->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    Enemy->BodyVisual->SetStaticMesh(Sphere);
    Enemy->BodyVisual->SetRelativeLocation({0, 0, FloorZ + 88});
    Enemy->BodyVisual->SetRelativeScale3D(FVector(.78, .95, .96));
    auto* Rig = NewObject<USceneComponent>(Enemy);
    Rig->SetupAttachment(Enemy->BodyVisual);
    Rig->SetRelativeScale3D(Enemy->BodyVisual->GetRelativeScale3D().Reciprocal());
    Rig->RegisterComponent();

    auto* Plum = Paint({.32f, .064f, .18f});
    auto* Hood = Paint({.16f, .026f, .104f});
    auto* Bone = Paint({.93f, .58f, .29f});
    auto* Bronze = Paint({.42f, .205f, .07f});
    Amber = Paint({4.f, 1.48f, .20f}, true);
    DimAmber = Paint({.39f, .127f, .018f}, true);

    Part(Rig, Sphere, Hood, {0, 0, -53}, {103, 128, 69});
    Part(Rig, Sphere, Plum, {0, 0, -26}, {96, 123, 80});
    Part(Rig, Sphere, Hood, {0, 0, 26}, {75, 87, 71});
    Part(Rig, Sphere, Plum, {0, 0, 6}, {86, 116, 46});
    for (int Side : {-1, 1})
    {
        Part(Rig, Cube, Bone, {19, 27. * Side, 55}, {13, 61, 12}, FRotator(0, 0, -24. * Side));
        Part(Rig, Cube, Bone, {19, 52. * Side, 74}, {12, 11, 25}, FRotator(0, 0, -12. * Side));
        Part(Rig, Cube, Bone, {19, 22. * Side, 73}, {12, 12, 43}, FRotator(0, 0, 9. * Side));
    }

    Disk = NewObject<USceneComponent>(Enemy);
    Disk->SetupAttachment(Rig);
    Disk->RegisterComponent();
    Part(Disk, Sphere, Bronze, {0, 0, 0}, {74, 74, 18});
    Core = Part(Disk, Sphere, DimAmber, {0, 0, 9}, {26, 26, 10});
    for (int Side : {-1, 1})
    {
        Part(Disk, Sphere, Plum, {-20, 33. * Side, -6}, {61, 30, 32});
    }
    PoseDisk(0.f);

    // Keep progress fixed in world heading, independent of torso recoil and facing.
    auto* Ring = NewObject<USceneComponent>(Enemy);
    Ring->SetupAttachment(Enemy->GetRootComponent());
    Ring->SetAbsolute(false, true, false);
    Ring->SetRelativeLocation({0, 0, FloorZ + 4});
    Ring->RegisterComponent();
    for (int32 Index = 0; Index < SummonerVisual::SegmentCount; ++Index)
    {
        const FRotator Angle(0, 360. * Index / SummonerVisual::SegmentCount, 0);
        auto* Segment = Part(Ring, Cube, DimAmber, Angle.Vector() * 95., {15, 39, 2}, Angle);
        Segment->SetVisibility(false);
        Segments.Add(Segment);
    }
    SetComponentTickEnabled(true);
}

void UGirlSaviorSummonerVisualComponent::PoseDisk(float Lift)
{
    Disk->SetRelativeLocationAndRotation({48 + 11. * Lift, 0, -12 + 51. * Lift}, FRotator(-17 + 14. * Lift, 0, 0));
}

void UGirlSaviorSummonerVisualComponent::ShowSegments(int32 Count)
{
    if (Count == LitSegments)
    {
        return;
    }
    for (int32 Index = 0; Index < Segments.Num(); ++Index)
    {
        if ((Count > 0) != (LitSegments > 0))
        {
            Segments[Index]->SetVisibility(Count > 0);
        }
        if ((Index < Count) != (Index < LitSegments))
        {
            Segments[Index]->SetMaterial(0, Index < Count ? Amber.Get() : DimAmber.Get());
        }
    }
    Core->SetMaterial(0, Count > 0 ? Amber.Get() : DimAmber.Get());
    LitSegments = Count;
}

void UGirlSaviorSummonerVisualComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    const auto* Enemy = CastChecked<AGirlSaviorEnemyCharacter>(GetOwner());
    const bool bAlive = Enemy->GetDamageReceiver()->IsAlive();
    const bool bSummoning = bAlive && Enemy->IsSummoning();
    const bool bSuccess = bAlive && Enemy->IsSummonRecovering();
    if (bSummoning != bWasSummoning)
    {
        if (bSuccess)
        {
            SuccessSecondsRemaining = SummonerVisual::FinishSeconds;
        }
        else if (Stone)
        {
            UGameplayStatics::PlaySoundAtLocation(this, Stone, Enemy->GetActorLocation(), .72f, bSummoning ? .64f : 1.18f);
        }
        bWasSummoning = bSummoning;
    }
    const bool bClosing = bSuccess && SuccessSecondsRemaining > 0.f;
    const float Progress = bSummoning ? Enemy->GetSummonProgress() : 0.f;
    if (bSummoning)
    {
        PoseDisk(FMath::SmoothStep(0.f, .2f, Progress));
    }
    else if (bClosing)
    {
        PoseDisk(FMath::SmoothStep(0.f, SummonerVisual::FinishSeconds, SuccessSecondsRemaining));
        SuccessSecondsRemaining -= DeltaTime;
    }
    else if (LitSegments > 0)
    {
        SuccessSecondsRemaining = 0.f;
        PoseDisk(0.f);
    }
    ShowSegments(SummonerVisual::VisibleProgress(bSummoning, Progress, bClosing));
    if (!bAlive)
    {
        SetComponentTickEnabled(false);
    }
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSummonerRingTest, "GirlSavior.Enemies.Summoner.Ring",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSummonerRingTest::RunTest(const FString& Parameters)
{
    using namespace SummonerVisual;
    TestEqual(TEXT("First segment immediately visible"), VisibleProgress(true, 0.f, false), 1);
    TestEqual(TEXT("Half the ring at midpoint"), VisibleProgress(true, .5f, false), SegmentCount / 2);
    TestEqual(TEXT("Deadline alone leaves a gap"), VisibleProgress(true, 1.f, false), SegmentCount - 1);
    TestEqual(TEXT("Cancellation clears stale progress"), VisibleProgress(false, 1.f, false), 0);
    TestEqual(TEXT("Arrival closes the ring with reset progress"), VisibleProgress(false, 0.f, true), SegmentCount);
    TestEqual(TEXT("After the flash the floor clears"), VisibleProgress(false, 0.f, false), 0);
    return true;
}
#endif
