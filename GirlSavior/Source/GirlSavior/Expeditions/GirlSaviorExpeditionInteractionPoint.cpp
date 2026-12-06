#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"

#include "Combat/GirlSaviorCombatChannels.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

AGirlSaviorExpeditionInteractionPoint::AGirlSaviorExpeditionInteractionPoint()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("InteractionAnchor")));

    InteractionVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionVolume"));
    InteractionVolume->SetupAttachment(GetRootComponent());
    InteractionVolume->InitBoxExtent(FVector(65.0, 65.0, 100.0));
    InteractionVolume->SetCollisionObjectType(ECC_WorldDynamic);
    InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    InteractionVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
    InteractionVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    InteractionVolume->SetGenerateOverlapEvents(true);
    InteractionVolume->SetCanEverAffectNavigation(false);

    VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
    VisualMesh->SetupAttachment(GetRootComponent());
    VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    VisualMesh->SetCanEverAffectNavigation(false);

    RescueSubjectVisual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RescueSubjectVisual"));
    RescueSubjectVisual->SetupAttachment(GetRootComponent());
    RescueSubjectVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    RescueSubjectVisual->SetCanEverAffectNavigation(false);
}

void AGirlSaviorExpeditionInteractionPoint::SetPickupMesh(UStaticMesh* Mesh)
{
    VisualMesh->SetStaticMesh(Mesh);
    VisualMesh->SetVisibility(true, true);
}

void AGirlSaviorExpeditionInteractionPoint::HideCollectedPickup()
{
    SetPickupCollected(true);
}

void AGirlSaviorExpeditionInteractionPoint::SetPickupCollected(bool bCollected)
{
    VisualMesh->SetVisibility(!bCollected, true);
}

void AGirlSaviorExpeditionInteractionPoint::SetReconnaissanceSurveyed_Implementation(bool bSurveyed, bool bPlayActivationCue)
{
    if (IsValid(SurveyedMarker) && SurveyedMarker->GetWorld() == GetWorld())
    {
        SurveyedMarker->SetActorHiddenInGame(!bSurveyed);
    }
    if (bSurveyed && bPlayActivationCue && LandmarkActivationSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, LandmarkActivationSound, GetActorLocation(), 0.45f);
    }
}

bool AGirlSaviorExpeditionInteractionPoint::IsPawnInReach(const APawn& Pawn) const
{
    constexpr double MaxInteractionDistanceCm = 200.0;
    const FVector PawnCenter = Pawn.GetActorLocation();
    const FVector Anchor = GetInteractionTraceAnchor();
    auto* PawnCollision = Cast<UPrimitiveComponent>(Pawn.GetRootComponent());
    if (Pawn.GetWorld() != GetWorld() || !PawnCollision || !PawnCollision->IsQueryCollisionEnabled()
        || !IsValid(InteractionVolume) || !InteractionVolume->IsQueryCollisionEnabled()
        || FVector::DistSquared(PawnCenter, Anchor) > FMath::Square(MaxInteractionDistanceCm))
    {
        return false;
    }

    FCollisionQueryParams Query(SCENE_QUERY_STAT(ExpeditionInteraction), false, &Pawn);
    // The prompt and deferred exit check use present collision geometry, even before overlap events are delivered.
    if (!InteractionVolume->ComponentOverlapComponent(PawnCollision, PawnCollision->GetComponentLocation(),
        PawnCollision->GetComponentQuat(), Query))
    {
        return false;
    }
    Query.AddIgnoredActor(this);
    return !GetWorld()->LineTraceTestByChannel(PawnCenter, Anchor, ECC_Visibility, Query)
        && !GetWorld()->LineTraceTestByChannel(PawnCenter, Anchor, GirlSaviorCombatChannels::Occluder, Query);
}
