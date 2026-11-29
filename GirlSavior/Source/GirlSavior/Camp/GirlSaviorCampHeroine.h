#pragma once

#include "Camp/GirlSaviorCampInteractable.h"
#include "GirlSaviorCampHeroine.generated.h"

class UGirlSaviorHeroineDefinition;

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorCampHeroine : public AGirlSaviorCampInteractable
{
    GENERATED_BODY()

public:
    virtual void BeginPlay() override;
    virtual bool IsInteractionEnabled() const override;
    FName GetHeroineId() const;
    void RefreshAvailability(const TSet<FName>& RescuedHeroineIds);
    virtual void Interact(AGirlSaviorCampPlayerController& Controller) const override;

private:
    bool bRescued = false;

protected:
    virtual FText GetInteractionName() const override;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Camp")
    TObjectPtr<UGirlSaviorHeroineDefinition> HeroineDefinition;
};
