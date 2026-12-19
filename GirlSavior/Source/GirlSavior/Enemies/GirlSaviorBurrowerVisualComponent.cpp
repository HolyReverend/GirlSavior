#include "Enemies/GirlSaviorBurrowerVisualComponent.h"

#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace BurrowerVisual
{
    constexpr int32 EdgeCount = 20;
    constexpr int32 ChipCount = 8;
    constexpr double RadiusCm = 71.;

    FVector CrackPoint(int32 Index)
    {
        Index %= EdgeCount;
        const double Radius = RadiusCm + (Index % 2 ? 4. : -5.) + 4. * FMath::Sin(Index * 2.4);
        return FRotator(0., 360. * Index / EdgeCount, 0.).Vector() * Radius + FVector(0., 0., 4.);
    }

    UMaterialInstanceDynamic* Paint(AActor* Owner, UMaterialInterface* Base, FLinearColor Color, bool bGlow = false)
    {
        auto* Finish = UMaterialInstanceDynamic::Create(Base, Owner);
        Finish->SetVectorParameterValue(bGlow ? TEXT("Tint") : TEXT("BaseTint"), Color);
        return Finish;
    }

    UStaticMeshComponent* Part(USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Finish,
        FVector Center, FVector SizeCm, FRotator Rotation = FRotator::ZeroRotator)
    {
        auto* Piece = NewObject<UStaticMeshComponent>(Parent->GetOwner());
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetCastShadow(false);
        Piece->SetStaticMesh(Mesh);
        Piece->SetMaterial(0, Finish);
        Piece->SetupAttachment(Parent);
        Piece->SetRelativeTransform(FTransform(Rotation, Center, SizeCm / 100.));
        Piece->RegisterComponent();
        return Piece;
    }
}

AGirlSaviorBurrowerMark::AGirlSaviorBurrowerMark()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FloorOrigin")));
    SetActorEnableCollision(false);
    SetCanBeDamaged(false);
}

void AGirlSaviorBurrowerMark::BeginPlay()
{
    Super::BeginPlay();
    using namespace BurrowerVisual;
    StartTime = GetWorld()->GetTimeSeconds();
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Glow = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/M_ExpeditionHearthWard.M_ExpeditionHearthWard"));
    if (!ensure(Cube && Glow))
    {
        Destroy();
        return;
    }
    auto* Edge = Paint(this, Glow, {.84f, .29f, .055f}, true);
    BrightEdge = Paint(this, Glow, {3.8f, 1.3f, .21f}, true);
    for (int32 Index = 0; Index < EdgeCount; ++Index)
    {
        const FVector A = CrackPoint(Index);
        const FVector B = CrackPoint(Index + 1);
        Crack.Add(Part(GetRootComponent(), Cube, Edge, (A + B) * .5,
            {(B - A).Size() + 3., 6., 1.5}, (B - A).Rotation()));
    }
    for (int32 Index = 0; Index < ChipCount; ++Index)
    {
        Chips.Add(Part(GetRootComponent(), Cube, Edge, CrackPoint(Index * EdgeCount / ChipCount) * .84,
            {7., 9., 5.}, FRotator(16., Index * 57., 20.)));
    }
    // Thin displaced patches suggest the ground breaking up without moving the real floor.
    auto* Earth = Paint(this, Glow, {.105f, .059f, .036f}, true);
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const FRotator Angle(0., 120. * Index, 0.);
        Chips.Add(Part(GetRootComponent(), Cube, Earth, Angle.Vector() * 25., {35., 54., 4.}, Angle));
    }
}

void AGirlSaviorBurrowerMark::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const double Progress = FMath::Clamp(GetWorld()->GetTimeSeconds() - StartTime, 0., 1.);
    const int32 Count = FMath::Min(Crack.Num(), 1 + FMath::FloorToInt(Progress * Crack.Num()));
    while (Filled < Count)
    {
        Crack[Filled++]->SetMaterial(0, BrightEdge);
    }
    for (int32 Index = 0; Index < Chips.Num(); ++Index)
    {
        const double Shake = FMath::Sin(Progress * (32. + 21. * Progress) + Index * 5.);
        FVector Location = Chips[Index]->GetRelativeLocation();
        Location.Z = 3. + (2. + 10. * Progress) * FMath::Abs(Shake)
            * (Index < BurrowerVisual::ChipCount ? 1. : .45);
        Chips[Index]->SetRelativeLocation(Location);
    }
}

UGirlSaviorBurrowerVisualComponent::UGirlSaviorBurrowerVisualComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UGirlSaviorBurrowerVisualComponent::InitializeVisual()
{
    using namespace BurrowerVisual;
    auto* Enemy = CastChecked<AGirlSaviorEnemyCharacter>(GetOwner());
    if (Rig || Enemy->GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    auto* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Surface = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Combat/M_CombatEnemySurface.M_CombatEnemySurface"));
    if (!ensure(Sphere && Cube && Surface))
    {
        return;
    }
    const double FloorZ = -Enemy->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    // Keep the presenter's recoil and fall transform independent of the local rise.
    auto* Body = Enemy->BodyVisual.Get();
    Body->SetStaticMesh(Sphere);
    Body->SetRelativeLocation({0., 0., FloorZ + 49.});
    Body->SetRelativeScale3D({1.09, .95, .93});
    Body->SetVisibility(false);
    Rig = NewObject<USceneComponent>(Enemy);
    Rig->SetupAttachment(Body);
    Rig->SetRelativeScale3D(Body->GetRelativeScale3D().Reciprocal());
    Rig->RegisterComponent();

    auto* Ochre = Paint(Enemy, Surface, {.63f, .31f, .105f});
    auto* Umber = Paint(Enemy, Surface, {.29f, .12f, .048f});
    Part(Rig, Sphere, Umber, {-10., 0., 13.}, {122., 118., 78.});
    Part(Rig, Sphere, Ochre, {-18., 0., 30.}, {106., 106., 61.}, FRotator(9., 0., 0.));
    Part(Rig, Sphere, Ochre, {35., 0., 9.}, {71., 72., 48.}, FRotator(-27., 0., 0.));
    Part(Rig, Sphere, Ochre, {43., -50., -22.}, {72., 40., 39.}, FRotator(-21., -9., 0.));
    SwipePaw = Part(Rig, Sphere, Ochre, {43., 50., -22.}, {72., 40., 39.}, FRotator(-21., 9., 0.));
    auto* Dust = Paint(Enemy, Surface, {.74f, .48f, .26f});
    for (int32 Index = 0; Index < ChipCount; ++Index)
    {
        const FVector Point = CrackPoint(Index * EdgeCount / ChipCount);
        Rubble.Add(Part(Enemy->GetRootComponent(), Cube, Index % 2 ? Ochre : Umber,
            {Point.X, Point.Y, FloorZ}, {12., 9., 11.}, FRotator(21., Index * 41., 31.)));
        Rubble.Add(Part(Enemy->GetRootComponent(), Cube, Dust,
            {Point.X * .92, Point.Y * .92, FloorZ}, {4., 4., 4.}, FRotator(22., Index * 37., 11.)));
    }
    StartTime = GetWorld()->GetTimeSeconds();
    PoseRise(0.);
    SetComponentTickEnabled(true);
}

void UGirlSaviorBurrowerVisualComponent::PoseRise(double Progress)
{
    auto* Enemy = CastChecked<AGirlSaviorEnemyCharacter>(GetOwner());
    const double Rise = FMath::SmoothStep(0., .9, Progress);
    Rig->SetRelativeLocation({0., 0., -84. * (1. - Rise) / Enemy->BodyVisual->GetRelativeScale3D().Z});
    if (Rise >= .76)
    {
        Enemy->BodyVisual->SetVisibility(true);
    }
    const double FloorZ = -Enemy->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    for (int32 Index = 0; Index < Rubble.Num(); ++Index)
    {
        auto* Piece = Rubble[Index].Get();
        FVector Point = Piece->GetRelativeLocation();
        const bool bDust = Index % 2 != 0;
        const double Height = bDust ? 14. + Index % 4 * 3. : 27. + Index % 3 * 10.;
        Point.Z = FloorZ + Height * 4. * Progress * (1. - Progress) - 8. * Progress;
        if (bDust)
        {
            Piece->SetRelativeScale3D(FVector(.055 * (1. - .94 * Progress)));
        }
        Piece->SetRelativeLocation(Point);
    }
    if (Progress >= 1.)
    {
        for (const auto& Piece : Rubble)
        {
            Piece->DestroyComponent();
        }
        Rubble.Reset();
        bRising = false;
    }
}

void UGirlSaviorBurrowerVisualComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    const auto* Enemy = CastChecked<AGirlSaviorEnemyCharacter>(GetOwner());
    const bool bAlive = Enemy->GetDamageReceiver()->IsAlive();
    if (bRising)
    {
        PoseRise(bAlive ? FMath::Clamp((GetWorld()->GetTimeSeconds() - StartTime) / .30, 0., 1.) : 1.);
    }
    if (!bAlive)
    {
        SetComponentTickEnabled(false);
        return;
    }
    using EPhase = EGirlSaviorEnemyAttackPhase;
    const auto Phase = Enemy->GetAttackComponent()->GetAttackPhase();
    const double Target = Phase == EPhase::Preparation ? 1. : Phase == EPhase::Approach ? 0. : -.30;
    Lift = FMath::FInterpConstantTo(Lift, Target, static_cast<double>(DeltaTime), Target > 0. ? 5. : 17.);
    SwipePaw->SetRelativeLocationAndRotation({43. - 19. * Lift, 50. + 13. * Lift, -22. + 62. * Lift},
        FRotator(-21. + 60. * Lift, 9. + 20. * Lift, 0.));
}
