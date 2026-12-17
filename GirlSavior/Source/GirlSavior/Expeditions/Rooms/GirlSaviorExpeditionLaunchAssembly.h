#pragma once

#include "CoreMinimal.h"

class AGirlSaviorExpeditionRoute;
class AGirlSaviorRoomConnectionLayout;
class UGirlSaviorExpeditionCatalog;
class UGirlSaviorExpeditionDefinition;
struct FGirlSaviorCampaignState;
struct FGirlSaviorExpeditionCheckpoint;
struct FGirlSaviorExpeditionLaunch;
struct FGirlSaviorExpeditionLayoutRecord;
struct FGirlSaviorExpeditionLaunchBudget;
struct FGirlSaviorExpeditionSpec;
enum class EGirlSaviorGeneratedLaunchFault : uint8;

namespace GirlSavior::ExpeditionAssembly
{
struct FExpeditionPlanningJob;
struct FExpeditionPlanningPoll
{
    TSharedPtr<FExpeditionPlanningJob> Job;
    bool bPending = false;
};
bool IsSupportedGeneratedCatalogPath(const FGirlSaviorExpeditionSpec& Spec, const FSoftObjectPath& Path);
FName GetGeneratedExpeditionObjectiveId(const FGirlSaviorExpeditionSpec& Spec);
bool TryPrepareGeneratedExpeditionLaunch(const UGirlSaviorExpeditionCatalog* Table,
    const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed, FGirlSaviorExpeditionLaunch& Launch, FText& OutError
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    , EGirlSaviorGeneratedLaunchFault Fault = static_cast<EGirlSaviorGeneratedLaunchFault>(0)
#endif
    , FExpeditionPlanningPoll* Poll = nullptr
);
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
