#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GirlSaviorRoomConnectionStandard.generated.h"

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorRoomConnectionStandard : public UDataAsset
{
    GENERATED_BODY()

public:
    // Постоянный идентификатор формата, по которому проверяется совместимость проёмов.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room Connection")
    FName FormatId = TEXT("Connections.Standard");

    // Шаг сетки. Положение центра комнаты и порога должно совпадать с этой сеткой.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room Connection", meta = (Units = "cm", ClampMin = "1"))
    double GridStepCm = 200.0;

    // Минимальная свободная ширина прохода с открытой вставкой.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room Connection", meta = (Units = "cm", ClampMin = "1"))
    double ClearWidthCm = 340.0;

    // Минимальная свободная высота от пола до перемычки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room Connection", meta = (Units = "cm", ClampMin = "1"))
    double ClearHeightCm = 300.0;

    // Глубина площадки без препятствий на каждой стороне порога.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room Connection", meta = (Units = "cm", ClampMin = "1"))
    double LandingDepthCm = 400.0;

    // Глубина, отведённая под детали вставки от порога в каждую комнату.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Insert Reserve", meta = (Units = "cm", ClampMin = "0"))
    double InsertDepthPerSideCm = 60.0;

    // Допустимое выступание креплений вставки в сторону за каждый косяк.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Insert Reserve", meta = (Units = "cm", ClampMin = "0"))
    double InsertJambReserveCm = 30.0;

    // Допустимое выступание деталей вставки над свободной высотой проёма.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Insert Reserve", meta = (Units = "cm", ClampMin = "0"))
    double InsertLintelReserveCm = 30.0;

    bool IsConfigurationValid() const;
};
