#pragma once

#include "CoreMinimal.h"

class UGirlSaviorCampDefinition;
struct FGirlSaviorCampaignState;

namespace GirlSavior::CampPaths
{
    // In screen order, left room first. A suspended visit owns the threshold until resolved.
    GIRLSAVIOR_API TArray<FName> Missions(const UGirlSaviorCampDefinition& Camp, const FGirlSaviorCampaignState* State);
}
