#include "Expeditions/Rooms/GirlSaviorRoomConnectionFixtureGate.h"

#include "Camera/GirlSaviorCameraChannels.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
#include "Characters/GirlSaviorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#endif

AGirlSaviorRoomConnectionFixtureGate::AGirlSaviorRoomConnectionFixtureGate()
{
    Visual->ComponentTags.Add(TEXT("CameraFade"));
    Visual->SetCollisionResponseToAllChannels(ECR_Ignore);
    Visual->SetCollisionResponseToChannel(GirlSaviorCamera::OcclusionChannel, ECR_Overlap);

    ClosedMarker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ClosedThresholdMarker"));
    ClosedMarker->SetupAttachment(Bounds);
    ClosedMarker->SetMobility(EComponentMobility::Movable);
    ClosedMarker->SetStaticMesh(Visual->GetStaticMesh());
    ClosedMarker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ClosedMarker->SetCanEverAffectNavigation(false);
    ClosedMarker->SetCastShadow(false);
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    // The engine queues Player 0 input if the controller does not exist when the map actor initializes.
    AutoReceiveInput = EAutoReceiveInput::Player0;
#endif
}

void AGirlSaviorRoomConnectionFixtureGate::SetOpen(bool bNewOpen)
{
    Super::SetOpen(bNewOpen);
    // The rendered panel participates only in camera fade while closed. Bounds owns traversal and combat.
    Visual->SetCollisionEnabled(bNewOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);

    // Keep a visible closed-state cue near the floor when the panel fades in front of the player.
    const FVector HalfExtent = Bounds->GetUnscaledBoxExtent();
    const double MarkerHalfHeightCm = FMath::Min(14.0, HalfExtent.Z);
    ClosedMarker->SetRelativeLocation(FVector(0, 0, MarkerHalfHeightCm - HalfExtent.Z));
    ClosedMarker->SetRelativeScale3D(FVector(HalfExtent.X + 2.0, HalfExtent.Y, MarkerHalfHeightCm) / 50.0);
    ClosedMarker->SetVisibility(!bNewOpen);
}

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
void AGirlSaviorRoomConnectionFixtureGate::EnableInput(APlayerController* PlayerController)
{
    if (!PlayerController || !PlayerController->IsLocalController())
    {
        return;
    }

    const bool bNeedsGateBinding = !InputComponent;
    Super::EnableInput(PlayerController);
    if (bNeedsGateBinding && InputComponent)
    {
        InputComponent->BindKey(EKeys::G, IE_Pressed, this, &AGirlSaviorRoomConnectionFixtureGate::ToggleFixtureGate);
    }
}

void AGirlSaviorRoomConnectionFixtureGate::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    DisableInput(nullptr);
    Super::EndPlay(EndPlayReason);
}

void AGirlSaviorRoomConnectionFixtureGate::ToggleFixtureGate()
{
    const bool bWasOpen = IsOpen();
    if (!bWasOpen || !IsDoorwayOccupied())
    {
        SetOpen(!bWasOpen);
    }
}

bool AGirlSaviorRoomConnectionFixtureGate::IsDoorwayOccupied() const
{
    // Open gates disable their own collision, so query the volume that closing would block.
    TArray<FOverlapResult> Overlaps;
    GetWorld()->OverlapMultiByObjectType(Overlaps, Bounds->GetComponentLocation(), Bounds->GetComponentQuat(),
        FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(Bounds->GetScaledBoxExtent()));

    for (const FOverlapResult& Overlap : Overlaps)
    {
        const auto* Capsule = Cast<UCapsuleComponent>(Overlap.GetComponent());
        const auto* Character = Cast<ACharacter>(Overlap.GetActor());
        if (Capsule && Character && Capsule == Character->GetCapsuleComponent()
            && (Character->IsA<AGirlSaviorCharacter>() || Character->IsA<AGirlSaviorEnemyCharacter>()))
        {
            return true;
        }
    }
    return false;
}
#endif
