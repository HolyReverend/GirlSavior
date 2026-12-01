#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GirlSaviorTorchSettings.generated.h"

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorTorchSettings : public UDataAsset
{
    GENERATED_BODY()

public:
    // Световой поток Факела в люменах. Большее значение делает освещённые поверхности ярче.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch", meta = (ClampMin = "0.01", Units = "lm"))
    float IntensityLumens = 3600.f;

    // Радиус отсечения света базового Факела в сантиметрах.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch", meta = (ClampMin = "0.01", Units = "cm"))
    float BaseRadiusCm = 950.f;

    // Радиус отсечения света усиленного Факела в сантиметрах. Должен быть больше базового.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch", meta = (ClampMin = "0.01", Units = "cm"))
    float ExtendedRadiusCm = 1250.f;

    // Линейный цвет света. Используется в обоих вариантах Факела.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch")
    FLinearColor LightColor = FLinearColor(1.f, 0.72f, 0.43f);

    // Положение источника относительно корня героя в сантиметрах. Z задаёт высоту над корнем.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch", meta = (Units = "cm"))
    FVector LocalOffsetCm = FVector(0, 0, 110);

    // Радиус самого источника в сантиметрах. Больший источник даёт более мягкие края теней.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch", meta = (ClampMin = "0", Units = "cm"))
    float SourceRadiusCm = 22.f;

    bool IsValidForUse() const
    {
        return FMath::IsFinite(IntensityLumens) && IntensityLumens > 0.f
            && FMath::IsFinite(BaseRadiusCm) && BaseRadiusCm > 0.f
            && FMath::IsFinite(ExtendedRadiusCm) && ExtendedRadiusCm > BaseRadiusCm
            && FMath::IsFinite(LightColor.R) && FMath::IsFinite(LightColor.G)
            && FMath::IsFinite(LightColor.B) && FMath::IsFinite(LightColor.A)
            && !LocalOffsetCm.ContainsNaN()
            && FMath::IsFinite(SourceRadiusCm) && SourceRadiusCm >= 0.f;
    }
};
