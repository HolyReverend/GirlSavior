#pragma once

#include "CoreMinimal.h"

class UGirlSaviorWeaponProfileSubsystem;
class AGirlSaviorExpeditionRoute;
class AGirlSaviorRoomConnectionLayout;
struct FGirlSaviorExpeditionLaunch;
struct FGirlSaviorExpeditionLayoutRecord;
enum class EGirlSaviorGeneratedLaunchFault : uint8;

namespace GirlSavior::ExpeditionAssembly
{
bool TryPrepareGeneratedExpeditionLaunch(const UGirlSaviorWeaponProfileSubsystem& Profile, FGuid CampaignId,
    int32 Seed, FGuid ReplayRunId, EGirlSaviorGeneratedLaunchFault Fault, FGirlSaviorExpeditionLaunch& Launch, FText& OutError);
bool IsGeneratedExpeditionShell(const UWorld& World);
bool TryCaptureGeneratedLayoutSources(const AGirlSaviorExpeditionRoute& Route, const AGirlSaviorRoomConnectionLayout& Manifest,
    FGirlSaviorExpeditionLayoutRecord& Record, FString& OutReason);
}
