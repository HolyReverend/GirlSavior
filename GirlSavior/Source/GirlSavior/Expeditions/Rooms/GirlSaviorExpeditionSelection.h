#pragma once

#include "Expeditions/Rooms/GirlSaviorExpeditionSelectionTypes.h"
#include "Math/RandomStream.h"

struct FGirlSaviorExpeditionAssemblyVariant;
struct FGirlSaviorCampaignState;
struct FGirlSaviorExperienceRules;

namespace GirlSavior::ExpeditionSelection
{
GIRLSAVIOR_API bool TryCaptureExpeditionProgress(const FGirlSaviorCampaignState& VerifiedCampaignState,
    const FGirlSaviorExperienceRules& Rules, FGirlSaviorExpeditionProgressInputs& OutProgress);
GIRLSAVIOR_API FGirlSaviorExpeditionLaunchBudget ResolveExpeditionLaunchBudget(EGirlSaviorExpeditionSelectionProfile Profile,
    const FGirlSaviorExpeditionProgressInputs& Progress);
GIRLSAVIOR_API FGirlSaviorExpeditionLaunchBudget ResolveExpeditionLaunchBudget(const FGirlSaviorExpeditionTypeSnapshot& TypeSnapshot,
    const FGirlSaviorExpeditionProgressInputs& Progress);

GIRLSAVIOR_API FRandomStream MakeExpeditionSelectionStream(int32 Seed, EGirlSaviorExpeditionRandomPurpose Purpose,
    uint32 AttemptOrdinal = 0);
bool IsRoomVariantEligible(const FGirlSaviorExpeditionAssemblyVariant& Variant, const FGirlSaviorExpeditionRoomSlot& Slot);
GIRLSAVIOR_API FGirlSaviorExpeditionContentCounts GetExpeditionContentCost(const FGirlSaviorExpeditionAssemblyVariant& Variant);
GIRLSAVIOR_API TArray<int32> CollectEligibleExpeditionRoomVariants(TConstArrayView<FGirlSaviorExpeditionAssemblyVariant> Variants,
    const FGirlSaviorExpeditionRoomSlot& Slot);
GIRLSAVIOR_API TArray<FGirlSaviorExpeditionRoomTypeWeight> ResolveExpeditionRoomTypeWeights(
    const FGirlSaviorExpeditionLaunchBudget& Budget, const TSet<EGirlSaviorExpeditionRoomContentType>& EligibleTypes);

GIRLSAVIOR_API int32 ResolveExpeditionContentTier(const FGirlSaviorExpeditionLaunchBudget& Budget, bool bRiskBranch);
GIRLSAVIOR_API FGirlSaviorResolvedWaveSettings ResolveExpeditionWaveSettings(const FGirlSaviorExpeditionLaunchBudget& Budget,
    bool bRiskBranch, const FGirlSaviorExpeditionWaveLimits& Limits);
GIRLSAVIOR_API FGirlSaviorResolvedWaveSettings ResolveFiniteEncounterWaveSettings(const FGirlSaviorExpeditionLaunchBudget& Budget,
    bool bRiskBranch, bool bReinforced, double IntervalSeconds);
GIRLSAVIOR_API double ResolveExpeditionTrapIntervalSeconds(double BaseIntervalSeconds, double SafeMinimumSeconds, int32 ContentTier);
}
