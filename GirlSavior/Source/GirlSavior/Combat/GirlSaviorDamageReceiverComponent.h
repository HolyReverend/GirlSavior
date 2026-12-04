#pragma once

#include "CoreMinimal.h"
#include "Combat/GirlSaviorDamageTypes.h"
#include "Components/ActorComponent.h"
#include "GirlSaviorDamageReceiverComponent.generated.h"

struct FGirlSaviorVitals;
class UGirlSaviorVitalsSettings;

UENUM(BlueprintType)
enum class EGirlSaviorDamageKind : uint8
{
	DirectProjectile
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGirlSaviorAcceptedDamage, EGirlSaviorDamageKind, Kind, float, Amount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGirlSaviorDamageResolved, const FGirlSaviorDamageResult&, Result);
DECLARE_MULTICAST_DELEGATE_OneParam(FGirlSaviorDamageDeath, const FGirlSaviorDamageResult&);
DECLARE_MULTICAST_DELEGATE(FGirlSaviorBarrierChanged);
DECLARE_MULTICAST_DELEGATE_TwoParams(FGirlSaviorDamagePresentation, AActor&, const FGirlSaviorDamageResult&);
DECLARE_DELEGATE_RetVal_OneParam(EGirlSaviorDamageOutcome, FGirlSaviorDamageAdmission, const FGirlSaviorDamageSpec&);
#if WITH_DEV_AUTOMATION_TESTS
DECLARE_MULTICAST_DELEGATE_OneParam(FGirlSaviorTestDamageResolved, const FGirlSaviorDamageResult&);
#endif

UCLASS(ClassGroup = (Prototype), meta = (BlueprintSpawnableComponent))
class GIRLSAVIOR_API UGirlSaviorDamageReceiverComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGirlSaviorDamageReceiverComponent();

	// Keep the serialized Stage 4 Blueprint entry point and forward it to the resolver.
	UFUNCTION(BlueprintCallable, Category = "Prototype|Damage")
	bool TryApplyDamage(EGirlSaviorDamageKind Kind, float Amount);

	bool InitializeVitals(const UGirlSaviorVitalsSettings* Settings, EGirlSaviorFaction InFaction,
		double PermanentMaxHealthMultiplier = 1.0);
	bool InitializeVitals(const FGirlSaviorVitals& Settings, EGirlSaviorFaction InFaction,
		double PermanentMaxHealthMultiplier = 1.0);
	bool TrySetPermanentMaxHealthMultiplier(double Multiplier);
	bool TryRestoreExpeditionHealth(double PreviouslyBoundHealth);
	bool TryRestoreHeroExpeditionVitals(double SavedHealth, double SavedBarrier);
	bool TryRestoreEnemyExpeditionVitals(double SavedHealth, double SavedBarrier);
	double GetBaseBarrier() const { return Barrier; }
	FGirlSaviorDamageResult ResolveDamage(const FGirlSaviorDamageSpec& Spec);

	UFUNCTION(BlueprintPure, Category = "Prototype|Damage")
	bool HasVitals() const { return bHasVitals; }

	UFUNCTION(BlueprintPure, Category = "Prototype|Damage")
	bool IsAlive() const { return bHasVitals && Health > 0.0; }

	UFUNCTION(BlueprintPure, Category = "Prototype|Damage")
	EGirlSaviorFaction GetFaction() const { return Faction; }

	UFUNCTION(BlueprintPure, Category = "Prototype|Damage")
	double GetMaxHealth() const { return PermanentMaxHealth + ExpeditionMaxHealthBonus; }
	double GetBaseMaxHealth() const { return BaseMaxHealth; }
	double GetPermanentMaxHealth() const { return PermanentMaxHealth; }
	double GetBasePhysicalResistance() const { return BasePhysicalResistance; }
	double GetPhysicalResistance() const { return FMath::Min(1.0, BasePhysicalResistance + ExpeditionPhysicalResistanceBonus); }
	double GetMagicalResistance() const { return MagicalResistance; }
	// The encounter publishes the changed vitals after confirmation, when the acquired card is visible.
	bool TrySetExpeditionVitalsBonuses(double MaxHealthBonus, double PhysicalResistanceBonus, bool bGrantAddedHealth);
	void ClearExpeditionVitalsBonuses();
	FSimpleMulticastDelegate OnVitalsChanged;

	UFUNCTION(BlueprintPure, Category = "Prototype|Damage")
	double GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Prototype|Damage")
	double GetBarrier() const { return Barrier + SupportBarrier; }

	UFUNCTION(BlueprintPure, Category = "Prototype|Damage")
	double GetInitialBarrier() const { return InitialBarrier; }
	double GetMaxBarrier() const { return InitialBarrier + SupportBarrierCap; }
	bool InstallSupportBarrier(double Capacity);
	bool InstallSupportBarrier(double Capacity, double InitialAmount);
	double GetSupportBarrier() const { return SupportBarrier; }
	double GetSupportBarrierCapacity() const { return SupportBarrierCap; }
	double ComputeResistedDamage(float Physical, float Magical) const;
	void SetSupportDamageReduction(const UObject& Owner, double Multiplier, double EndsAt);
	void ClearSupportDamageReduction(const UObject& Owner);
	void RefillSupportBarrier();
	bool RefillSupportBarrier(double NewCapacity);
	void RemoveSupportBarrier();
	FGirlSaviorBarrierChanged OnBarrierChanged;

	const FGirlSaviorDamageResult& GetLastLethalResult() const { return LastLethalResult; }

	// Custom run/boundary validation. Applied admits a hit, Rejected suppresses any presentation.
	FGirlSaviorDamageAdmission DamageAdmission;

	// Structural listeners receive committed death before presentation. Defer actor teardown.
	FGirlSaviorDamageDeath OnDied;
	FGirlSaviorDamagePresentation OnDamagePresentation;

	UPROPERTY(BlueprintAssignable, Category = "Prototype|Damage")
	FGirlSaviorDamageResolved OnDamageResolved;
#if WITH_DEV_AUTOMATION_TESTS
	FGirlSaviorTestDamageResolved OnTestDamageResolved;
#endif

	UPROPERTY(BlueprintAssignable, Category = "Prototype|Damage")
	FGirlSaviorAcceptedDamage OnDamageAccepted;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Prototype|Damage")
	double AcceptedDamageTotal = 0.0;

private:
	FGirlSaviorDamageResult ResolveDamage(const FGirlSaviorDamageSpec& Spec, bool bLegacyCall);

	UPROPERTY(Transient)
	FGirlSaviorDamageResult LastLethalResult;

	EGirlSaviorFaction Faction = EGirlSaviorFaction::Neutral;
	bool TryRestoreCheckpointVitals(double SavedHealth, double SavedBarrier, EGirlSaviorFaction ExpectedFaction);
	double BaseMaxHealth = 0.0;
	double PermanentMaxHealth = 0.0;
	double Health = 0.0;
	double Barrier = 0.0;
	double InitialBarrier = 0.0;
	double SupportBarrier = 0.0;
	double SupportBarrierCap = 0.0;
	TWeakObjectPtr<const UObject> DamageReductionOwner;
	double SupportDamageMultiplier = 1.0;
	double SupportDamageReductionEndsAt = 0.0;
	double BasePhysicalResistance = 0.0;
	double MagicalResistance = 0.0;
	double ExpeditionMaxHealthBonus = 0.0;
	double ExpeditionPhysicalResistanceBonus = 0.0;
	bool bHasVitals = false;
	bool bResolvingDamage = false;
	bool bSupportRemovalPending = false;
	bool bExpeditionVitalsRemovalPending = false;
};
