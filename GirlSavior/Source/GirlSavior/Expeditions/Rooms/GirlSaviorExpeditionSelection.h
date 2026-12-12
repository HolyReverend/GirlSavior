#pragma once

#include "Expeditions/Rooms/GirlSaviorExpeditionSelectionTypes.h"
#include "Math/RandomStream.h"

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
GIRLSAVIOR_API int32 ResolveExpeditionLengthDelta(double UnitSample);
int32 ResolveExpeditionLengthDelta(double UnitSample, const FGirlSaviorExpeditionTypeTuning& Tuning);
GIRLSAVIOR_API double ResolveExpeditionPocketChance(const FGirlSaviorExpeditionLaunchBudget& Budget);
// Zero identifies a shape outside the supported range.
GIRLSAVIOR_API int32 ResolveExpeditionPathLength(const FGirlSaviorExpeditionLaunchBudget& Budget,
    int32 MinimumPathLength, int32 LengthDelta);
GIRLSAVIOR_API FGirlSaviorExpeditionRouteLength ResolveExpeditionRouteLength(const FGirlSaviorExpeditionLaunchBudget& Budget,
    int32 MinimumPathLength, int32 LengthDelta, bool bHasSecondBranch, bool bHasPocket);

GIRLSAVIOR_API TSet<FName> ResolveGuaranteedExpeditionThreats(const TSet<FName>& InitiallyKnown,
    TConstArrayView<TSet<FName>> LessonsByPath);
GIRLSAVIOR_API FGirlSaviorExpeditionContentCounts GetExpeditionContentCost(const FGirlSaviorExpeditionRoomVariant& Variant);
GIRLSAVIOR_API TArray<int32> CollectEligibleExpeditionRoomVariants(TConstArrayView<FGirlSaviorExpeditionRoomVariant> Variants,
    const FGirlSaviorExpeditionRoomSlot& Slot);
GIRLSAVIOR_API TArray<FGirlSaviorExpeditionRoomTypeWeight> ResolveExpeditionRoomTypeWeights(
    const FGirlSaviorExpeditionLaunchBudget& Budget, const TSet<EGirlSaviorExpeditionRoomContentType>& EligibleTypes);
GIRLSAVIOR_API double ResolveExpeditionTemplateWeight(double BaseWeight, bool bAlreadyPlaced);
GIRLSAVIOR_API TOptional<FGirlSaviorExpeditionRoomChoice> SelectExpeditionRoom(
    const FGirlSaviorExpeditionLaunchBudget& Budget, TConstArrayView<FGirlSaviorExpeditionRoomVariant> Variants,
    const FGirlSaviorExpeditionRoomSlot& Slot, const TSet<FName>& UsedTemplateIds, FRandomStream& Random);

GIRLSAVIOR_API int32 ResolveExpeditionContentTier(const FGirlSaviorExpeditionLaunchBudget& Budget, bool bRiskBranch);
GIRLSAVIOR_API FGirlSaviorResolvedWaveSettings ResolveExpeditionWaveSettings(const FGirlSaviorExpeditionLaunchBudget& Budget,
    bool bRiskBranch, const FGirlSaviorExpeditionWaveLimits& Limits);
GIRLSAVIOR_API FGirlSaviorResolvedWaveSettings ResolveFiniteEncounterWaveSettings(const FGirlSaviorExpeditionLaunchBudget& Budget,
    bool bRiskBranch, bool bReinforced, double IntervalSeconds);
GIRLSAVIOR_API double ResolveExpeditionTrapIntervalSeconds(double BaseIntervalSeconds, double SafeMinimumSeconds, int32 ContentTier);
}
