#pragma once

#include "Engine/DataAsset.h"
#include "GirlSaviorThreeChestsSounds.generated.h"

class USoundBase;

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorThreeChestsSounds : public UDataAsset
{
    GENERATED_BODY()

public:
    // Один шлепок при падении сапога обратно в сундук.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Three Chests")
    TObjectPtr<USoundBase> Slap;

    // Писк разоблачённого мимика при подъёме на лапы.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Three Chests")
    TObjectPtr<USoundBase> Squeak;

    // Щелчок замка при нажатии на целую печать.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Three Chests")
    TObjectPtr<USoundBase> Click;
};
