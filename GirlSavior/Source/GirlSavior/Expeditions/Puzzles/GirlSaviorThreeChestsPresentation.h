#pragma once

#include "Components/ActorComponent.h"
#include "GirlSaviorThreeChestsPresentation.generated.h"

class AGirlSaviorCombatEncounter;
class AGirlSaviorLootCache;
class UGirlSaviorThreeChestsSounds;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
struct FGirlSaviorSideChallenge;
namespace GirlSavior::ThreeChests { struct FLayout; }

UCLASS()
class UGirlSaviorThreeChestsPresentation final : public UActorComponent
{
    GENERATED_BODY()

public:
    UGirlSaviorThreeChestsPresentation();
    bool Install(const GirlSavior::ThreeChests::FLayout& Layout, const FGirlSaviorSideChallenge& Challenge,
        AGirlSaviorCombatEncounter& Encounter);
    void Project(uint8 CheckedMask, bool bSolved, bool bLive);
    void FinishRewardSlide();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
    void PoseChoices();
    void PoseReveal();
    void UpdateTickRate();

    TWeakObjectPtr<AGirlSaviorCombatEncounter> BoundEncounter;
    TWeakObjectPtr<AGirlSaviorLootCache> Choices[3];
    TWeakObjectPtr<AGirlSaviorLootCache> Reward;
    TWeakObjectPtr<UProceduralMeshComponent> Boot, Eyes, Pulse;
    TWeakObjectPtr<UMaterialInstanceDynamic> Glow;
    TWeakObjectPtr<UPointLightComponent> NicheLight;
    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorThreeChestsSounds> Sounds;

    FVector RewardHome = FVector::ZeroVector;
    FVector PulseStart = FVector::ZeroVector;
    float JunkSeconds = 0.f;
    float MimicSeconds = 0.f;
    float SolveSeconds = 0.f;
    float PeekSeconds = 0.f;
    float InterruptedPeekDegrees = 0.f;
    bool bAwaitingApproach = true;
    bool bPeeking = false;
    bool bJunk = false;
    bool bMimic = false;
    bool bResolved = false;
    bool bClaimed = false;
};
