#include "Enemies/GirlSaviorShieldbearerVisualComponent.h"

#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UGirlSaviorShieldbearerVisualComponent::UGirlSaviorShieldbearerVisualComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    static ConstructorHelpers::FObjectFinder<USoundBase> Wood(TEXT("/Game/Audio/Combat/SW_ImpactWood.SW_ImpactWood"));
    BlockSound = Wood.Object;
}

void UGirlSaviorShieldbearerVisualComponent::InitializeVisual()
{
    auto* Enemy = Cast<AGirlSaviorEnemyCharacter>(GetOwner());
    if (!Enemy || Shield || Enemy->GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    AddTickPrerequisiteComponent(Enemy->GetAttackComponent());
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto* Glow = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/M_ExpeditionHearthWard.M_ExpeditionHearthWard"));
    auto* Surface = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Combat/M_CombatEnemySurface.M_CombatEnemySurface"));
    if (!Cube || !Sphere || !Glow || !Surface)
    {
        return;
    }

    auto Pivot = [Enemy](USceneComponent* Parent)
    {
        auto* Node = NewObject<USceneComponent>(Enemy);
        Node->SetupAttachment(Parent);
        Node->RegisterComponent();
        return Node;
    };
    // Undo primitive sizing once so every joint below the torso uses centimetres.
    Enemy->BodyVisual->SetStaticMesh(Sphere);
    Enemy->BodyVisual->SetRelativeLocation(FVector::ZeroVector);
    Enemy->BodyVisual->SetRelativeScale3D(FVector(.69, .86, .94));
    auto* Rig = Pivot(Enemy->BodyVisual);
    Rig->SetRelativeScale3D(Enemy->BodyVisual->GetRelativeScale3D().Reciprocal());

    // Engine shape defaults do not expose a working Color parameter in the cooked build.
    auto Paint = [Enemy, Surface](FLinearColor Color)
    {
        auto* Material = UMaterialInstanceDynamic::Create(Surface, Enemy);
        Material->SetVectorParameterValue(TEXT("BaseTint"), Color);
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
    };
    auto* Skin = Paint({.19f, .095f, .21f});
    auto* Hood = Paint({.23f, .22f, .055f});
    auto* Bone = Paint({.74f, .49f, .22f});
    auto* Plank = Paint({.19f, .068f, .029f});
    auto* Iron = Paint({.033f, .022f, .029f});
    Enemy->BodyVisual->SetMaterial(0, Skin);
    for (int Side : {-1, 1})
    {
        Part(Rig, Sphere, Skin, {0, Side * 24., -50}, {44, 37, 74}, FRotator(0, 0, Side * -11.));
        Part(Rig, Cube, Skin, {10, Side * 30., -76}, {44, 30, 21}, FRotator(0, Side * 14., 0));
    }
    Part(Rig, Sphere, Hood, {-3, 0, 37}, {77, 102, 55});
    Part(Rig, Cube, Skin, {20, 0, 44}, {45, 37, 35}, FRotator(-22, 0, 0));
    Part(Rig, Cube, Iron, {42, 0, 42}, {7, 34, 9});
    Part(Rig, Sphere, Skin, {9, -38, 6}, {39, 61, 34});
    Claw = Pivot(Rig);
    Part(Claw, Sphere, Skin, {27, 0, 0}, {79, 32, 34});
    for (int Finger : {-1, 0, 1})
    {
        Part(Claw, Cube, Bone, {67, Finger * 10., -4}, {24, 6, 8}, FRotator(-27, Finger * 12., 0));
    }

    Shield = Pivot(Rig);
    Part(Shield, Cube, Bone, {0, 0, 0}, {10, 99, 119});
    Part(Shield, Cube, Plank, {0, 0, -1}, {13, 85, 104});
    for (int Side : {-1, 1})
    {
        Part(Shield, Cube, Iron, {0, 0, Side * 31.}, {15, 101, 11});
    }
    Spark = Pivot(Shield);
    // A spark on the high, outer corner clears the hood even from behind.
    Spark->SetRelativeLocation({1, -43, 62});
    auto* Flash = UMaterialInstanceDynamic::Create(Glow, Enemy);
    Flash->SetVectorParameterValue(TEXT("Tint"), FLinearColor(14.f, 7.f, 1.8f));
    for (int Ray = 0; Ray < 3; ++Ray)
    {
        Part(Spark, Cube, Flash, {0, 0, 0}, {4, 4, 62}, FRotator(24, 0, Ray * 60. + 10.));
    }
    Part(Spark, Cube, Flash, {0, 0, 0}, {48, 4, 4}, FRotator(-16, 0, 0));
    Spark->SetVisibility(false, true);
    UpdatePose();
    SetComponentTickEnabled(true);
}

void UGirlSaviorShieldbearerVisualComponent::ShowBlock()
{
    if (!Shield)
    {
        return;
    }
    BlockStartSeconds = GetWorld()->GetTimeSeconds();
    UpdatePose();
    if (BlockSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, BlockSound, Shield->GetComponentLocation(), .85f, .88f);
    }
}

void UGirlSaviorShieldbearerVisualComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    UpdatePose();
}

void UGirlSaviorShieldbearerVisualComponent::UpdatePose()
{
    auto* Enemy = CastChecked<AGirlSaviorEnemyCharacter>(GetOwner());
    if (Enemy->GetDamageReceiver()->GetHealth() <= 0.)
    {
        Spark->SetVisibility(false, true);
        SetComponentTickEnabled(false);
        return;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    const bool bRaised = Enemy->IsShieldRaised();
    const double Flash = bRaised ? FMath::Clamp(1. - (Now - BlockStartSeconds) / .16, 0., 1.) : 0.;
    if (Spark->IsVisible() != (Flash > 0.))
    {
        Spark->SetVisibility(Flash > 0., true);
    }
    if (Flash > 0.)
    {
        Spark->SetRelativeScale3D(FVector(FMath::Sqrt(Flash)));
    }
    // Snap the cover to the gameplay boundary. Recoil never opens the guard.
    Shield->SetRelativeLocationAndRotation(bRaised ? FVector(44 - 6 * Flash, -4, -5) : FVector(8, -71, -18),
        bRaised ? FRotator(13 + 9 * Flash, 0, 0) : FRotator(12, -76, 8));

    FRotator Arm(-56, 38, 0);
    if (!bRaised)
    {
        const auto* Attack = Enemy->GetAttackComponent();
        const FRotator Ready(49, 88, 0);
        Arm = Ready;
        if (Attack->GetAttackPhase() == EGirlSaviorEnemyAttackPhase::Recovery)
        {
            // Melee contact is instantaneous. Draw the follow-through during early recovery.
            const double Progress = FMath::Clamp((Now - Attack->GetAttackCue().PhaseStart) / .14, 0., 1.);
            Arm = FMath::Lerp(Ready, FRotator(-38, -20, 0), Progress);
        }
    }
    Claw->SetRelativeLocationAndRotation({3, 37, 23}, Arm);
}
