#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GirlSaviorPlayerController.generated.h"

class AGirlSaviorExpeditionRoute;
class FViewport;
class UEnhancedInputLocalPlayerSubsystem;
class UGirlSaviorGameUserSettings;
class UInputAction;
class UInputMappingContext;

UCLASS()
class GIRLSAVIOR_API AGirlSaviorPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AGirlSaviorPlayerController();

	UFUNCTION(BlueprintPure, Category = "Prototype|Input")
	FVector2D GetScreenMoveIntent() const { return ScreenMoveIntent; }

	UFUNCTION(BlueprintPure, Category = "Prototype|Input")
	bool CanUseGameplayInput() const;

	UFUNCTION(BlueprintCallable, Category = "Prototype|Input")
	void SetGameplayInputAvailable(bool bAvailable);

	UFUNCTION(BlueprintPure, Category = "Prototype|Input")
	bool GetGameplayInputAvailable() const { return bGameplayInputAvailable; }

	void RestoreGameplayInputMode();
	void SetCheckpointDashProtectedFromInputReset(bool bPreserve) { bProtectCheckpointDash = bPreserve; }

	// Ordered physical button edges feed firing and dash requests.
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;
	virtual bool SetPause(bool bPause, FCanUnpause CanUnpauseDelegate = FCanUnpause()) override;
	virtual void FlushPressedKeys() override;
	UFUNCTION(BlueprintPure, Category="Prototype|Fire")
	bool IsFireAllowed() const;
	UFUNCTION(BlueprintCallable, Category="Prototype|Fire")
	void SetFireAllowed(bool bAllowed);
	void SetSafeAreaActive(AActor* Area, bool bActive);
	bool IsInSafeArea() const;
	bool RegisterWeaponInput();
	void RemoveWeaponInput();
	bool RegisterExpeditionInteractionInput(AGirlSaviorExpeditionRoute& Route);
	void RemoveExpeditionInteractionInput();
	bool IsExpeditionBagHeld() const { return bExpeditionBagHeld; }
	FText GetExpeditionBagKeyText() const;
	const FText& GetExpeditionInteractionKeyText() const { return ExpeditionInteractionKeyText; }
	FKey GetExpeditionUpgradesKey() const { return ExpeditionUpgradesKey; }
	uint32 GetPossessionRevision() const { return PossessionRevision; }
	FSimpleMulticastDelegate OnExpeditionBagInputChanged;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
	void SetAllowBackgroundViewportInputForTest(bool bAllow) { bAllowBackgroundViewportInputForTest = bAllow; }
#endif

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PostProcessInput(float DeltaTime, bool bGamePaused) override;
	virtual bool IsDashAllowed() const { return true; }
	void SwitchWalkingContext(UInputMappingContext* Context);
	void CopyExpeditionActions(const AGirlSaviorPlayerController& Source);

	UPROPERTY(EditDefaultsOnly, Category = "Prototype|Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Prototype|Input")
	FKey FireButton = EKeys::LeftMouseButton;

	UPROPERTY(EditDefaultsOnly, Category = "Prototype|Input")
	TObjectPtr<UInputMappingContext> GameplayMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Weapons|Input")
	TObjectPtr<UInputMappingContext> ExpeditionWeaponMappingContext;

	// Each action corresponds to the matching zero-based weapon slot.
	UPROPERTY(EditDefaultsOnly, Category = "Weapons|Input")
	TArray<TObjectPtr<UInputAction>> WeaponSlotActions;

	UPROPERTY(EditDefaultsOnly, Category = "Expedition|Input")
	TObjectPtr<UInputMappingContext> ExpeditionInteractionMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Expedition|Input")
	TObjectPtr<UInputAction> ExpeditionInteractionAction;

	UPROPERTY(EditDefaultsOnly, Category = "Expedition|Input")
	TObjectPtr<UInputAction> ExpeditionBagAction;

	UPROPERTY(EditDefaultsOnly, Category = "Expedition|Input")
	TObjectPtr<UInputAction> ExpeditionUpgradesAction;

private:
	void SelectWeaponSlot(int32 SlotIndex);
	void InteractWithExpedition();
	void InspectExpeditionUpgrades();
	bool CanOpenExpeditionBag() const;
	void StartExpeditionBagHold();
	void CancelExpeditionBagInput();
	UFUNCTION()
	void RefreshExpeditionInteractionKeys();
	void RegisterGameplayInput();
	void RemoveGameplayInput();
	void RefreshUserBindings();
	UInputMappingContext* CreateEffectiveMappingContext(UInputMappingContext* Source);
	FViewport* GetGameplayViewport() const;
	bool CanAcceptFirePress(const FInputKeyEventArgs& Params) const;
	void ClearMovementAndAim();
	void ClearMovementIntent();
	void ClearAimCursorSample();
	void CancelCombatInput();
	void CancelFireSeries();
	void CancelDashInput();

	bool bFireAllowed = true;
	bool bDashRequested = false;
	bool bProtectCheckpointDash = false;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
	bool bAllowBackgroundViewportInputForTest = false;
#endif
	TSet<TWeakObjectPtr<AActor>> SafeAreas;

	bool bGameplayInputAvailable = true;
	uint32 PossessionRevision = 0;

	FVector2D ScreenMoveIntent = FVector2D::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> RegisteredMappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> RegisteredWeaponMappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> RegisteredExpeditionInteractionMappingContext;

	TWeakObjectPtr<UGirlSaviorGameUserSettings> PlayerSettings;
	TWeakObjectPtr<AGirlSaviorExpeditionRoute> InteractionRoute;
	TOptional<uint32> ExpeditionInteractionBindingHandle;
	TOptional<uint32> ExpeditionUpgradesBindingHandle;
	TArray<uint32, TInlineAllocator<3>> ExpeditionBagBindingHandles;
	TArray<FKey> ExpeditionBagKeys;
	FKey ExpeditionUpgradesKey;
	FText ExpeditionInteractionKeyText;
	bool bExpeditionBagPressPending = false;
	bool bExpeditionBagHeld = false;

	UPROPERTY(Transient)
	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> RegisteredInputSubsystem;
};
