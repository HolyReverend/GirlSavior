#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Save/GirlSaviorCampaignVisits.h"
#include "GirlSaviorHallArt.generated.h"

class UMaterialInstance;
class UProceduralMeshComponent;

/** Local signs and masonry only. The passage owns gate motion, collision and admission. */
UCLASS()
class GIRLSAVIOR_API AGirlSaviorHallArt : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorHallArt();

    /** Set before projecting a Gathering entrance. */
    void SetGatheringDirections(bool bVaultReplay, bool bGuardroomReplay);
    void SetEntranceState(FName MissionId, EGirlSaviorVisitAvailability State, bool bActiveFrame,
        bool bReplay, int32 Progress, int32 Target);

    UPROPERTY(EditDefaultsOnly, Category="Passage")
    TObjectPtr<UMaterialInstance> Surface;

private:
    UPROPERTY(Transient, DuplicateTransient)
    TArray<TObjectPtr<UProceduralMeshComponent>> Parts;

    FName DisplayedMission;
    EGirlSaviorVisitAvailability DisplayedState = EGirlSaviorVisitAvailability::Unavailable;
    FIntPoint DisplayedProgress = FIntPoint::ZeroValue;
    uint8 RequestedDirections = 0;
    uint8 DisplayedFlags = 0;
};
