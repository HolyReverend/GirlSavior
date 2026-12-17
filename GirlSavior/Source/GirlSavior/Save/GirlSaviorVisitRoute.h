#pragma once

#include "CoreMinimal.h"

struct FGirlSaviorExpeditionCheckpoint;
struct FGirlSaviorCampaignState;
class UGirlSaviorCampDefinition;

namespace GirlSavior::Visits
{
bool ValidateVisitAdmission(const UGirlSaviorCampDefinition& Camp, const FGirlSaviorCampaignState& State,
    const FGirlSaviorExpeditionCheckpoint& Point, FText& Error);
// Hash the frozen local layout and its resolved award bindings. Empty for a legacy route.
FString RouteDigest(const FGirlSaviorExpeditionCheckpoint& Point);

// Verify the directional arrival marker at the original early gateway.
bool IsEarlyGateway(const FGirlSaviorExpeditionCheckpoint& Point);

// Frame maps local route coordinates to world coordinates using a translation and a quarter-turn yaw.
bool TransformCheckpointFrame(FGirlSaviorExpeditionCheckpoint& InOut, const FTransform& Frame, bool bToLocal);
}
