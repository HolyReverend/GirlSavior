#pragma once

#include "CoreMinimal.h"
#include "GirlSaviorProgressionItems.generated.h"

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorMaterialAward
{
    GENERATED_BODY()

    // Ключ материала в таблице вылазки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
    FName MaterialId;

    // Количество единиц, которое выдаёт этот источник.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "1"))
    int32 Count = 0;

    bool operator==(const FGirlSaviorMaterialAward&) const = default;
};

UENUM()
enum class EGirlSaviorRunFindKind : uint8
{
    Weapon,
    RegionMap
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorRunFind
{
    GENERATED_BODY()

    UPROPERTY()
    FGuid FindInstanceId;

    UPROPERTY()
    EGirlSaviorRunFindKind FindKind = EGirlSaviorRunFindKind::Weapon;

    UPROPERTY()
    FName DefinitionId;

    UPROPERTY()
    FName SourceId;

    bool operator==(const FGirlSaviorRunFind&) const = default;
};
