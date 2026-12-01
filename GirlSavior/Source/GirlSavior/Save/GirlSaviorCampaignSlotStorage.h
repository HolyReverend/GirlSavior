#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::CampaignStorage
{
inline constexpr int32 MaxCampaignPayloadBytes = 16 * 1024 * 1024;
inline constexpr int32 CampaignHeaderBytes = 40;
inline constexpr int32 MaxCampaignSlotBytes = MaxCampaignPayloadBytes + CampaignHeaderBytes;
}

enum class EGirlSaviorSlotReadStatus : uint8
{
	Missing,
	Present,
	Unavailable
};

struct FGirlSaviorSlotRead
{
	EGirlSaviorSlotReadStatus Status = EGirlSaviorSlotReadStatus::Missing;
	TArray<uint8> Bytes;
};

class IGirlSaviorCampaignSlotStorage
{
public:
	virtual ~IGirlSaviorCampaignSlotStorage() = default;
	virtual FGirlSaviorSlotRead Read(const FString& SlotName) = 0;
	virtual bool Write(const FString& SlotName, const TArray<uint8>& Bytes) = 0;
#if !UE_BUILD_SHIPPING
	virtual bool DeleteForReset(const FString& SlotName) { return false; }
	virtual bool DeleteHistoryForReset(const FString& Prefix) { return false; }
#endif
};

TUniquePtr<IGirlSaviorCampaignSlotStorage> MakeGirlSaviorMemoryCampaignSlotStorage();
TUniquePtr<IGirlSaviorCampaignSlotStorage> MakeGirlSaviorLocalCampaignSlotStorage(
	const FString& CampaignPrefix, FText& OutError, const FString& LegacyPrefix = FString());
