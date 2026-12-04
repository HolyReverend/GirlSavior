#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GirlSaviorExpeditionPuzzleDefinition.generated.h"

class USoundBase;

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorExpeditionPuzzleDefinition : public UDataAsset
{
    GENERATED_BODY()

public:
    UGirlSaviorExpeditionPuzzleDefinition();

    // Устойчивый идентификатор точки, где герой может прочесть просьбу.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capricious Door")
    FName RequestSourceId = TEXT("CapriciousDoor.Request");

    // Устойчивый идентификатор отмеченной вазы. Действие этой точки открывает дверь.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capricious Door")
    FName VaseSourceId = TEXT("CapriciousDoor.Vase");

    // Просьба двери, которую герой может перечитать у створки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capricious Door", meta = (MultiLine = true))
    FText RequestText;

    // Прямая подсказка о нужном предмете и действии. Доступна вместе с просьбой.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capricious Door", meta = (MultiLine = true))
    FText DirectHint;

    // Короткое покашливание двери после решения. Слышно один раз из прохода.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capricious Door")
    TObjectPtr<USoundBase> SolveSound;

    bool IsValidDefinition(FText& OutError) const;
};
