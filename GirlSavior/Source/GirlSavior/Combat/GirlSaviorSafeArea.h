#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorSafeArea.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
class AGirlSaviorPlayerController;
class APawn;

UCLASS()
class GIRLSAVIOR_API AGirlSaviorSafeArea : public AActor
{
	GENERATED_BODY()

public:
	AGirlSaviorSafeArea();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Prototype|SafeArea")
	TObjectPtr<UBoxComponent> SafeVolume;

	// Постоянные убежища активны при старте. Зона малого костра включается при розжиге.
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Safe Area")
	bool bStartsActive = true;

	bool IsProtectionActive() const { return ProtectionActive.Get(bStartsActive); }
	void SetProtectionActive(bool bActive);
	void ConfigureForCombat();

	bool IntersectsSegment(const FVector& Start, const FVector& End, float Radius = 0.f) const;
	bool IntersectsCapsule(const AActor& Actor) const;
	bool IntersectsCapsuleAt(const FVector& Center, float Radius, float HalfHeight) const;
	bool IntersectsCapsuleSweep(const FVector& Start, const FVector& End, float Radius, float HalfHeight) const;

	void RegisterPawn(AActor* OtherActor);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void RefreshCombatCollision();
	void ReleaseControllerTokens();
	bool HasPawnContact(const APawn& Pawn) const;
	bool IntersectsExpandedBox(const FVector& Start, const FVector& End, const FVector& LocalExpansion) const;
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex);

	TSet<TWeakObjectPtr<AGirlSaviorPlayerController>> RegisteredControllers;
	TOptional<bool> ProtectionActive;
	bool bUseCombatCollision = false;
};
