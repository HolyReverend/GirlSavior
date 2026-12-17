#include "Core/GirlSaviorPlayerController.h"
#include "Core/GirlSaviorGameUserSettings.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"
#include "Characters/GirlSaviorAimComponent.h"
#include "UnrealClient.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "InputKeyEventArgs.h"
#include "SceneView.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedInputComponent.h"
#include "EnhancedPlayerInput.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "InputMappingContext.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorInput, Log, All);

namespace
{
	constexpr int32 WeaponSlotCount = 3;
	const FName ExpeditionBagMappingName(TEXT("Expedition.ShowBag"));
	const FName ExpeditionUpgradesMappingName(TEXT("Expedition.ShowUpgrades"));
}

AGirlSaviorPlayerController::AGirlSaviorPlayerController()
{
	PlayerCameraManagerClass = AGirlSaviorPlayerCameraManager::StaticClass();
}

void AGirlSaviorPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		PlayerSettings = Cast<UGirlSaviorGameUserSettings>(UGameUserSettings::GetGameUserSettings());
		if (auto* Settings = PlayerSettings.Get())
		{
			Settings->OnBindingsChanged.AddUObject(this, &ThisClass::RefreshUserBindings);
			Settings->ApplyAudioSettings(GetWorld());
		}
	}
}

UInputMappingContext* AGirlSaviorPlayerController::CreateEffectiveMappingContext(UInputMappingContext* Source)
{
	auto* Settings = Cast<UGirlSaviorGameUserSettings>(UGameUserSettings::GetGameUserSettings());
	return Source && Settings ? Settings->CreateEffectiveMappingContext(*Source, *this) : Source;
}

void AGirlSaviorPlayerController::RefreshUserBindings()
{
	if (auto* Subsystem = RegisteredInputSubsystem.Get())
	{
		FlushPressedKeys();
		FModifyContextOptions Options;
		Options.bIgnoreAllPressedKeysUntilRelease = true;
		if (RegisteredMappingContext)
		{
			Subsystem->RemoveMappingContext(RegisteredMappingContext, Options);
			RegisteredMappingContext = CreateEffectiveMappingContext(GameplayMappingContext);
			Subsystem->AddMappingContext(RegisteredMappingContext, 0, Options);
		}
		if (RegisteredExpeditionInteractionMappingContext)
		{
			Subsystem->RemoveMappingContext(RegisteredExpeditionInteractionMappingContext, Options);
			RegisteredExpeditionInteractionMappingContext = CreateEffectiveMappingContext(ExpeditionInteractionMappingContext);
			Subsystem->AddMappingContext(RegisteredExpeditionInteractionMappingContext, 1, Options);
		}
	}
}

void AGirlSaviorPlayerController::CopyExpeditionActions(const AGirlSaviorPlayerController& Source)
{
	ExpeditionWeaponMappingContext = Source.ExpeditionWeaponMappingContext;
	WeaponSlotActions = Source.WeaponSlotActions;
	ExpeditionInteractionMappingContext = Source.ExpeditionInteractionMappingContext;
	ExpeditionInteractionAction = Source.ExpeditionInteractionAction;
	ExpeditionBagAction = Source.ExpeditionBagAction;
	ExpeditionUpgradesAction = Source.ExpeditionUpgradesAction;
}

void AGirlSaviorPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (auto* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		for (int32 Index = 0; Index < WeaponSlotActions.Num(); ++Index)
		{
			if (UInputAction* Action = WeaponSlotActions[Index])
			{
				EnhancedInput->BindAction(Action, ETriggerEvent::Started, this, &ThisClass::SelectWeaponSlot, Index);
			}
		}
	}
}

// Only a successfully bound encounter gives the local player slot input.
bool AGirlSaviorPlayerController::RegisterWeaponInput()
{
	RemoveWeaponInput();
	TSet<const UInputAction*> UniqueActions;
	for (const UInputAction* Action : WeaponSlotActions)
	{
		if (Action && Action->ValueType == EInputActionValueType::Boolean)
		{
			UniqueActions.Add(Action);
		}
	}
	auto* Subsystem = RegisteredInputSubsystem.Get();
	if (!Subsystem || !Cast<UEnhancedInputComponent>(InputComponent) || !ExpeditionWeaponMappingContext
		|| WeaponSlotActions.Num() != WeaponSlotCount || UniqueActions.Num() != WeaponSlotCount)
	{
		UE_LOG(LogGirlSaviorInput, Error, TEXT("%s: expedition needs a weapon mapping context and three Boolean actions."),
			*GetPathName());
		return false;
	}

	FModifyContextOptions Options;
	Options.bIgnoreAllPressedKeysUntilRelease = true;
	Subsystem->AddMappingContext(ExpeditionWeaponMappingContext, 1, Options);
	RegisteredWeaponMappingContext = ExpeditionWeaponMappingContext;
	return true;
}

void AGirlSaviorPlayerController::RemoveWeaponInput()
{
	if (auto* Subsystem = RegisteredInputSubsystem.Get(); Subsystem && RegisteredWeaponMappingContext)
	{
		Subsystem->RemoveMappingContext(RegisteredWeaponMappingContext);
	}
	RegisteredWeaponMappingContext = nullptr;
}

void AGirlSaviorPlayerController::SelectWeaponSlot(int32 SlotIndex)
{
	if (auto* Hero = Cast<AGirlSaviorCharacter>(GetPawn()); Hero && RegisteredWeaponMappingContext)
	{
		Hero->GetFireComponent()->TrySelectWeaponSlot(SlotIndex);
	}
}

bool AGirlSaviorPlayerController::RegisterExpeditionInteractionInput(AGirlSaviorExpeditionRoute& Route)
{
	RemoveExpeditionInteractionInput();
	auto* Subsystem = RegisteredInputSubsystem.Get();
	auto* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Subsystem || !EnhancedInput || !ExpeditionInteractionMappingContext || !ExpeditionInteractionAction
		|| ExpeditionInteractionAction->ValueType != EInputActionValueType::Boolean)
	{
		UE_LOG(LogGirlSaviorInput, Error, TEXT("%s requires a mapping context and Boolean action for expedition interactions."),
			*GetPathName());
		return false;
	}
	InteractionRoute = &Route;
	ExpeditionInteractionBindingHandle = EnhancedInput->BindAction(ExpeditionInteractionAction, ETriggerEvent::Started,
		this, &ThisClass::InteractWithExpedition).GetHandle();
	if (ExpeditionBagAction && ExpeditionBagAction != ExpeditionInteractionAction
		&& ExpeditionBagAction->ValueType == EInputActionValueType::Boolean
		&& ExpeditionInteractionMappingContext->GetMappings().ContainsByPredicate([this](const FEnhancedActionKeyMapping& Mapping)
		{
			return Mapping.Action == ExpeditionBagAction && Mapping.GetMappingName() == ExpeditionBagMappingName;
		}))
	{
		ExpeditionBagBindingHandles.Add(EnhancedInput->BindAction(ExpeditionBagAction, ETriggerEvent::Started,
			this, &ThisClass::StartExpeditionBagHold).GetHandle());
		for (const ETriggerEvent CloseEvent : { ETriggerEvent::Completed, ETriggerEvent::Canceled })
		{
			ExpeditionBagBindingHandles.Add(EnhancedInput->BindAction(ExpeditionBagAction, CloseEvent,
				this, &ThisClass::CancelExpeditionBagInput).GetHandle());
		}
	}
	if (ExpeditionUpgradesAction && ExpeditionUpgradesAction != ExpeditionInteractionAction
		&& ExpeditionUpgradesAction != ExpeditionBagAction && ExpeditionUpgradesAction->ValueType == EInputActionValueType::Boolean
		&& ExpeditionInteractionMappingContext->GetMappings().ContainsByPredicate([this](const FEnhancedActionKeyMapping& Mapping)
		{
			return Mapping.Action == ExpeditionUpgradesAction && Mapping.GetMappingName() == ExpeditionUpgradesMappingName;
		}))
	{
		ExpeditionUpgradesBindingHandle = EnhancedInput->BindAction(ExpeditionUpgradesAction, ETriggerEvent::Started,
			this, &ThisClass::InspectExpeditionUpgrades).GetHandle();
	}
	Subsystem->ControlMappingsRebuiltDelegate.AddUniqueDynamic(this, &ThisClass::RefreshExpeditionInteractionKeys);
	FModifyContextOptions Options;
	Options.bIgnoreAllPressedKeysUntilRelease = true;
	RegisteredExpeditionInteractionMappingContext = CreateEffectiveMappingContext(ExpeditionInteractionMappingContext);
	Subsystem->AddMappingContext(RegisteredExpeditionInteractionMappingContext, 1, Options);
	RefreshExpeditionInteractionKeys();
	return true;
}

void AGirlSaviorPlayerController::RemoveExpeditionInteractionInput()
{
	if (ExpeditionInteractionBindingHandle.IsSet())
	{
		if (auto* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
		{
			EnhancedInput->RemoveBindingByHandle(ExpeditionInteractionBindingHandle.GetValue());
			if (ExpeditionUpgradesBindingHandle.IsSet())
			{
				EnhancedInput->RemoveBindingByHandle(ExpeditionUpgradesBindingHandle.GetValue());
			}
			for (const uint32 Handle : ExpeditionBagBindingHandles)
			{
				EnhancedInput->RemoveBindingByHandle(Handle);
			}
		}
		if (auto* Subsystem = RegisteredInputSubsystem.Get())
		{
			Subsystem->ControlMappingsRebuiltDelegate.RemoveDynamic(this, &ThisClass::RefreshExpeditionInteractionKeys);
			Subsystem->RemoveMappingContext(RegisteredExpeditionInteractionMappingContext);
		}
		ExpeditionInteractionBindingHandle.Reset();
	}
	InteractionRoute.Reset();
	RegisteredExpeditionInteractionMappingContext = nullptr;
	ExpeditionUpgradesBindingHandle.Reset();
	ExpeditionBagBindingHandles.Reset();
	CancelExpeditionBagInput();
	RefreshExpeditionInteractionKeys();
}

void AGirlSaviorPlayerController::InteractWithExpedition()
{
	auto* Hero = Cast<AGirlSaviorCharacter>(GetPawn());
	if (auto* Route = InteractionRoute.Get(); Route && Hero && CanUseGameplayInput())
	{
		FText Error;
		Route->TryInteract(*Hero, Error);
	}
}

void AGirlSaviorPlayerController::InspectExpeditionUpgrades()
{
	if (const auto* Route = InteractionRoute.Get(); Route && CanUseGameplayInput())
	{
		if (auto* Encounter = Route->GetBoundEncounter())
		{
			Encounter->TryOpenExpeditionUpgradeInspector(*this);
		}
	}
}

bool AGirlSaviorPlayerController::CanOpenExpeditionBag() const
{
	const auto* Hero = Cast<AGirlSaviorCharacter>(GetPawn());
	const auto* Route = InteractionRoute.Get();
	return Hero && Route && CanUseGameplayInput() && Route->CanOpenLootBag(*Hero);
}

void AGirlSaviorPlayerController::StartExpeditionBagHold()
{
	const bool bWasPressed = bExpeditionBagPressPending;
	bExpeditionBagPressPending = false;
	if (bWasPressed && !bExpeditionBagHeld && CanOpenExpeditionBag())
	{
		bExpeditionBagHeld = true;
		OnExpeditionBagInputChanged.Broadcast();
	}
}

void AGirlSaviorPlayerController::CancelExpeditionBagInput()
{
	bExpeditionBagPressPending = false;
	if (bExpeditionBagHeld)
	{
		bExpeditionBagHeld = false;
		OnExpeditionBagInputChanged.Broadcast();
	}
}

FText AGirlSaviorPlayerController::GetExpeditionBagKeyText() const
{
	return ExpeditionBagKeys.IsEmpty() ? FText::GetEmpty() : ExpeditionBagKeys[0].GetDisplayName();
}

void AGirlSaviorPlayerController::RefreshExpeditionInteractionKeys()
{
	const auto* Subsystem = RegisteredInputSubsystem.Get();
	const TArray<FKey> InteractionKeys = Subsystem && ExpeditionInteractionBindingHandle.IsSet()
		? Subsystem->QueryKeysMappedToAction(ExpeditionInteractionAction) : TArray<FKey>();
	ExpeditionInteractionKeyText = InteractionKeys.IsEmpty() ? FText::GetEmpty() : InteractionKeys[0].GetDisplayName();
	const TArray<FKey> UpgradeKeys = Subsystem && ExpeditionUpgradesBindingHandle.IsSet()
		? Subsystem->QueryKeysMappedToAction(ExpeditionUpgradesAction) : TArray<FKey>();
	ExpeditionUpgradesKey = UpgradeKeys.IsEmpty() ? FKey() : UpgradeKeys[0];
	TArray<FKey> ActiveKeys = Subsystem && !ExpeditionBagBindingHandles.IsEmpty()
		? Subsystem->QueryKeysMappedToAction(ExpeditionBagAction) : TArray<FKey>();
	if (ActiveKeys != ExpeditionBagKeys)
	{
		ExpeditionBagKeys = MoveTemp(ActiveKeys);
		bExpeditionBagPressPending = false;
		bExpeditionBagHeld = false;
		OnExpeditionBagInputChanged.Broadcast();
	}
}

void AGirlSaviorPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	++PossessionRevision;
	if (const auto* Session = UGameInstance::GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>(GetGameInstance());
		Session && Session->ShouldHoldExpeditionInput(*GetWorld()))
	{
		SetGameplayInputAvailable(false);
	}
	if (auto* Hero = Cast<AGirlSaviorCharacter>(GetPawn()); IsLocalController() && Hero)
	{
		RegisterGameplayInput();
		// A same-frame possession round trip may not be observed by the encounter tick.
		if (Hero->GetFireComponent()->HasBoundWeaponInput())
		{
			RegisterWeaponInput();
			if (const auto* Encounter = Hero->GetFireComponent()->GetBoundCombatEncounter())
			{
				if (auto* Route = Encounter->GetBoundExpeditionRoute())
				{
					RegisterExpeditionInteractionInput(*Route);
				}
			}
		}
		// Rebuild area permissions on possession, including a pawn spawned inside a zone.
		SafeAreas.Empty();
		TArray<AActor*> Overlaps;
		InPawn->GetOverlappingActors(Overlaps, AGirlSaviorSafeArea::StaticClass());
		for (AActor* Area : Overlaps) CastChecked<AGirlSaviorSafeArea>(Area)->RegisterPawn(InPawn);
		RestoreGameplayInputMode();
	}
}

// Use the same cursor and capture rules after possession and after closing a local modal.
void AGirlSaviorPlayerController::RestoreGameplayInputMode()
{
	bShowMouseCursor = true;
	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
}

void AGirlSaviorPlayerController::SwitchWalkingContext(UInputMappingContext* Context)
{
	CancelFireSeries();
	ClearAimCursorSample();
	bDashRequested = false;
	if (!Context || GameplayMappingContext == Context) return;
	GameplayMappingContext = Context;
	if (auto* Subsystem = RegisteredInputSubsystem.Get())
	{
		FModifyContextOptions Options;
		// Held movement survives the switch. Boolean actions need a new press.
		Options.bIgnoreAllPressedKeysUntilRelease = true;
		Subsystem->RemoveMappingContext(RegisteredMappingContext, Options);
		RegisteredMappingContext = CreateEffectiveMappingContext(Context);
		Subsystem->AddMappingContext(RegisteredMappingContext, 0, Options);
	}
}

void AGirlSaviorPlayerController::RegisterGameplayInput()
{
	RemoveGameplayInput();
	if (!MoveAction)
	{
		UE_LOG(LogGirlSaviorInput, Error, TEXT("%s: MoveAction is missing."), *GetName());
		return;
	}
	if (MoveAction->ValueType != EInputActionValueType::Axis2D)
	{
		UE_LOG(LogGirlSaviorInput, Error, TEXT("%s: MoveAction must use Axis2D."), *GetName());
		return;
	}
	if (!GameplayMappingContext)
	{
		UE_LOG(LogGirlSaviorInput, Error, TEXT("%s: GameplayMappingContext is missing."), *GetName());
		return;
	}
	UEnhancedInputLocalPlayerSubsystem* Subsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!Subsystem)
	{
		UE_LOG(LogGirlSaviorInput, Error, TEXT("%s: Enhanced Input local player subsystem is missing."), *GetName());
		return;
	}
	if (!Cast<UEnhancedPlayerInput>(PlayerInput))
	{
		UE_LOG(LogGirlSaviorInput, Error, TEXT("%s: PlayerInput must use EnhancedPlayerInput."), *GetName());
		return;
	}
	RegisteredMappingContext = CreateEffectiveMappingContext(GameplayMappingContext);
	Subsystem->AddMappingContext(RegisteredMappingContext, 0);
	RegisteredInputSubsystem = Subsystem;
}

void AGirlSaviorPlayerController::RemoveGameplayInput()
{
	RemoveExpeditionInteractionInput();
	RemoveWeaponInput();
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = RegisteredInputSubsystem.Get())
	{
		if (RegisteredMappingContext)
		{
			Subsystem->RemoveMappingContext(RegisteredMappingContext);
		}
	}
	RegisteredMappingContext = nullptr;
	RegisteredInputSubsystem.Reset();
}

void AGirlSaviorPlayerController::ClearMovementIntent()
{
	ScreenMoveIntent = FVector2D::ZeroVector;
	if (APawn* ControlledPawn = GetPawn())
	{
		ControlledPawn->ConsumeMovementInputVector();
	}
}

// A physical mouse press can reach the viewport before the window gains focus.
FViewport* AGirlSaviorPlayerController::GetGameplayViewport() const
{
	const APawn* ControlledPawn = GetPawn();
	if (!bGameplayInputAvailable || !IsLocalController() || !ControlledPawn || !ControlledPawn->IsLocallyControlled()
		|| !RegisteredMappingContext || !RegisteredInputSubsystem.IsValid() || IsPaused()
		|| GetViewTarget() != ControlledPawn)
	{
		return nullptr;
	}

	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	return LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->Viewport : nullptr;
}

bool AGirlSaviorPlayerController::CanUseGameplayInput() const
{
	const FViewport* Viewport = GetGameplayViewport();
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
	// The isolated expedition probe can dispatch viewport input on a desktop with no active native window.
	if (bAllowBackgroundViewportInputForTest)
	{
		return Viewport && Viewport->HasFocus();
	}
#endif
	return Viewport && Viewport->HasFocus() && Viewport->IsForegroundWindow();
}

void AGirlSaviorPlayerController::ClearAimCursorSample()
{
	if (AGirlSaviorCharacter* Hero = Cast<AGirlSaviorCharacter>(GetPawn()))
	{
		Hero->GetAimComponent()->ClearCursorSample();
	}
}

void AGirlSaviorPlayerController::SetGameplayInputAvailable(bool bAvailable)
{
	bGameplayInputAvailable = bAvailable;
	if (!bAvailable)
	{
		CancelExpeditionBagInput();
		ClearMovementAndAim();
		CancelCombatInput();
	}
}

void AGirlSaviorPlayerController::FlushPressedKeys()
{
	Super::FlushPressedKeys();
	CancelExpeditionBagInput();
	CancelCombatInput();
	ClearMovementAndAim();
}

void AGirlSaviorPlayerController::OnUnPossess()
{
	bProtectCheckpointDash = false;
	++PossessionRevision;
	CancelCombatInput();
	SafeAreas.Empty();
	ClearMovementAndAim();
	RemoveGameplayInput();
	Super::OnUnPossess();
}

void AGirlSaviorPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (auto* Settings = PlayerSettings.Get())
	{
		Settings->OnBindingsChanged.RemoveAll(this);
	}
	bProtectCheckpointDash = false;
	CancelCombatInput();
	ClearMovementAndAim();
	RemoveGameplayInput();
	Super::EndPlay(EndPlayReason);
}

// Discard transient input while keeping the hero's last facing direction.
void AGirlSaviorPlayerController::ClearMovementAndAim()
{
	ClearMovementIntent();
	ClearAimCursorSample();
}

void AGirlSaviorPlayerController::PostProcessInput(float DeltaTime, bool bGamePaused)
{
	Super::PostProcessInput(DeltaTime, bGamePaused);
	bExpeditionBagPressPending = false;
	if (bExpeditionBagHeld && (bGamePaused || !CanOpenExpeditionBag()))
	{
		CancelExpeditionBagInput();
	}
	const bool bTryDash = bDashRequested;
	bDashRequested = false;
	ClearMovementIntent();

	AGirlSaviorCharacter* Hero = Cast<AGirlSaviorCharacter>(GetPawn());
	const UEnhancedPlayerInput* EnhancedInput = Cast<UEnhancedPlayerInput>(PlayerInput);
	const AGirlSaviorPlayerCameraManager* Camera =
		Cast<AGirlSaviorPlayerCameraManager>(PlayerCameraManager);
	const bool bCanMove = !bGamePaused && CanUseGameplayInput() && !IsMoveInputIgnored();
	if (!bCanMove || !Hero || !EnhancedInput || !MoveAction || !Camera)
	{
		ClearAimCursorSample();
		if (!bCanMove)
		{
			CancelDashInput();
		}
		return;
	}

	// Sample once after all signed key mappings have accumulated.
	const FVector2D EvaluatedIntent = EnhancedInput->GetActionValue(MoveAction).Get<FVector2D>();
	if (!FMath::IsFinite(EvaluatedIntent.X) || !FMath::IsFinite(EvaluatedIntent.Y))
	{
		return;
	}
	ScreenMoveIntent = EvaluatedIntent.GetClampedToMaxSize(1.f);
	const FVector WorldIntent = Camera->ToWorldMoveIntent(ScreenMoveIntent);
	if (!WorldIntent.IsNearlyZero())
	{
		Hero->AddMovementInput(WorldIntent.GetSafeNormal(), WorldIntent.Size());
		if (bTryDash && IsDashAllowed())
		{
			CastChecked<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement())
				->TryStartDash(WorldIntent);
		}
	}
}

// The down-edge sample uses the same constrained rectangle as aiming, before focus acquisition completes.
bool AGirlSaviorPlayerController::CanAcceptFirePress(const FInputKeyEventArgs& Params) const
{
	FViewport* Viewport = GetGameplayViewport();
	if (!Viewport || Params.Viewport != Viewport || !IsFireAllowed())
	{
		return false;
	}

	FSceneViewProjectionData Projection;
	float X = 0.f;
	float Y = 0.f;
	if (!GetMousePosition(X, Y) || !GetLocalPlayer()->GetProjectionData(Viewport, Projection)
		|| !FMath::IsFinite(X) || !FMath::IsFinite(Y))
	{
		return false;
	}
	const FIntRect Rect = Projection.GetConstrainedViewRect();
	return Rect.Width() > 0 && Rect.Height() > 0 && X >= Rect.Min.X && Y >= Rect.Min.Y
		&& X < Rect.Max.X && Y < Rect.Max.Y;
}

bool AGirlSaviorPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if (Params.Key == EKeys::Escape && Params.Event == IE_Pressed && CanUseGameplayInput())
	{
		auto* Route = InteractionRoute.Get();
		auto* Encounter = Route ? Route->GetBoundEncounter() : nullptr;
		if (Encounter && Encounter->WantsCheckpointPauseInput() && Encounter->TryOpenCheckpointPause()) return true;
	}
	if (ExpeditionBagKeys.Contains(Params.Key.GetVirtualKey()))
	{
		if (Params.Event == IE_Released)
		{
			CancelExpeditionBagInput();
		}
		else if (Params.Event == IE_Pressed || Params.Event == IE_DoubleClick)
		{
			// Enhanced Input can restart an action after a focus flush while the physical key is still down.
			bExpeditionBagPressPending = CanOpenExpeditionBag();
		}
	}
	// Read readiness on the physical press. Repeats or presses during cooldown never queue.
	const auto* Settings = PlayerSettings.Get();
	const FKey DashKey = Settings ? Settings->GetDashKey() : EKeys::LeftShift;
	const FKey FireKey = Settings ? Settings->GetFireKey(FireButton) : FireButton;
	if (Params.Key == DashKey && Params.Event == IE_Pressed
		&& IsDashAllowed() && CanUseGameplayInput() && !IsMoveInputIgnored() && !IsInSafeArea())
	{
		if (const auto* Hero = Cast<AGirlSaviorCharacter>(GetPawn()))
		{
			const auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement());
			bDashRequested = !Movement->IsDashing() && Movement->GetDashCooldownRemaining() <= 0.0
                && !UGirlSaviorSlipperySurfaces::RejectDashOnWetFloor(Hero);
		}
	}
	if (Params.Key == FireKey)
	{
		if (auto* Hero = Cast<AGirlSaviorCharacter>(GetPawn()))
		{
			if (Params.Event == IE_Released) Hero->GetFireComponent()->SetFireButtonDown(false);
			else if ((Params.Event == IE_Pressed || Params.Event == IE_DoubleClick) && CanAcceptFirePress(Params))
				Hero->GetFireComponent()->SetFireButtonDown(true);
		}
	}
	return Super::InputKey(Params);
}

void AGirlSaviorPlayerController::CancelFireSeries()
{
	if (auto* Hero = Cast<AGirlSaviorCharacter>(GetPawn())) Hero->GetFireComponent()->CancelFireSeries();
}

// Interrupt both combat inputs while leaving their cooldowns intact.
void AGirlSaviorPlayerController::CancelCombatInput()
{
	CancelFireSeries();
	CancelDashInput();
}

// Shared cleanup for focus, pause and possession changes.
void AGirlSaviorPlayerController::CancelDashInput()
{
	bDashRequested = false;
	if (bProtectCheckpointDash) return;
	if (auto* Hero = Cast<AGirlSaviorCharacter>(GetPawn()))
	{
		CastChecked<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement())->CancelDash();
	}
}

bool AGirlSaviorPlayerController::SetPause(bool bPause, FCanUnpause CanUnpauseDelegate)
{
	const bool bSucceeded = Super::SetPause(bPause, CanUnpauseDelegate);
	if (bSucceeded && bPause)
	{
		CancelExpeditionBagInput();
		CancelCombatInput();
	}
	return bSucceeded;
}

bool AGirlSaviorPlayerController::IsFireAllowed() const
{
	return bFireAllowed && !IsInSafeArea();
}

// The area registry is shared by fire and dash. The explicit fire switch remains fire-specific.
bool AGirlSaviorPlayerController::IsInSafeArea() const
{
	for (const auto& Area : SafeAreas) if (Area.IsValid()) return true;
	return false;
}

void AGirlSaviorPlayerController::SetFireAllowed(bool bAllowed)
{
	bFireAllowed = bAllowed;
	if (!bAllowed) CancelFireSeries();
}

void AGirlSaviorPlayerController::SetSafeAreaActive(AActor* Area, bool bActive)
{
	if (!Area) return;
	if (bActive)
	{
		if (SafeAreas.Contains(Area)) return;
		SafeAreas.Add(Area);
		CancelCombatInput();
	}
	else SafeAreas.Remove(Area);
}
