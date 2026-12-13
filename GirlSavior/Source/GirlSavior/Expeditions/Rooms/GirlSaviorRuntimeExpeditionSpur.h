#pragma once

#include "CoreMinimal.h"
#include "GirlSaviorRuntimeExpeditionSpur.generated.h"

USTRUCT()
struct FGirlSaviorRuntimeExpeditionSpur
{
    GENERATED_BODY()

    UPROPERTY()
    FName HostRoomId;
    UPROPERTY()
    TArray<FName> RoomIds;

    bool operator==(const FGirlSaviorRuntimeExpeditionSpur&) const = default;
};
