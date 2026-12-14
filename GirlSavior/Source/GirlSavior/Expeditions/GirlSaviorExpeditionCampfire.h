#pragma once

#include "CoreMinimal.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "TimerManager.h"
#include "GirlSaviorExpeditionCampfire.generated.h"

class AGirlSaviorCharacter;
class AGirlSaviorCombatEncounter;
class AGirlSaviorSafeArea;
class UAudioComponent;
class UMaterialInterface;
class UPointLightComponent;
class UProceduralMeshComponent;
class USoundAttenuation;
class USoundBase;
struct FGirlSaviorExpeditionCheckpointCampfire;

UENUM(BlueprintType)
enum class EGirlSaviorCampfirePhase : uint8
{
    Unlit,
    Burning,
    Spent
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorExpeditionCampfire : public AGirlSaviorExpeditionInteractionPoint
{
    GENERATED_BODY()

public:
    AGirlSaviorExpeditionCampfire();

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Campfire")
    TObjectPtr<AGirlSaviorSafeArea> Boundary;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Campfire")
    TArray<TObjectPtr<AActor>> EgressAnchors;

    // Время горения в игровых секундах. Пауза останавливает отсчёт.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Campfire", meta = (ClampMin = "0.01", Units = "s"))
    float BurnDurationSeconds = 30.f;

    // За сколько игровых секунд до угасания подаётся предупреждение.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Campfire", meta = (ClampMin = "0.01", Units = "s"))
    float FadeWarningSeconds = 8.f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire|Presentation")
    TObjectPtr<UPointLightComponent> HearthLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire|Presentation")
    TObjectPtr<UStaticMeshComponent> FlameVisual;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Presentation")
    TObjectPtr<UMaterialInterface> WardOutlineMaterial;

    // Высота контура над полом комнаты в сантиметрах.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Campfire|Presentation", meta = (Units = "cm"))
    float WardOutlineLiftCm = 2.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Presentation")
    TObjectPtr<USoundBase> FadeWarningSound;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Presentation")
    TObjectPtr<USoundAttenuation> FadeWarningAttenuation;

    UFUNCTION(BlueprintPure, Category = "Campfire")
    EGirlSaviorCampfirePhase GetCampfirePhase() const { return Phase; }

    UFUNCTION(BlueprintPure, Category = "Campfire")
    double GetRemainingBurnSeconds() const;

    bool HasValidAuthoredSetup(const AGirlSaviorCombatEncounter& Encounter) const;
    void BindToEncounter(AGirlSaviorCombatEncounter& Encounter);
    bool IsBoundToCurrentRun(const AGirlSaviorCombatEncounter& Encounter) const;
    bool CanIgnite(const AGirlSaviorCombatEncounter& Encounter) const;
    bool IsHeroInsideBoundary(const AGirlSaviorCharacter& Hero) const;
    bool TryIgnite(AGirlSaviorCombatEncounter& Encounter);
    bool CaptureCheckpoint(FName RoomId, FGirlSaviorExpeditionCheckpointCampfire& Out) const;
    bool ApplyCheckpoint(const FGirlSaviorExpeditionCheckpointCampfire& State, FName RoomId);
    void StopCampfire();

protected:
    virtual void PostInitializeComponents() override;
    virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

    UFUNCTION(BlueprintImplementableEvent, Category = "Campfire")
    void OnCampfirePhaseChanged(EGirlSaviorCampfirePhase NewPhase);

    UFUNCTION(BlueprintImplementableEvent, Category = "Campfire")
    void OnCampfireFadeWarning();

private:
    void PrepareHearthVisual();
    bool InstallHearthFuel(uint32 Seed, bool bSpent, UMaterialInterface* Surface);
    void SetFireHeat(float Heat);

    UPROPERTY(VisibleAnywhere, Category = "Campfire|Presentation")
    TObjectPtr<UProceduralMeshComponent> HearthSurface;

    uint32 HearthSeed = 0;
    bool bGeneratedHearth = false;
    bool bSpentFuel = false;

    void FinishBurning(bool bPresentPhase, AGirlSaviorSafeArea* EndingBoundary = nullptr);
    void HandleExpiry();
    void HandleFadeWarning();
    void StartBurnPresentation(const AGirlSaviorSafeArea& Ward);
    void StartFadePresentation();
    void StopBurnPresentation();
    void UpdateFadePresentation();

    UFUNCTION()
    void HandleBoundaryEndPlay(AActor* Actor, EEndPlayReason::Type EndPlayReason);

    TWeakObjectPtr<AGirlSaviorCombatEncounter> BoundEncounter;
    TWeakObjectPtr<AGirlSaviorSafeArea> BoundBoundary;
    FGuid BoundRunId;
    FTimerHandle ExpiryTimer;
    FTimerHandle WarningTimer;
    FTimerHandle FadePresentationTimer;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire|Presentation", meta = (AllowPrivateAccess = "true"))
    TArray<TObjectPtr<UStaticMeshComponent>> WardOutline;
    UPROPERTY(VisibleAnywhere, Category = "Campfire|Presentation")
    TObjectPtr<UAudioComponent> WarningAudio;
    float FullLightIntensity = 0.f;
    FVector FullFlameScale = FVector::OneVector;
    EGirlSaviorCampfirePhase Phase = EGirlSaviorCampfirePhase::Unlit;
};
