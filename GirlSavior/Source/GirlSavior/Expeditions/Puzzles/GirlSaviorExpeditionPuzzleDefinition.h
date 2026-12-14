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

    // Просьба у створки, если в зале выбрано кольцо следов.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capricious Door", meta = (MultiLine = true))
    FText StatueRequest;

    // Объясняет маршрут вокруг бюста при повторном чтении просьбы.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capricious Door", meta = (MultiLine = true))
    FText StatueHint;

    // Однократный звук открытия прохода — покашливание двери или вздох ключа.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle")
    TObjectPtr<USoundBase> SolveSound;

    // Включает погоню за ключом вместо просьбы двери.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Runaway Key")
    bool bRunawayKey = false;

    // Радиус старта погони от центра подставки в сантиметрах.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Runaway Key", meta = (Units = "cm"))
    float StartRadiusCm = 280.f;

    // Расстояние от героя для перехвата в углу и при завершении рывка.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Runaway Key", meta = (Units = "cm"))
    float StopRadiusCm = 105.f;

    // Короткий всхлип при остановке ключа. Не повторяется во время ожидания.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Runaway Key")
    TObjectPtr<USoundBase> RestSound;

    FName GetPrimarySourceId() const { return bRunawayKey ? FName(TEXT("RunawayKey.Lock")) : RequestSourceId; }
    FName GetSecondarySourceId() const { return bRunawayKey ? FName(TEXT("RunawayKey.Catch")) : VaseSourceId; }

    bool IsValidDefinition(FText& OutError) const;
};
