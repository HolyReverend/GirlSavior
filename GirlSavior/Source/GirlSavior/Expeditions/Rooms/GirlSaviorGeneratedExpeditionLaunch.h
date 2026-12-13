#pragma once

#include "CoreMinimal.h"

class AGirlSaviorExpeditionRoute;
class AGirlSaviorRoomConnectionLayout;
class UGirlSaviorExpeditionAssemblyCatalog;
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
bool IsSupportedGeneratedCatalogPath(const FGirlSaviorExpeditionSpec& Spec, const FSoftObjectPath& Path);
FName GetGeneratedExpeditionObjectiveId(const FGirlSaviorExpeditionSpec& Spec);
bool TryPrepareRuntimeTableDeparture(const TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog>& Catalog,
    const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed, FGirlSaviorExpeditionLaunch& Launch, FText& OutError
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    , EGirlSaviorGeneratedLaunchFault Fault = static_cast<EGirlSaviorGeneratedLaunchFault>(0)
#endif
);
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
bool TryPrepareGeneratedExpeditionLaunch(const TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog>& Catalog,
    const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed, FGirlSaviorExpeditionLaunch& Launch, FText& OutError);
bool TryPrepareCompactRuntimeExpeditionLaunchForTests(const TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog>& Catalog,
    const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed, EGirlSaviorGeneratedLaunchFault Fault,
    FGirlSaviorExpeditionLaunch& Launch, FText& OutError);
bool TryPrepareGeneratedExpeditionLaunch(const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed,
    FGuid ReplayRunId, EGirlSaviorGeneratedLaunchFault Fault, FGirlSaviorExpeditionLaunch& Launch, FText& OutError,
    bool bUsePuzzleCatalog = false, bool bRaisePuzzleBudget = false, FName SmallRoomComparisonShapeId = NAME_None);
#endif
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
