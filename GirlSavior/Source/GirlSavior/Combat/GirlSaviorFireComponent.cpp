#include "Combat/GirlSaviorFireComponent.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorAimComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Engine/World.h"
#include "Weapons/GirlSaviorFirearm.h"
#include "Weapons/GirlSaviorAssaultRifle.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

bool UGirlSaviorFireComponent::CaptureCheckpointWeapons(FGirlSaviorExpeditionCheckpointHero& State, double Now) const
{
	if (!Firearms.IsValidIndex(ActiveSlotIndex) || !Firearms[ActiveSlotIndex])
	{
		return false;
	}
	State.ActiveWeaponSlot = ActiveSlotIndex;
	State.WeaponSlots.Reset(Firearms.Num());
	for (int32 Index = 0; Index < Firearms.Num(); ++Index)
	{
		auto& Saved = State.WeaponSlots.AddDefaulted_GetRef();
		const auto* Firearm = Firearms[Index].Get();
		if (!Firearm) { continue; }
		const auto& Row = Firearm->GetDefinition();
		Saved.WeaponId = Firearm->GetWeaponId();
		Saved.FirearmClass = FSoftObjectPath(Firearm->GetClass());
		Saved.ProjectileClass = FSoftObjectPath(Row.ProjectileClass.Get());
		Saved.DamagePerProjectile = Row.DamagePerProjectile;
		Saved.ShotsPerSecond = Row.ShotsPerSecond;
		Saved.ProjectileRadiusCm = Row.ProjectileRadius;
		Saved.ProjectileSpeedCmPerSecond = Row.ProjectileSpeed;
		Saved.FullDamageDistanceCm = Row.FullDamageDistance;
		Saved.MaxDistanceCm = Row.MaxDistance;
		Saved.ProjectileCount = Row.ProjectileCount;
		Saved.PelletStepDegrees = Row.PelletStepDegrees;
		Saved.TightShotCount = Row.TightShotCount;
		Saved.TightSpreadDegrees = Row.TightSpreadDegrees;
		Saved.SustainedSpreadDegrees = Row.SustainedSpreadDegrees;
		Saved.SpreadResetSeconds = Row.SpreadResetSeconds;
		Saved.FireCooldownSeconds = Index == ActiveSlotIndex ? FMath::Max(0.0, GetNextShotGameTime() - Now) : 0.0;
		if (const auto* Rifle = Cast<UGirlSaviorAssaultRifle>(Firearm)) { Rifle->CaptureCheckpointBurst(Saved, Now); }
	}
	return true;
}

bool UGirlSaviorFireComponent::TryRestoreCheckpointWeapons(const FGirlSaviorExpeditionCheckpointHero& State, double Now,
	TArray<FGirlSaviorResolvedWeaponSlot>& OutSlots, FText& OutError)
{
	if (State.WeaponSlots.Num() != Firearms.Num() || !Firearms.IsValidIndex(State.ActiveWeaponSlot)
		|| !Firearms[State.ActiveWeaponSlot])
	{
		return false;
	}

	TArray<FGirlSaviorResolvedWeaponSlot> Restored;
	Restored.SetNum(Firearms.Num());
	for (int32 Index = 0; Index < Firearms.Num(); ++Index)
	{
		const auto& Saved = State.WeaponSlots[Index];
		const auto* Firearm = Firearms[Index].Get();
		if (!Firearm)
		{
			if (!Saved.WeaponId.IsNone()) { return false; }
			continue;
		}
		if (Firearm->GetWeaponId() != Saved.WeaponId) { return false; }
		auto Row = Firearm->GetDefinition();
		if (Saved.FirearmClass != FSoftObjectPath(Firearm->GetClass())
			|| Saved.ProjectileClass != FSoftObjectPath(Row.ProjectileClass.Get())) { return false; }
		Saved.ApplySavedTuningTo(Row);
		Restored[Index] = {Saved.WeaponId, MoveTemp(Row)};
	}
	if (ValidateSlotsAndGetFirstEquippedWeaponIndex(Restored, OutError) == INDEX_NONE)
	{
		return false;
	}
	OutError = FText::GetEmpty();
	// Reject an invalid burst before constructing rifles, which draw from the global random stream.
	for (int32 Index = 0; Index < Restored.Num(); ++Index)
	{
		const auto& Slot = Restored[Index];
		if (!Slot.WeaponId.IsNone() && Slot.Row.FirearmClass->IsChildOf(UGirlSaviorAssaultRifle::StaticClass())
			&& !UGirlSaviorAssaultRifle::CanRestoreCheckpointBurst(State.WeaponSlots[Index], Slot.Row))
		{
			return false;
		}
	}

	auto RestoredFirearms = CreateExpeditionFirearms(Restored, false);
	for (int32 Index = 0; Index < RestoredFirearms.Num(); ++Index)
	{
		if (auto* Rifle = Cast<UGirlSaviorAssaultRifle>(RestoredFirearms[Index].Get());
			Rifle && !Rifle->TryRestoreCheckpointBurst(State.WeaponSlots[Index], Now))
		{
			return false;
		}
	}
	Schedule = {};
	Schedule.PreserveDeadline(Now + State.WeaponSlots[State.ActiveWeaponSlot].FireCooldownSeconds);
	OutSlots = MoveTemp(Restored);
	EquipExpeditionFirearms(MoveTemp(RestoredFirearms), State.ActiveWeaponSlot);
	return true;
}

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorFire, Log, All);

UGirlSaviorFireComponent::UGirlSaviorFireComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	PrimaryComponentTick.bRunOnAnyThread = false;
}

void UGirlSaviorFireComponent::BeginPlay()
{
	Super::BeginPlay();
	// Every launch consumes the final aim sample from this frame.
	if (auto* Hero = Cast<AGirlSaviorCharacter>(GetOwner()))
		AddTickPrerequisiteComponent(Hero->GetAimComponent());
}

void UGirlSaviorFireComponent::SetFireButtonDown(bool bDown)
{
	if (bDown)
	{
		if (auto* Hero = Cast<AGirlSaviorCharacter>(GetOwner()); Hero && Hero->IsDuckCurseActive())
		{
			Hero->OnDuckFireDenied.Broadcast();
			return;
		}
	}
	if (bDown && GetWorld()) Schedule.Press(GetWorld()->GetTimeSeconds());
	else Schedule.Release();
}

void UGirlSaviorFireComponent::CancelFireSeries()
{
	Schedule.Cancel();
}

// Configure the default case through the same slot path as the combat fixture.
bool UGirlSaviorFireComponent::ConfigurePistol(const UDataTable& Table, FText& OutError)
{
	TArray<FGirlSaviorResolvedWeaponSlot> Slots;
	return ResolveWeaponLoadout(Table, FGirlSaviorWeaponLoadout{}, Slots, OutError)
		&& ConfigureExpeditionWeapons(Slots, INDEX_NONE, OutError);
}

// Validate the complete snapshot before replacing live instances and input state.
bool UGirlSaviorFireComponent::ConfigureExpeditionWeapons(TConstArrayView<FGirlSaviorResolvedWeaponSlot> Slots,
	int32 PreferredIndex, FText& OutError, bool bKeepEquippedInstances)
{
	const int32 FirstSlot = ValidateSlotsAndGetFirstEquippedWeaponIndex(Slots, OutError);
	if (FirstSlot == INDEX_NONE)
	{
		return false;
	}
	auto NewFirearms = CreateExpeditionFirearms(Slots, bKeepEquippedInstances);
	const int32 NewActiveSlotIndex = NewFirearms.IsValidIndex(PreferredIndex) && NewFirearms[PreferredIndex]
		? PreferredIndex : FirstSlot;
	CancelFireSeries();
	OutError = FText::GetEmpty();
	EquipExpeditionFirearms(MoveTemp(NewFirearms), NewActiveSlotIndex);
	return true;
}

int32 UGirlSaviorFireComponent::ValidateSlotsAndGetFirstEquippedWeaponIndex(TConstArrayView<FGirlSaviorResolvedWeaponSlot> Slots,
	FText& OutError) const
{
	const auto* Hero = Cast<AGirlSaviorCharacter>(GetOwner());
	const auto* Capsule = Hero ? Hero->GetCapsuleComponent() : nullptr;
	if (!Capsule || Slots.Num() != FGirlSaviorWeaponLoadout::SlotCount)
	{
		OutError = NSLOCTEXT("GirlSaviorWeapons", "InvalidSlotCount", "Проверьте три слота оружия и капсулу героя.");
		return INDEX_NONE;
	}

	int32 FirstSlot = INDEX_NONE;
	TSet<FName> WeaponIds;
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const auto& Slot = Slots[Index];
		if (Slot.WeaponId.IsNone())
		{
			continue;
		}
		if (WeaponIds.Contains(Slot.WeaponId) || Slot.Row.ProjectileRadius >= Capsule->GetScaledCapsuleRadius())
		{
			OutError = NSLOCTEXT("GirlSaviorWeapons", "InvalidEquippedWeapon", "Проверьте набор и размер снаряда оружия.");
			return INDEX_NONE;
		}
		if (!Slot.Row.Validate(OutError))
		{
			return INDEX_NONE;
		}
		if (!FMath::IsFinite(Slot.Row.ShotsPerSecond * SupportRateMultiplier))
		{
			OutError = NSLOCTEXT("GirlSaviorWeapons", "InvalidEffectiveRate", "Итоговый темп стрельбы недопустим.");
			return INDEX_NONE;
		}
		WeaponIds.Add(Slot.WeaponId);
		if (FirstSlot == INDEX_NONE)
		{
			FirstSlot = Index;
		}
	}
	if (FirstSlot == INDEX_NONE)
	{
		OutError = NSLOCTEXT("GirlSaviorWeapons", "EmptyEquipment", "Выберите хотя бы одно оружие.");
	}
	return FirstSlot;
}

TArray<TObjectPtr<UGirlSaviorFirearm>> UGirlSaviorFireComponent::CreateExpeditionFirearms(
	TConstArrayView<FGirlSaviorResolvedWeaponSlot> Slots, bool bKeepEquippedInstances)
{
	TArray<TObjectPtr<UGirlSaviorFirearm>> NewFirearms;
	NewFirearms.SetNum(Slots.Num());
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const auto& Slot = Slots[Index];
		if (!Slot.WeaponId.IsNone())
		{
			if (bKeepEquippedInstances && GetWeaponSlotId(Index) == Slot.WeaponId)
			{
				NewFirearms[Index] = Firearms[Index];
				continue;
			}
			auto* Firearm = NewObject<UGirlSaviorFirearm>(this, Slot.Row.FirearmClass);
			Firearm->Initialize(Slot.WeaponId, Slot.Row);
			NewFirearms[Index] = Firearm;
		}
	}
	return NewFirearms;
}

void UGirlSaviorFireComponent::EquipExpeditionFirearms(TArray<TObjectPtr<UGirlSaviorFirearm>>&& NewFirearms,
	int32 NewActiveSlotIndex)
{
	ActiveSlotIndex = NewActiveSlotIndex;
	Firearms = MoveTemp(NewFirearms);
	OnWeaponChanged.Broadcast(ActiveSlotIndex);
}

UGirlSaviorFirearm* UGirlSaviorFireComponent::GetActiveFirearm() const
{
	return Firearms.IsValidIndex(ActiveSlotIndex) ? Firearms[ActiveSlotIndex].Get() : nullptr;
}

FName UGirlSaviorFireComponent::GetWeaponSlotId(int32 SlotIndex) const
{
	return Firearms.IsValidIndex(SlotIndex) && Firearms[SlotIndex] ? Firearms[SlotIndex]->GetWeaponId() : NAME_None;
}

// A presentation snapshot keeps the position of every slot and exposes no mutable firearm.
FGirlSaviorWeaponView UGirlSaviorFireComponent::GetWeaponView() const
{
	FGirlSaviorWeaponView View;
	View.Slots.SetNum(FGirlSaviorWeaponLoadout::SlotCount);
	View.ActiveIndex = ActiveSlotIndex;
	for (int32 Index = 0; Index < FMath::Min(Firearms.Num(), View.Slots.Num()); ++Index)
	{
		if (const auto* Firearm = Firearms[Index].Get())
		{
			FGirlSaviorWeaponSlotView& Slot = View.Slots[Index];
			const auto& Definition = Firearm->GetDefinition();
			Slot.WeaponId = Firearm->GetWeaponId();
			Slot.DisplayName = Definition.DisplayName;
			Slot.Icon = Definition.Icon;
		}
	}
	return View;
}

const FGirlSaviorWeaponRow* UGirlSaviorFireComponent::GetConfiguredWeaponDefinition() const
{
	const auto* Firearm = GetActiveFirearm();
	return Firearm ? &Firearm->GetDefinition() : nullptr;
}

#if WITH_DEV_AUTOMATION_TESTS
void UGirlSaviorFireComponent::SeedEquippedTestWeapon(int32 Seed)
{
	if (auto* Firearm = GetActiveFirearm())
	{
		const FGirlSaviorWeaponRow Definition = Firearm->GetDefinition();
		Firearm->Initialize(Firearm->GetWeaponId(), Definition, Seed);
	}
}
#endif

const AGirlSaviorCombatEncounter* UGirlSaviorFireComponent::GetBoundCombatEncounter() const
{
	return CombatEncounter.Get();
}

bool UGirlSaviorFireComponent::HasBoundWeaponInput() const
{
	const auto* Encounter = CombatEncounter.Get();
	return Encounter && Encounter->GetHero() == GetOwner()
		&& (Encounter->GetRunState() == EGirlSaviorRunState::Waiting || Encounter->GetRunState() == EGirlSaviorRunState::Active);
}

// A successful switch clears the press, including a ready tap in the current frame.
bool UGirlSaviorFireComponent::TrySelectWeaponSlot(int32 SlotIndex)
{
	const auto* Hero = Cast<AGirlSaviorCharacter>(GetOwner());
	const auto* Controller = Hero ? Cast<AGirlSaviorPlayerController>(Hero->GetController()) : nullptr;
	if (SlotIndex == ActiveSlotIndex || GetWeaponSlotId(SlotIndex).IsNone() || !HasBoundWeaponInput() || !Controller
		|| !Hero->GetDamageReceiver()->IsAlive() || !Controller->CanUseGameplayInput())
	{
		return false;
	}

	CancelFireSeries();
	ActiveSlotIndex = SlotIndex;
	OnWeaponChanged.Broadcast(ActiveSlotIndex);
	return true;
}

// Read the combat pawn's authored defaults for direct-entry maps.
bool UGirlSaviorFireComponent::ResolveDefaultWeapons(bool bUseTestLoadout,
	TArray<FGirlSaviorResolvedWeaponSlot>& OutSlots, FText& OutError) const
{
	if (!bUsesExpeditionWeapons || !IsValid(DefaultWeaponTable))
	{
		OutError = NSLOCTEXT("GirlSaviorWeapons", "MissingDefaultTable", "Таблица оружия боевого персонажа недоступна.");
		return false;
	}
	FGirlSaviorWeaponLoadout Loadout;
	if (bUseTestLoadout)
	{
		Loadout.Slot2 = TEXT("Shotgun");
		Loadout.Slot3 = TEXT("AssaultRifle");
	}
	return ResolveWeaponLoadout(*DefaultWeaponTable, Loadout, OutSlots, OutError);
}

// Restore same-pawn instances only while the same encounter owns the run.
bool UGirlSaviorFireComponent::SetCombatEncounter(AGirlSaviorCombatEncounter* InEncounter,
	TConstArrayView<FGirlSaviorResolvedWeaponSlot> Slots, int32 PreferredIndex, double Deadline)
{
	if (!InEncounter)
	{
		SuspendCombatEncounter();
		PreparedWeaponEncounter.Reset();
		Firearms.Reset();
		ActiveSlotIndex = INDEX_NONE;
		Schedule = {};
		return true;
	}
	FText Error;
	if (!bUsesExpeditionWeapons || (PreparedWeaponEncounter.Get() != InEncounter
		&& !ConfigureExpeditionWeapons(Slots, PreferredIndex, Error)))
	{
		UE_LOG(LogGirlSaviorFire, Error, TEXT("%s: could not bind expedition weapons: %s"),
			*GetPathName(), *Error.ToString());
		return false;
	}
	PreparedWeaponEncounter = InEncounter;
	CombatEncounter = InEncounter;
	Schedule.PreserveDeadline(Deadline);
	CancelFireSeries();
	return true;
}

// Clear the input gate and held press during a transient possession gap.
void UGirlSaviorFireComponent::SuspendCombatEncounter()
{
	CombatEncounter.Reset();
	SupportRateMultiplier = 1.f;
	CancelFireSeries();
}

// Change future shot intervals without resetting the existing scheduled deadline.
bool UGirlSaviorFireComponent::SetSupportRateMultiplier(float Multiplier)
{
	if (!FMath::IsFinite(Multiplier) || Multiplier < 1.f || (Multiplier != 1.f && !GetActiveFirearm()))
	{
		return false;
	}
	for (const auto& Firearm : Firearms)
	{
		if (Firearm && !FMath::IsFinite(Firearm->GetDefinition().ShotsPerSecond * Multiplier))
		{
			return false;
		}
	}
	SupportRateMultiplier = Multiplier;
	return true;
}

// The legacy fixture retains its independent prototype firing rate.
float UGirlSaviorFireComponent::GetEffectiveShotsPerSecond() const
{
	const auto* Definition = GetConfiguredWeaponDefinition();
	return Definition ? Definition->ShotsPerSecond * SupportRateMultiplier : (bUsesExpeditionWeapons ? 0.f : ShotsPerSecond);
}

void UGirlSaviorFireComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	auto* Hero = Cast<AGirlSaviorCharacter>(GetOwner());
	auto* PC = Hero ? Cast<AGirlSaviorPlayerController>(Hero->GetController()) : nullptr;
	auto* Aim = Hero ? Hero->GetAimComponent() : nullptr;
	auto* Encounter = CombatEncounter.Get();
	const bool bCombatMode = bUsesExpeditionWeapons;
	auto* Firearm = GetActiveFirearm();
	if (!PC || Hero->IsDuckCurseActive() || !PC->CanUseGameplayInput() || !PC->IsFireAllowed() || !Aim || !Aim->IsCursorInsideGameView()
		|| (bCombatMode && (!Firearm || !Encounter || Encounter->GetRunState() != EGirlSaviorRunState::Active)))
	{
		CancelFireSeries();
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Schedule.ConsumeDue(Now)) return;
	const float Rate = GetEffectiveShotsPerSecond();
	if (!FMath::IsFinite(Rate) || Rate <= 0.f
		|| (!bCombatMode && (!ProjectileClass || ProjectileClass->HasAnyClassFlags(CLASS_Abstract))))
	{
		UE_LOG(LogGirlSaviorFire, Error, TEXT("%s: firing needs a finite positive rate and a concrete projectile class."), *GetPathName());
		CancelFireSeries();
		return;
	}
	const FVector Position = Hero->GetCapsuleComponent()->GetComponentLocation();
	const FVector Direction = Aim->GetAimDirection();
	bool bLaunched;
	FGirlSaviorWeaponShotCue Cue;
	if (bCombatMode)
	{
		const FGirlSaviorWeaponFireContext Context{Hero, Encounter, Position, Direction, Now};
		bLaunched = Firearm->TryFire(Context, Cue);
	}
	else
	{
		FActorSpawnParameters Params;
		Params.Owner = Hero;
		Params.Instigator = Hero;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		bLaunched = GetWorld()->SpawnActor<AGirlSaviorTestProjectile>(ProjectileClass, Position,
			FRotator(0., Direction.Rotation().Yaw, 0.), Params) != nullptr;
	}
	if (!bLaunched)
	{
		UE_LOG(LogGirlSaviorFire, Error, TEXT("%s: projectile spawn failed."), *GetPathName());
		CancelFireSeries();
		return;
	}
	Schedule.Launched(Now, Rate);
	UE_LOG(LogGirlSaviorFire, Display, TEXT("Shot time=%.6f position=%s direction=%s rate=%.3f"),
		Now, *Position.ToString(), *Direction.ToString(), Rate);
	if (bCombatMode)
	{
		OnWeaponShot.Broadcast(Cue);
	}
	// Maintain the original Blueprint event on Demo and the standalone fixture without a presenter.
	if (!Encounter || !Encounter->HasFeedbackPresenter())
	{
		OnShotCue.Broadcast(Position, Direction);
	}
}
