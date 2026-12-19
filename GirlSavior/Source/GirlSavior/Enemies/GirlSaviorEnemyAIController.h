#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "GirlSaviorEnemyAIController.generated.h"

class AGirlSaviorCombatEncounter;
class AGirlSaviorCharacter;
class AGirlSaviorEnemyCharacter;
class AGirlSaviorSafeArea;

UCLASS()
class GIRLSAVIOR_API AGirlSaviorEnemyAIController : public AAIController
{
    GENERATED_BODY()

public:
    AGirlSaviorEnemyAIController();

    void ActivateForEncounter(AGirlSaviorCombatEncounter& Encounter);
    void PauseApproach();
    void StopForEncounter();
    void OnCampfireBoundaryChanged();
    bool IsFollowingCampfireEgress() const { return FollowingEgressBoundary.IsValid(); }

protected:
    virtual void Tick(float DeltaTime) override;
    virtual void OnUnPossess() override;

private:
    bool IsPathAdmissible(const AGirlSaviorEnemyCharacter& Body, const FNavPathSharedPtr& Path,
        int32 FirstPoint, const AGirlSaviorSafeArea* EgressBoundary = nullptr) const;
    void PositionSummoner(const AGirlSaviorEnemyCharacter& Body, const AGirlSaviorCharacter& Hero);
    bool FindThreatPosition(const AGirlSaviorEnemyCharacter& Body, const AGirlSaviorCharacter& Hero,
        FVector& OutGoal, bool& bOutCanThreaten) const;
    bool UpdateCampfireEgress(const AGirlSaviorEnemyCharacter& Body, const AGirlSaviorSafeArea& Boundary, double Now);
    bool TryStartCampfireEgress(const AGirlSaviorEnemyCharacter& Body, const AGirlSaviorSafeArea& Boundary);
    void UpdateStonebreakerHomeReturn(const AGirlSaviorEnemyCharacter& Body, double Now);
    bool TryStartStonebreakerMove(const AGirlSaviorEnemyCharacter& Body, const FAIMoveRequest& Request);

    TWeakObjectPtr<AGirlSaviorCombatEncounter> OwningEncounter;
    TWeakObjectPtr<const AGirlSaviorSafeArea> FollowingEgressBoundary;
    FVector LastRequestedGoal = FVector::ZeroVector;
    FVector LastTargetPosition = FVector::ZeroVector;
    double NextQueryTime = 0.0;
    bool bFollowingPosition = false;
    bool bFollowingThreatPosition = false;
    bool bReturningHome = false;
};
