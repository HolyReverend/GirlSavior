#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorExpeditionInteractionPoint.generated.h"

class UBoxComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
enum class EGirlSaviorRescuePhase : uint8;

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionInteractionKind : uint8
{
    WeaponPickup,
    EarlyExtraction,
    FinalExtraction,
    LootCache,
    RescuePortal,
    Campfire,
    PuzzleAction,
    ReconnaissanceLandmark,
    PersonalRequestPickup
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorExpeditionInteractionPoint : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorExpeditionInteractionPoint();

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    EGirlSaviorExpeditionInteractionKind InteractionKind = EGirlSaviorExpeditionInteractionKind::WeaponPickup;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    FName SourceId;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<UBoxComponent> InteractionVolume;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<UStaticMeshComponent> VisualMesh;

    // Необязательная фигура героини у портала. Поле пустое у остальных точек.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<UStaticMeshComponent> RescueSubjectVisual;

    // Метка без коллизии, которая появляется после подтверждения ориентира.
    UPROPERTY(EditInstanceOnly, Category = "Expedition|Reconnaissance",
        meta = (EditCondition = "InteractionKind == EGirlSaviorExpeditionInteractionKind::ReconnaissanceLandmark"))
    TObjectPtr<AActor> SurveyedMarker;

    // Короткий звук подтверждения в мире. При загрузке контрольной точки не воспроизводится.
    UPROPERTY(EditInstanceOnly, Category = "Expedition|Reconnaissance",
        meta = (EditCondition = "InteractionKind == EGirlSaviorExpeditionInteractionKind::ReconnaissanceLandmark"))
    TObjectPtr<USoundBase> LandmarkActivationSound;

    bool ConfigureCopperRingPickup();
    void SetPickupMesh(UStaticMesh* Mesh);
    void HideCollectedPickup();
    void SetPickupCollected(bool bCollected);
    bool IsPawnInReach(const APawn& Pawn) const;
    UFUNCTION(BlueprintNativeEvent, Category = "Expedition")
    void SetReconnaissanceSurveyed(bool bSurveyed, bool bPlayActivationCue);
    virtual void SetRescueVisualState(EGirlSaviorRescuePhase Phase, bool bHeroInChargeZone) {}
    virtual void PlayVerifiedRescueVisual() { SetActorHiddenInGame(true); }

protected:
    virtual FVector GetInteractionTraceAnchor() const { return GetActorLocation(); }
};
