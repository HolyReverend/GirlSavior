#pragma once

#include "CoreMinimal.h"
#include "GirlSaviorChestStyle.generated.h"

// These numbers also select the painted sign in AbyssChest.ush.
UENUM(BlueprintType)
enum class EGirlSaviorChestStyle : uint8
{
    Supply = 0,
    Expedition = 1,
    Final = 2,
    Sealed = 3,
    Puzzle = 4,
    TrapTrial = 5
};
