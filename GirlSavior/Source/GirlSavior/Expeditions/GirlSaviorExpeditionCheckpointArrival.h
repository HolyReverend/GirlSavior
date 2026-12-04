#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::ExpeditionCheckpoint
{
bool CrossesEntryThreshold(const FVector& Previous, const FVector& Current,
    const FVector& Threshold, const FVector& Inward, double HalfWidthCm);
}
