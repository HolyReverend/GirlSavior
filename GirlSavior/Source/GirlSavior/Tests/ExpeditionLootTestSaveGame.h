#pragma once

#include "Expeditions/Loot/GirlSaviorExpeditionLootTypes.h"
#include "GameFramework/SaveGame.h"
#include "ExpeditionLootTestSaveGame.generated.h"

UCLASS()
class UGirlSaviorExpeditionLootTestSaveGame : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY()
    FGirlSaviorRunLootSnapshot Loot;
};
