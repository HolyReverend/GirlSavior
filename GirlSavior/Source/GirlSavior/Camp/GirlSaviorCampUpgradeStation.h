#pragma once

#include "Camp/GirlSaviorCampInteractable.h"
#include "GirlSaviorCampUpgradeStation.generated.h"

UENUM(BlueprintType)
enum class EGirlSaviorCampProgressionStation : uint8
{
    Campfire,
    Workshop
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorCampUpgradeStation : public AGirlSaviorCampInteractable
{
    GENERATED_BODY()

public:
    EGirlSaviorCampProgressionStation GetStation() const { return Station; }
    virtual void Interact(AGirlSaviorCampPlayerController& Controller) const override;

protected:
    virtual void PostInitializeComponents() override;

    virtual FText GetInteractionName() const override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camp")
    EGirlSaviorCampProgressionStation Station = EGirlSaviorCampProgressionStation::Campfire;
};
