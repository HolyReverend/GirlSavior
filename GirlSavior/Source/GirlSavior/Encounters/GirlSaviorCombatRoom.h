#pragma once

#include "CoreMinimal.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "GameFramework/Actor.h"
#include "NavModifierComponent.h"
#include "GirlSaviorCombatRoom.generated.h"

class AGirlSaviorCombatRoom;
class AGirlSaviorExpeditionPuzzle;
class UBoxComponent;
class UGirlSaviorWaveProfile;
class UStaticMeshComponent;
class UProceduralMeshComponent;
class UGirlSaviorRoomConnectionStandard;

// Keep the modifier's exact door bounds independent of the collision export.
UCLASS()
class UGirlSaviorDoorNavModifier : public UNavModifierComponent
{
    GENERATED_BODY()

    virtual void CalculateBounds() const override;
};

UCLASS(BlueprintType)
class GIRLSAVIOR_API AGirlSaviorCombatDoor : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorCombatDoor();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Door")
    TObjectPtr<UBoxComponent> Bounds;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Door")
    TObjectPtr<UStaticMeshComponent> Visual;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat Door")
    bool bStartsOpen = true;

    UFUNCTION(BlueprintPure, Category = "Combat Door")
    bool IsOpen() const { return bOpen; }

    UFUNCTION(BlueprintCallable, Category = "Combat Door")
    virtual void SetOpen(bool bNewOpen);

    void EnableClosedPanelCameraFade(UMaterialInterface& FadeMaterial);
    bool TryInstallAbyssGate(const UGirlSaviorRoomConnectionStandard& Standard, UMaterialInterface* Material,
        int32 LayoutSeed, FName ConnectionId);
    void InstallCapriciousDoorFace(FName ConnectionId, FGuid RunId = {});
    void SetCapriciousBrowRaised(bool bRaised);
    void SetPortcullisOwner(AGirlSaviorExpeditionPuzzle* Puzzle);
    void SetFaceHiddenByCamera(bool bCameraObstructed);
    void RestoreOpenState(bool bSavedOpen);
    virtual void Tick(float DeltaSeconds) override;

    FSimpleMulticastDelegate OnOpenChanged;

    bool Crosses(const FVector& Start, const FVector& End, float Radius = 0.f) const;

protected:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleAnywhere, Category = "Combat Door")
    TObjectPtr<UGirlSaviorDoorNavModifier> NavModifier;

    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> GateSurface;

    UPROPERTY(Transient)
    TObjectPtr<UBoxComponent> GateCameraProbe;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UProceduralMeshComponent>> CapriciousFaceHalves;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UProceduralMeshComponent>> CapriciousBrows;

    TWeakObjectPtr<AGirlSaviorExpeditionPuzzle> PortcullisOwner;
    void ProjectCapriciousBrow(float LiftFraction);
    float BrowLiftFraction = 0.f;
    bool bBrowRaised = false;
    void SnapGateToCurrentState();
    void ProjectCapriciousFaceTravel(float TravelCm);
    float OpeningSeconds = 0.f;

    bool bOpen = true;
    bool bPanelProbesCamera = false;
};

USTRUCT(BlueprintType)
struct FGirlSaviorRoomLink
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room Link")
    TObjectPtr<AGirlSaviorCombatRoom> Room;

    // A link with no door remains open.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room Link")
    TObjectPtr<AGirlSaviorCombatDoor> Door;

    // Authored endpoint on this room's side of a linear seam.
    UPROPERTY(EditAnywhere, Category = "Room Link|Checkpoint")
    FName CheckpointOpeningId;

    UPROPERTY(EditAnywhere, Category = "Room Link|Checkpoint")
    FName CheckpointConnectionId;

    UPROPERTY(EditAnywhere, Category = "Room Link|Checkpoint")
    FTransform CheckpointEntryMarker;
};

USTRUCT(BlueprintType)
struct FGirlSaviorWaveEntrance
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave Entrance")
    FName EntranceId = NAME_None;

    // Direction of entry toward the combat space, relative to the room actor.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave Entrance")
    FVector ApproachDirection = FVector::ForwardVector;

    // Exact capsule-center transforms relative to the room actor.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave Entrance", meta = (MakeEditWidget))
    TArray<FTransform> Slots;
};

UCLASS(BlueprintType)
class GIRLSAVIOR_API AGirlSaviorCombatRoom : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorCombatRoom();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Room")
    TObjectPtr<UBoxComponent> Volume;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat Room")
    FName RoomId = NAME_None;

    // Controls reinforcement admission while keeping room links available for traversal.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat Room")
    bool bAllowsReinforcements = true;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat Room")
    TObjectPtr<UGirlSaviorWaveProfile> Profile;

    int32 GeneratedMaximumGroupSize = 0;
    int32 GeneratedFiniteRoomCapacity = 0;

    UPROPERTY(Transient)
    TArray<EGirlSaviorEnemyRole> FiniteEncounterRoles;

    // Derived from the admitted room role, including on checkpoint restore.
    bool bAllowsFinitePursuerPair = false;
    double GeneratedEnemyHealthScale = 1.0;
    double GeneratedEnemyDamageScale = 1.0;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat Room")
    TArray<FGirlSaviorRoomLink> Neighbors;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat Room")
    TArray<FGirlSaviorWaveEntrance> Entrances;

    bool ContainsPoint(const FVector& WorldPoint) const;
    bool IsAdjacentTo(const AGirlSaviorCombatRoom& Other) const;
    bool HasOpenLinkTo(const AGirlSaviorCombatRoom& Other) const;
};
