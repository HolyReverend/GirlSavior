#pragma once

#include "Encounters/GirlSaviorCombatRoom.h"
#include "GirlSaviorRoomConnectionFixtureGate.generated.h"

UCLASS()
class GIRLSAVIOR_API AGirlSaviorRoomConnectionFixtureGate : public AGirlSaviorCombatDoor
{
    GENERATED_BODY()

public:
    AGirlSaviorRoomConnectionFixtureGate();
    virtual void SetOpen(bool bNewOpen) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fixture Gate")
    TObjectPtr<UStaticMeshComponent> ClosedMarker;

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    virtual void EnableInput(APlayerController* PlayerController) override;

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void ToggleFixtureGate();
    bool IsDoorwayOccupied() const;
#endif
};
