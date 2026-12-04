#pragma once

#include "CoreMinimal.h"

class AGirlSaviorExpeditionRoute;
class AGirlSaviorRoomConnectionLayout;
class UGirlSaviorExpeditionDefinition;
struct FGirlSaviorCampaignState;
struct FGirlSaviorExpeditionCheckpoint;
struct FGirlSaviorExpeditionLaunch;
struct FGirlSaviorExpeditionLayoutRecord;
struct FGirlSaviorExpeditionLaunchBudget;
enum class EGirlSaviorGeneratedLaunchFault : uint8;

namespace GirlSavior::ExpeditionAssembly
{
bool TryPrepareGeneratedExpeditionLaunch(const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed,
    FGuid ReplayRunId, EGirlSaviorGeneratedLaunchFault Fault, FGirlSaviorExpeditionLaunch& Launch, FText& OutError,
    bool bUsePuzzleCatalog = false, bool bRaisePuzzleBudget = false);
bool TryRecordFixedPuzzleWitness(const UGirlSaviorExpeditionDefinition& Definition, const FGirlSaviorExpeditionLaunchBudget& Budget,
    FGirlSaviorExpeditionLaunch& Launch, FText& OutError);
bool IsGeneratedExpeditionShell(const UWorld& World);
bool TryCaptureGeneratedLayoutSources(const AGirlSaviorExpeditionRoute& Route, const AGirlSaviorRoomConnectionLayout& Manifest,
    FGirlSaviorExpeditionLayoutRecord& Record, FString& OutReason);
bool TryCaptureGeneratedCheckpointLayout(const FGirlSaviorExpeditionLaunch& Launch,
    FGirlSaviorExpeditionCheckpoint& Checkpoint, FString& OutReason);
bool TryPrepareGeneratedCheckpointLaunch(const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    FGirlSaviorExpeditionLaunch& Launch, FText& OutError);
}
