#pragma once

#include "CoreMinimal.h"
#include "GirlSaviorWeaponLoadout.generated.h"

namespace GirlSavior::Weapons
{
    GIRLSAVIOR_API const FName& GetStarterWeaponId();
}

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorWeaponLoadout
{
    GENERATED_BODY()

    static constexpr int32 SlotCount = 3;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons")
    FName Slot1 = GirlSavior::Weapons::GetStarterWeaponId();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons")
    FName Slot2;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons")
    FName Slot3;

    bool operator==(const FGirlSaviorWeaponLoadout&) const = default;
};
