#include "Combat/GirlSaviorDamageReceiverComponent.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Math/NumericLimits.h"
#include "Misc/ScopeExit.h"
#include "Engine/World.h"

namespace
{
	// Delivery and faction come from independent producers. Reject unknown serialized values.
	bool IsKnownFaction(EGirlSaviorFaction Faction)
	{
		return Faction == EGirlSaviorFaction::Hero || Faction == EGirlSaviorFaction::Enemy
			|| Faction == EGirlSaviorFaction::Neutral;
	}

	bool IsDirectHit(EGirlSaviorDamageDelivery Delivery)
	{
		return Delivery == EGirlSaviorDamageDelivery::DirectProjectile || Delivery == EGirlSaviorDamageDelivery::DirectMelee
			|| Delivery == EGirlSaviorDamageDelivery::DirectCharge || Delivery == EGirlSaviorDamageDelivery::DirectBoulder;
	}
}

// Damage reception is event-driven and needs no frame tick.
UGirlSaviorDamageReceiverComponent::UGirlSaviorDamageReceiverComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

// Snapshot asset values once. A failed initialization leaves the receiver available for setup.
bool UGirlSaviorDamageReceiverComponent::InitializeVitals(const UGirlSaviorVitalsSettings* Settings, EGirlSaviorFaction InFaction,
	double PermanentMaxHealthMultiplier)
{
	return Settings && InitializeVitals(Settings->GetVitals(), InFaction, PermanentMaxHealthMultiplier);
}

bool UGirlSaviorDamageReceiverComponent::InitializeVitals(const FGirlSaviorVitals& Settings, EGirlSaviorFaction InFaction,
	double PermanentMaxHealthMultiplier)
{
	const double ResolvedMaxHealth = Settings.MaxHealth * PermanentMaxHealthMultiplier;
	if (!IsInGameThread() || bHasVitals || bResolvingDamage || !Settings.IsConfigurationValid() || !IsKnownFaction(InFaction)
		|| PermanentMaxHealthMultiplier < 1.0 || !FMath::IsFinite(ResolvedMaxHealth))
	{
		return false;
	}

	Faction = InFaction;
	BaseMaxHealth = Settings.MaxHealth;
	PermanentMaxHealth = Health = ResolvedMaxHealth;
	InitialBarrier = Barrier = Settings.InitialBarrier;
	BasePhysicalResistance = Settings.PhysicalResistance;
	MagicalResistance = Settings.MagicalResistance;
	bHasVitals = true;
	return true;
}

bool UGirlSaviorDamageReceiverComponent::TrySetPermanentMaxHealthMultiplier(double Multiplier)
{
	const double ResolvedMaxHealth = BaseMaxHealth * Multiplier;
	if (!IsInGameThread() || bResolvingDamage || !IsAlive() || Faction != EGirlSaviorFaction::Hero
		|| Multiplier < 1.0 || !FMath::IsFinite(ResolvedMaxHealth + ExpeditionMaxHealthBonus))
	{
		return false;
	}

	PermanentMaxHealth = ResolvedMaxHealth;
	Health = FMath::Min(Health, GetMaxHealth());
	return true;
}

bool UGirlSaviorDamageReceiverComponent::TryRestoreCheckpointVitals(double SavedHealth, double SavedBarrier, EGirlSaviorFaction ExpectedFaction)
{
	if (!HasVitals() || GetFaction() != ExpectedFaction || !FMath::IsFinite(SavedHealth) || SavedHealth <= 0.0
		|| SavedHealth > GetMaxHealth() || !FMath::IsFinite(SavedBarrier) || SavedBarrier < 0.0 || SavedBarrier > InitialBarrier)
	{
		return false;
	}
	Health = SavedHealth;
	Barrier = SavedBarrier;
	return true;
}

bool UGirlSaviorDamageReceiverComponent::TryRestoreHeroExpeditionVitals(double SavedHealth, double SavedBarrier)
{
	return TryRestoreCheckpointVitals(SavedHealth, SavedBarrier, EGirlSaviorFaction::Hero);
}

bool UGirlSaviorDamageReceiverComponent::TryRestoreEnemyExpeditionVitals(double SavedHealth, double SavedBarrier)
{
	return TryRestoreCheckpointVitals(SavedHealth, SavedBarrier, EGirlSaviorFaction::Enemy);
}

bool UGirlSaviorDamageReceiverComponent::TryRestoreExpeditionHealth(double PreviouslyBoundHealth)
{
	if (!IsInGameThread() || bResolvingDamage || !IsAlive() || Faction != EGirlSaviorFaction::Hero
		|| !FMath::IsFinite(PreviouslyBoundHealth) || PreviouslyBoundHealth <= 0.0)
	{
		return false;
	}

	Health = FMath::Min(PreviouslyBoundHealth, GetMaxHealth());
	return true;
}

bool UGirlSaviorDamageReceiverComponent::TrySetExpeditionVitalsBonuses(double MaxHealthBonus,
	double PhysicalResistanceBonus, bool bGrantAddedHealth)
{
	const double NewMaxHealth = PermanentMaxHealth + MaxHealthBonus;
	if (!IsInGameThread() || bResolvingDamage || !IsAlive() || Faction != EGirlSaviorFaction::Hero
		|| !FMath::IsFinite(NewMaxHealth) || MaxHealthBonus < 0.0
		|| !FMath::IsFinite(PhysicalResistanceBonus) || PhysicalResistanceBonus < 0.0 || PhysicalResistanceBonus > 1.0)
	{
		return false;
	}
	const double CapacityIncrease = FMath::Max(0.0, NewMaxHealth - GetMaxHealth());
	ExpeditionMaxHealthBonus = MaxHealthBonus;
	ExpeditionPhysicalResistanceBonus = PhysicalResistanceBonus;
	Health = FMath::Min(NewMaxHealth, Health + (bGrantAddedHealth ? CapacityIncrease : 0.0));
	return true;
}

void UGirlSaviorDamageReceiverComponent::ClearExpeditionVitalsBonuses()
{
	if (bResolvingDamage)
	{
		bExpeditionVitalsRemovalPending = true;
		return;
	}
	if (ExpeditionMaxHealthBonus != 0.0 || ExpeditionPhysicalResistanceBonus != 0.0)
	{
		ExpeditionMaxHealthBonus = ExpeditionPhysicalResistanceBonus = 0.0;
		Health = FMath::Min(Health, PermanentMaxHealth);
		OnVitalsChanged.Broadcast();
	}
}

double UGirlSaviorDamageReceiverComponent::ComputeResistedDamage(float Physical, float Magical) const
{
	return Physical * (1.0 - GetPhysicalResistance()) + Magical * (1.0 - MagicalResistance);
}

void UGirlSaviorDamageReceiverComponent::SetSupportDamageReduction(const UObject& Owner, double Multiplier, double EndsAt)
{
	DamageReductionOwner = &Owner;
	SupportDamageMultiplier = Multiplier;
	SupportDamageReductionEndsAt = EndsAt;
}

void UGirlSaviorDamageReceiverComponent::ClearSupportDamageReduction(const UObject& Owner)
{
	if (DamageReductionOwner.Get() == &Owner)
	{
		DamageReductionOwner.Reset();
	}
}

bool UGirlSaviorDamageReceiverComponent::InstallSupportBarrier(double Capacity)
{
	return InstallSupportBarrier(Capacity, Capacity);
}

bool UGirlSaviorDamageReceiverComponent::InstallSupportBarrier(double Capacity, double InitialAmount)
{
	if (!IsAlive() || bResolvingDamage || SupportBarrierCap > 0.0 || Capacity <= 0.0
		|| !FMath::IsFinite(Capacity + InitialBarrier))
	{
		return false;
	}
	SupportBarrierCap = Capacity;
	SupportBarrier = FMath::Clamp(InitialAmount, 0.0, Capacity);
	OnBarrierChanged.Broadcast();
	return true;
}

// Recharge the support grant only. Damage may have already spent the baseline pool.
void UGirlSaviorDamageReceiverComponent::RefillSupportBarrier()
{
	RefillSupportBarrier(SupportBarrierCap);
}

bool UGirlSaviorDamageReceiverComponent::RefillSupportBarrier(double NewCapacity)
{
	if (!IsAlive() || bResolvingDamage || SupportBarrierCap <= 0.0 || NewCapacity <= 0.0
		|| !FMath::IsFinite(NewCapacity + InitialBarrier))
	{
		return false;
	}
	if (SupportBarrierCap != NewCapacity || SupportBarrier != NewCapacity)
	{
		SupportBarrierCap = SupportBarrier = NewCapacity;
		OnBarrierChanged.Broadcast();
	}
	return true;
}

// Leave the original barrier exactly as the current fight has worn it down.
void UGirlSaviorDamageReceiverComponent::RemoveSupportBarrier()
{
	if (bResolvingDamage)
	{
		bSupportRemovalPending = true;
		return;
	}
	if (SupportBarrierCap > 0.0)
	{
		SupportBarrier = SupportBarrierCap = 0.0;
		OnBarrierChanged.Broadcast();
	}
}

// Serialized legacy callers supply one physical portion and an explicitly neutral source.
bool UGirlSaviorDamageReceiverComponent::TryApplyDamage(EGirlSaviorDamageKind Kind, float Amount)
{
	if (Kind != EGirlSaviorDamageKind::DirectProjectile)
	{
		return false;
	}

	FGirlSaviorDamageSpec Spec;
	Spec.Physical = Amount;
	Spec.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
	return ResolveDamage(Spec, true).Outcome == EGirlSaviorDamageOutcome::Applied;
}

FGirlSaviorDamageResult UGirlSaviorDamageReceiverComponent::ResolveDamage(const FGirlSaviorDamageSpec& Spec)
{
	return ResolveDamage(Spec, false);
}

// Resolve and publish exactly one immutable result. Synchronous nested calls are rejected.
FGirlSaviorDamageResult UGirlSaviorDamageReceiverComponent::ResolveDamage(const FGirlSaviorDamageSpec& InSpec, bool bLegacyCall)
{
	FGirlSaviorDamageResult Result;
	Result.Spec = InSpec;
	if (!IsInGameThread())
	{
		return Result;
	}

	Result.HealthBefore = Result.HealthAfter = Health;
	Result.BarrierBefore = Result.BarrierAfter = GetBarrier();
	const FGirlSaviorDamageSpec& Spec = Result.Spec;
	const AActor* Owner = GetOwner();
	const bool bDirect = IsDirectHit(Spec.Delivery);
	const double Total = double(Spec.Physical) + Spec.Magical;
	if (bResolvingDamage || !IsValid(Owner) || (bHasVitals && !IsAlive())
		|| (!bDirect && Spec.Delivery != EGirlSaviorDamageDelivery::Area && Spec.Delivery != EGirlSaviorDamageDelivery::FloorHazard
			&& Spec.Delivery != EGirlSaviorDamageDelivery::SupportStrike)
		|| !IsKnownFaction(Spec.SourceFaction)
		|| !FMath::IsFinite(Total) || Total <= 0.0 || Spec.Physical < 0.f || Spec.Magical < 0.f
		|| Spec.Origin.ContainsNaN() || (Spec.bHasContact && (Spec.Contact.ContainsNaN() || Spec.ContactNormal.ContainsNaN()))
		|| Spec.Instigator.Get() == Owner || Spec.Causer.Get() == Owner
		|| (bHasVitals && Faction != EGirlSaviorFaction::Neutral && Faction == Spec.SourceFaction))
	{
		return Result;
	}

	// Teardown from a damage listener may request removal. Finish publishing the committed hit first.
	ON_SCOPE_EXIT
	{
		if (bSupportRemovalPending)
		{
			bSupportRemovalPending = false;
			RemoveSupportBarrier();
		}
		if (bExpeditionVitalsRemovalPending)
		{
			bExpeditionVitalsRemovalPending = false;
			ClearExpeditionVitalsBonuses();
		}
	};
	TGuardValue<bool> ResolvingGuard(bResolvingDamage, true);
	if (DamageAdmission.IsBound())
	{
		const EGirlSaviorDamageOutcome Admission = DamageAdmission.Execute(Spec);
		if (Admission != EGirlSaviorDamageOutcome::Applied)
		{
			if (Admission == EGirlSaviorDamageOutcome::BlockedBySafeArea)
			{
				Result.Outcome = Admission;
				OnDamageResolved.Broadcast(Result);
#if WITH_DEV_AUTOMATION_TESTS
				OnTestDamageResolved.Broadcast(Result);
#endif
			}
			return Result;
		}
	}

	if (bDirect && Faction == EGirlSaviorFaction::Hero)
	{
		const AGirlSaviorCharacter* Hero = Cast<AGirlSaviorCharacter>(Owner);
		const auto* Movement = Hero ? Cast<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement()) : nullptr;
		if (Movement && Movement->IsDashProtected())
		{
			Result.Outcome = EGirlSaviorDamageOutcome::BlockedByDash;
			OnDamageResolved.Broadcast(Result);
#if WITH_DEV_AUTOMATION_TESTS
			OnTestDamageResolved.Broadcast(Result);
#endif
			return Result;
		}
	}

	Result.Outcome = EGirlSaviorDamageOutcome::Applied;
	if (bHasVitals)
	{
		const UWorld* World = GetWorld();
		const double IncomingMultiplier = DamageReductionOwner.IsValid() && World
			&& World->GetTimeSeconds() < SupportDamageReductionEndsAt ? SupportDamageMultiplier : 1.0;
		const double Adjusted = ComputeResistedDamage(Spec.Physical, Spec.Magical) * IncomingMultiplier;
		const double SupportAbsorbed = FMath::Min(SupportBarrier, Adjusted);
		const double Remainder = Adjusted - SupportAbsorbed;
		const double BaselineAbsorbed = FMath::Min(Barrier, Remainder);
		SupportBarrier -= SupportAbsorbed;
		Barrier -= BaselineAbsorbed;
		Health = FMath::Clamp(Health - (Remainder - BaselineAbsorbed), 0.0, GetMaxHealth());
		Result.HealthAfter = Health;
		Result.BarrierAfter = GetBarrier();
		Result.HealthLost = Result.HealthBefore - Health;
		Result.BarrierLost = Result.BarrierBefore - Result.BarrierAfter;
		Result.SupportBarrierLost = SupportAbsorbed;
		Result.bBarrierBroken = Result.BarrierBefore > 0.0 && Result.BarrierAfter == 0.0;
		Result.bKilled = Result.HealthBefore > 0.0 && Health == 0.0;
		if (Result.bKilled)
		{
			LastLethalResult = Result;
			OnDied.Broadcast(Result);
		}
	}
	else
	{
		// Stage 4 fixtures keep the full accepted amount and have no health or death latch.
		AcceptedDamageTotal += Total;
	}

	if ((bLegacyCall || !bHasVitals) && Spec.Delivery == EGirlSaviorDamageDelivery::DirectProjectile)
	{
		const float LegacyAmount = static_cast<float>(FMath::Min(Total, double(TNumericLimits<float>::Max())));
		OnDamageAccepted.Broadcast(EGirlSaviorDamageKind::DirectProjectile, LegacyAmount);
	}
	OnDamageResolved.Broadcast(Result);
#if WITH_DEV_AUTOMATION_TESTS
	OnTestDamageResolved.Broadcast(Result);
#endif
	if (IsValid(Owner))
	{
		OnDamagePresentation.Broadcast(*GetOwner(), Result);
	}
	return Result;
}
