#pragma once

#include "CoreMinimal.h"

struct FGirlSaviorExpeditionCheckpoint;
struct FGirlSaviorCampaignState;
struct FGirlSaviorCampaignVisits;
class UGirlSaviorCampDefinition;

namespace GirlSavior::Visits
{
bool ValidateVisitAdmission(const UGirlSaviorCampDefinition& Camp, const FGirlSaviorCampaignState& State,
    const FGirlSaviorExpeditionCheckpoint& Point, FText& Error);
// Hash the frozen local layout and its resolved award bindings. Empty for a legacy route.
FString RouteDigest(const FGirlSaviorExpeditionCheckpoint& Point);
// Reproduce the original signature when an existing visit predates the Boulder state field.
FString VisitRouteDigest(const FGirlSaviorExpeditionCheckpoint& Point, const FGirlSaviorCampaignVisits& Book);
bool MatchesRouteDigest(const FGirlSaviorExpeditionCheckpoint& Point, const FString& Expected);
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
FString PreBoulderRouteDigestForTest(const FGirlSaviorExpeditionCheckpoint& Point);
#endif

// Verify the directional arrival marker at the original early gateway.
bool IsEarlyGateway(const FGirlSaviorExpeditionCheckpoint& Point);

// Frame maps local route coordinates to world coordinates using a translation and a quarter-turn yaw.
bool TransformCheckpointFrame(FGirlSaviorExpeditionCheckpoint& InOut, const FTransform& Frame, bool bToLocal);
}
