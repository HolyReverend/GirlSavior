#pragma once

#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSlotStorage.h"

namespace GirlSavior::CampaignStorage
{
enum class EBankStatus : uint8
{
    Missing,
    Valid,
    Damaged,
    FutureSchema,
    Unavailable
};

struct FBank
{
    EBankStatus Status = EBankStatus::Missing;
    FGuid CampaignId;
    int64 Generation = 0;
    FGirlSaviorCampaignState State;
    TArray<uint8> Bytes;
};

bool EncodeCampaignBank(FBank& Bank);
bool IsValidExpeditionSettlementRequest(const FGirlSaviorExpeditionSettlementRequest& Request);
FBank DecodeCampaignBank(FGirlSaviorSlotRead Slot);
FBank DecodeLegacyBank(FGirlSaviorSlotRead Slot);
}
