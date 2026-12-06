#pragma once

#include "CoreMinimal.h"

struct FGirlSaviorCampaignState;
struct FGirlSaviorExpeditionSpec;

enum class EGirlSaviorExpeditionCampaignAccess : uint8
{
    Available,
    RegionLocked,
    RequiresTableTwo,
    ReconnaissanceCompleted
};

namespace GirlSavior::ExpeditionAccess
{
EGirlSaviorExpeditionCampaignAccess GetExpeditionCampaignAccess(const FGirlSaviorExpeditionSpec& Mission,
    const FGirlSaviorCampaignState& CampaignState);
FText GetAccessMessage(EGirlSaviorExpeditionCampaignAccess Access);
bool ValidateExpeditionCampaignAccess(const FGirlSaviorExpeditionSpec& Mission,
    const FGirlSaviorCampaignState& CampaignState, FText& OutError);
}
