#pragma once

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"

namespace GirlSavior::Passage::Probe
{
// Only objective interactions use fixture positioning. Passage traversal uses the normal movement action.
inline bool StageAt(AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route, const UBoxComponent& Volume)
{
    FVector Position = Volume.GetComponentLocation();
    FHitResult Floor;
    if (!Pawn.GetWorld()->LineTraceSingleByChannel(Floor, Position + FVector(0., 0., 200.),
        Position - FVector(0., 0., 300.), ECC_WorldStatic,
        FCollisionQueryParams(SCENE_QUERY_STAT(PassageFixture), false, &Pawn)))
    {
        return false;
    }
    Position.Z = Floor.ImpactPoint.Z + Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.;
    Pawn.GetCharacterMovement()->StopMovementImmediately();
    if (!Pawn.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics)) return false;
    Route.ResetCheckpointArrival(Pawn.GetActorLocation());
    return true;
}

inline bool MoveAlong(AGirlSaviorCampPlayerController& Controller, const FVector& Position, const FVector& Target)
{
    if (!Controller.CanUseGameplayInput())
    {
        if (Controller.GetCurrentPage() == EGirlSaviorCampPage::Walking)
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
        return true;
    }
    const auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller.PlayerCameraManager);
    auto* Input = Cast<UEnhancedPlayerInput>(Controller.PlayerInput);
    const auto* Move = FindObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
    if (!Camera || !Input || !Move) return false;
    const FVector Direction = (Target - Position).GetSafeNormal2D();
    const FVector2D Intent(FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(1, 0))),
        FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(0, 1))));
    Input->InjectInputForAction(Move, FInputActionValue(Intent));
    return true;
}
}
