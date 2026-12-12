#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"

#include "Algo/AllOf.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"

const FGirlSaviorExpeditionTypeTuning& FGirlSaviorExpeditionLaunchBudget::GetTypeTuning() const
{
    using EProfile = EGirlSaviorExpeditionSelectionProfile;
    using GirlSavior::ExpeditionSelection::MakeLegacyExpeditionTypeTuning;
    static const FGirlSaviorExpeditionTypeTuning LegacyTunings[] = {
        MakeLegacyExpeditionTypeTuning(EProfile::ResourceGathering),
        MakeLegacyExpeditionTypeTuning(EProfile::Reconnaissance),
        MakeLegacyExpeditionTypeTuning(EProfile::Hunt),
        MakeLegacyExpeditionTypeTuning(EProfile::WeaponSearch),
        MakeLegacyExpeditionTypeTuning(EProfile::Rescue),
    };
    return TypeSnapshot.IsSet() ? TypeSnapshot.Tuning : LegacyTunings[static_cast<int32>(Profile)];
}

namespace GirlSavior::ExpeditionSelection
{
namespace
{
using EProfile = EGirlSaviorExpeditionSelectionProfile;
using EType = EGirlSaviorExpeditionRoomContentType;
using EPuzzleRole = EGirlSaviorExpeditionPuzzleRole;

uint32 MixSeed(uint32 Value)
{
    // Keep this integer mix stable so pinned seeds can reproduce a selection across processes.
    Value = (Value ^ (Value >> 16)) * 0x7feb352du;
    Value = (Value ^ (Value >> 15)) * 0x846ca68bu;
    return Value ^ (Value >> 16);
}

int32 RoundHalfUp(double Value)
{
    return FMath::FloorToInt(Value + 0.5);
}

double GetSlotDifficulty(const FGirlSaviorExpeditionLaunchBudget& Budget, bool bRiskBranch)
{
    return FMath::Clamp(Budget.NormalizedDifficulty
        + (bRiskBranch ? Budget.GetTypeTuning().RiskBranchDifficultyBonus : 0.0), 0.0, 1.0);
}

bool ContainsAll(const TSet<FName>& Available, const TSet<FName>& Required)
{
    return Algo::AllOf(Required, [&Available](FName Id) { return Available.Contains(Id); });
}

bool FitsCap(int32 Used, int32 Cost, int32 Cap)
{
    return Used >= 0 && Cap >= 0 && static_cast<int64>(Used) + Cost <= Cap;
}

bool FitsCaps(const FGirlSaviorExpeditionContentCounts& Cost, const FGirlSaviorExpeditionRoomSlot& Slot)
{
    return FitsCap(Slot.UsedContent.ExtraElites, Cost.ExtraElites, Slot.ContentCaps.ExtraElites)
        && FitsCap(Slot.UsedContent.Puzzles, Cost.Puzzles, Slot.ContentCaps.Puzzles)
        && FitsCap(Slot.UsedContent.Traps, Cost.Traps, Slot.ContentCaps.Traps)
        && FitsCap(Slot.UsedContent.Mixed, Cost.Mixed, Slot.ContentCaps.Mixed);
}

bool IsVariantEligible(const FGirlSaviorExpeditionRoomVariant& Variant, const FGirlSaviorExpeditionRoomSlot& Slot)
{
    if (Variant.TemplateId.IsNone() || Variant.VariantId.IsNone() || Variant.FamilyId.IsNone()
        || Variant.Tier < 1 || Variant.Tier > 3 || (!Variant.bMissionTarget && !Variant.bBoss && Variant.Tier > Slot.MaximumTier)
        || (!Slot.RequiredVariantId.IsNone() && Slot.RequiredVariantId != Variant.VariantId)
        || ((Variant.bMissionTarget || Variant.bBoss) && Slot.RequiredVariantId.IsNone()))
    {
        return false;
    }

    const int32 MinimumApproaches = FMath::Max(Variant.MinimumUsableApproaches, Variant.Type == EType::Ordinary ? 2 : 0);
    if ((!Variant.AllowedSlotRoles.IsEmpty() && !Variant.AllowedSlotRoles.Contains(Slot.RoleId))
        || Variant.UsableApproachCount < MinimumApproaches || (Variant.bHeavy && !Slot.bAllowsHeavyContent)
        || !ContainsAll(Slot.Eligibility.UnlockIds, Variant.RequiredUnlockIds)
        || !ContainsAll(Slot.Eligibility.KnownThreatIds, Variant.RequiredKnownThreatIds)
        || (Variant.AllowedPursuitThreatIds.IsSet()
            && !ContainsAll(Variant.AllowedPursuitThreatIds.GetValue(), Slot.IncomingPursuitThreatIds)))
    {
        return false;
    }

    if ((Variant.Type == EType::Puzzle && Variant.PuzzleRole == EPuzzleRole::None)
        || (Variant.PuzzleRole == EPuzzleRole::Blocking && (!Slot.bAllowsBlockingPuzzle || Variant.Tier != 1))
        || (Variant.PuzzleRole == EPuzzleRole::Side && !Slot.bAllowsSidePuzzle))
    {
        return false;
    }
    const auto Cost = GetExpeditionContentCost(Variant);
    if (Cost.Traps != 0 && (!Variant.bHasSafeTrapBypass || Variant.ActiveTrapAreaCount != 1))
    {
        return false;
    }
    const double* BaseWeight = Slot.TemplateBaseWeights.Find(Variant.TemplateId);
    return (!BaseWeight || ResolveExpeditionTemplateWeight(*BaseWeight, false) > 0.0) && FitsCaps(Cost, Slot);
}

bool UsesHighestEligibleTier(const FGirlSaviorExpeditionRoomVariant& Variant)
{
    return (Variant.Type == EType::Elite && !Variant.bMissionTarget && !Variant.bBoss)
        || (Variant.Type == EType::Puzzle && Variant.PuzzleRole == EPuzzleRole::Side)
        || Variant.Type == EType::Trap || Variant.Type == EType::Mixed;
}

int32 DrawWeightedIndex(TConstArrayView<double> Weights, FRandomStream& Random)
{
    double Total = 0.0;
    for (double Weight : Weights)
    {
        Total += Weight;
    }
    double Sample = static_cast<double>(Random.GetFraction()) * Total;
    for (int32 Index = 0; Index < Weights.Num() - 1; ++Index)
    {
        if (Sample < Weights[Index])
        {
            return Index;
        }
        Sample -= Weights[Index];
    }
    return Weights.Num() - 1;
}
}

bool TryCaptureExpeditionProgress(const FGirlSaviorCampaignState& VerifiedCampaignState,
    const FGirlSaviorExperienceRules& Rules, FGirlSaviorExpeditionProgressInputs& OutProgress)
{
    const auto& OwnedWeapons = VerifiedCampaignState.UnlockedWeaponIds;
    const FName StarterWeaponId = GirlSavior::Weapons::GetStarterWeaponId();
    if (!OwnedWeapons.Contains(StarterWeaponId))
    {
        return false;
    }

    // These identities define the first balance catalog. Later catalogs can version the projection.
    static const FName ReferenceWeaponIds[] = {StarterWeaponId, TEXT("Shotgun"), TEXT("AssaultRifle")};
    static const FName Liora(TEXT("Liora"));
    static const FName Ida(TEXT("Ida"));
    static const FName Saira(TEXT("Saira"));
    const auto& SavedProgression = VerifiedCampaignState.Progression;
    const auto& RescuedHeroines = VerifiedCampaignState.RescuedHeroineIds;
    FGirlSaviorExpeditionProgressInputs Progress;
    Progress.HeroLevel = Rules.ProjectHeroLevel(SavedProgression.BankedExperience).Level;
    Progress.UnlockedWeaponCount = 0;
    for (FName WeaponId : ReferenceWeaponIds)
    {
        if (OwnedWeapons.Contains(WeaponId))
        {
            ++Progress.UnlockedWeaponCount;
            const auto Ranks = SavedProgression.WeaponRanks.FindRef(WeaponId);
            Progress.WeaponRankSum += Ranks.DamageRank + Ranks.AttackRateRank;
        }
    }
    Progress.RescuedHeroineCount = RescuedHeroines.Contains(Liora) + RescuedHeroines.Contains(Ida) + RescuedHeroines.Contains(Saira);
    Progress.SupportRankSum = SavedProgression.GetPurchasedSupportRankSum();
    for (const auto& Passive : SavedProgression.PassiveRanks)
    {
        Progress.PassiveRankSum += Passive.Value;
    }
    OutProgress = Progress;
    return true;
}

namespace
{
FGirlSaviorExpeditionLaunchBudget CalculateExpeditionLaunchBudget(const FGirlSaviorExpeditionTypeTuning& Tuning,
    const FGirlSaviorExpeditionProgressInputs& Progress)
{
    // The six weighted rank increments share a denominator of 360. Use exact units until the final
    // division so equivalent campaigns land on the same side of each length, tier and group threshold.
    constexpr int32 ProgressDenominator = 360;
    const int32 ProgressUnits = 12 * (FMath::Clamp(Progress.HeroLevel, 1, 10) - 1)
        + 18 * (FMath::Clamp(Progress.UnlockedWeaponCount, 1, 3) - 1)
        + 12 * FMath::Clamp(Progress.RescuedHeroineCount, 0, 3)
        + 5 * FMath::Clamp(Progress.WeaponRankSum, 0, 18)
        + 3 * FMath::Clamp(Progress.SupportRankSum, 0, 18)
        + 3 * FMath::Clamp(Progress.PassiveRankSum, 0, 12);
    const int32 MissionQuarters = Tuning.MissionMultiplierQuarters;
    const double Multiplier = MissionQuarters / 4.0;
    const double ProgressFraction = static_cast<double>(ProgressUnits) / ProgressDenominator;
    constexpr int32 BudgetDenominator = 4 * 100 * ProgressDenominator;
    const int32 BudgetUnits = MissionQuarters * (100 * ProgressDenominator + Tuning.ProgressDifficultyPercent * ProgressUnits);
    const double DifficultyBudget = static_cast<double>(BudgetUnits) / BudgetDenominator;
    const double NormalizedDifficulty = FMath::Clamp(10.0 * (BudgetUnits - BudgetDenominator) / (17 * BudgetDenominator), 0.0, 1.0);
    return { Tuning.Type, Progress, Multiplier, ProgressFraction, DifficultyBudget,
        NormalizedDifficulty, RoundHalfUp(Tuning.BasePathHalfRooms / 2.0 + Tuning.ProgressLengthRooms * ProgressFraction), {} };
}
}

FGirlSaviorExpeditionLaunchBudget ResolveExpeditionLaunchBudget(EProfile Profile, const FGirlSaviorExpeditionProgressInputs& Progress)
{
    FGirlSaviorExpeditionLaunchBudget Legacy;
    Legacy.Profile = Profile;
    return CalculateExpeditionLaunchBudget(Legacy.GetTypeTuning(), Progress);
}

FGirlSaviorExpeditionLaunchBudget ResolveExpeditionLaunchBudget(const FGirlSaviorExpeditionTypeSnapshot& TypeSnapshot,
    const FGirlSaviorExpeditionProgressInputs& Progress)
{
    auto Budget = CalculateExpeditionLaunchBudget(TypeSnapshot.Tuning, Progress);
    Budget.TypeSnapshot = TypeSnapshot;
    return Budget;
}

FRandomStream MakeExpeditionSelectionStream(int32 Seed, EGirlSaviorExpeditionRandomPurpose Purpose, uint32 AttemptOrdinal)
{
    return FRandomStream(static_cast<int32>(MixSeed(static_cast<uint32>(Seed)
        ^ MixSeed(static_cast<uint32>(Purpose)) ^ MixSeed(AttemptOrdinal + 0x9e3779b9u))));
}

int32 ResolveExpeditionLengthDelta(double UnitSample)
{
    return ResolveExpeditionLengthDelta(UnitSample, FGirlSaviorExpeditionLaunchBudget{}.GetTypeTuning());
}

int32 ResolveExpeditionLengthDelta(double UnitSample, const FGirlSaviorExpeditionTypeTuning& Tuning)
{
    return UnitSample < Tuning.ShortLengthChance ? -1 : (UnitSample < Tuning.LongLengthThreshold ? 0 : 1);
}

double ResolveExpeditionPocketChance(const FGirlSaviorExpeditionLaunchBudget& Budget)
{
    const auto& Tuning = Budget.GetTypeTuning();
    return Tuning.PocketBaseChance + Tuning.PocketProgressGain * Budget.ProgressFraction;
}

int32 ResolveExpeditionPathLength(const FGirlSaviorExpeditionLaunchBudget& Budget, int32 MinimumPathLength, int32 LengthDelta)
{
    const auto& Tuning = Budget.GetTypeTuning();
    if (MinimumPathLength > Tuning.MaximumPathLength || LengthDelta < -1 || LengthDelta > 1)
    {
        return 0;
    }
    return FMath::Clamp(Budget.BasePathLength + LengthDelta, FMath::Max(Tuning.MinimumPathLength, MinimumPathLength),
        Tuning.MaximumPathLength);
}

FGirlSaviorExpeditionRouteLength ResolveExpeditionRouteLength(const FGirlSaviorExpeditionLaunchBudget& Budget,
    int32 MinimumPathLength, int32 LengthDelta, bool bHasSecondBranch, bool bHasPocket)
{
    const int32 PathLength = ResolveExpeditionPathLength(Budget, MinimumPathLength, LengthDelta);
    if (PathLength == 0)
    {
        return {};
    }
    const int32 SecondBranchRoomCount = bHasSecondBranch ? (PathLength <= 10 ? 1 : 2) : 0;
    return { PathLength, SecondBranchRoomCount, bHasPocket };
}

TSet<FName> ResolveGuaranteedExpeditionThreats(const TSet<FName>& InitiallyKnown, TConstArrayView<TSet<FName>> LessonsByPath)
{
    TSet<FName> Guaranteed = InitiallyKnown;
    if (!LessonsByPath.IsEmpty())
    {
        for (FName Id : LessonsByPath[0])
        {
            if (Algo::AllOf(LessonsByPath, [Id](const TSet<FName>& Lessons) { return Lessons.Contains(Id); }))
            {
                Guaranteed.Add(Id);
            }
        }
    }
    return Guaranteed;
}

FGirlSaviorExpeditionContentCounts GetExpeditionContentCost(const FGirlSaviorExpeditionRoomVariant& Variant)
{
    return { (Variant.Type == EType::Elite && !Variant.bMissionTarget && !Variant.bBoss) || Variant.bContainsExtraElite,
        Variant.PuzzleRole != EPuzzleRole::None, Variant.Type == EType::Trap || Variant.bContainsTrap, Variant.Type == EType::Mixed };
}

TArray<int32> CollectEligibleExpeditionRoomVariants(TConstArrayView<FGirlSaviorExpeditionRoomVariant> Variants,
    const FGirlSaviorExpeditionRoomSlot& Slot)
{
    TMap<EType, TMap<FName, int32>> HighestTierByFamily;
    TArray<int32> Eligible;
    for (int32 Index = 0; Index < Variants.Num(); ++Index)
    {
        const auto& Variant = Variants[Index];
        if (IsVariantEligible(Variant, Slot))
        {
            if (UsesHighestEligibleTier(Variant))
            {
                int32& Highest = HighestTierByFamily.FindOrAdd(Variant.Type).FindOrAdd(Variant.FamilyId);
                Highest = FMath::Max(Highest, Variant.Tier);
            }
            Eligible.Add(Index);
        }
    }
    Eligible.RemoveAll([&](int32 Index)
    {
        const auto& Variant = Variants[Index];
        return UsesHighestEligibleTier(Variant)
            && Variant.Tier < HighestTierByFamily.FindChecked(Variant.Type).FindChecked(Variant.FamilyId);
    });
    return Eligible;
}

TArray<FGirlSaviorExpeditionRoomTypeWeight> ResolveExpeditionRoomTypeWeights(const FGirlSaviorExpeditionLaunchBudget& Budget,
    const TSet<EType>& EligibleTypes)
{
    const auto& Tuning = Budget.GetTypeTuning();
    TArray<FGirlSaviorExpeditionRoomTypeWeight> Weights;
    double Total = 0.0;
    for (int32 TypeIndex = 0; TypeIndex <= static_cast<int32>(EType::ResourceEvent); ++TypeIndex)
    {
        const auto Type = static_cast<EType>(TypeIndex);
        const auto* Rule = Tuning.RoomWeights.FindByPredicate([Type](const auto& Row) { return Row.RoomType == Type; });
        const double Weight = Rule ? Rule->BaseWeight + Rule->ProgressWeightGain * Budget.ProgressFraction : 0.0;
        if (Weight > 0.0 && EligibleTypes.Contains(Type))
        {
            Weights.Add({Type, Weight});
            Total += Weight;
        }
    }
    for (auto& Entry : Weights)
    {
        Entry.Probability /= Total;
    }
    return Weights;
}

double ResolveExpeditionTemplateWeight(double BaseWeight, bool bAlreadyPlaced)
{
    return FMath::IsFinite(BaseWeight) && BaseWeight > 0.0
        ? BaseWeight * (bAlreadyPlaced ? FGirlSaviorExpeditionLaunchBudget{}.GetTypeTuning().RepeatTemplateWeight : 1.0) : 0.0;
}

TOptional<FGirlSaviorExpeditionRoomChoice> SelectExpeditionRoom(const FGirlSaviorExpeditionLaunchBudget& Budget,
    TConstArrayView<FGirlSaviorExpeditionRoomVariant> Variants, const FGirlSaviorExpeditionRoomSlot& Slot,
    const TSet<FName>& UsedTemplateIds, FRandomStream& Random)
{
    const auto Eligible = CollectEligibleExpeditionRoomVariants(Variants, Slot);
    TSet<EType> EligibleTypes;
    for (int32 Index : Eligible)
    {
        EligibleTypes.Add(Variants[Index].Type);
    }
    const auto TypeWeights = ResolveExpeditionRoomTypeWeights(Budget, EligibleTypes);
    if (TypeWeights.IsEmpty())
    {
        return {};
    }
    TArray<double> Weights;
    for (const auto& Entry : TypeWeights)
    {
        Weights.Add(Entry.Probability);
    }
    const EType ChosenType = TypeWeights[DrawWeightedIndex(Weights, Random)].Type;

    FName ChosenPuzzleFamily;
    if (ChosenType == EType::Puzzle)
    {
        TArray<FName> Families;
        for (int32 Index : Eligible)
        {
            if (Variants[Index].Type == EType::Puzzle)
            {
                Families.AddUnique(Variants[Index].FamilyId);
            }
        }
        Families.Sort(FNameLexicalLess());
        ChosenPuzzleFamily = Families[Random.RandHelper(Families.Num())];
    }

    TMap<FName, TArray<FName>> VariantsByTemplate;
    for (int32 Index : Eligible)
    {
        const auto& Variant = Variants[Index];
        if (Variant.Type == ChosenType && (ChosenPuzzleFamily.IsNone() || Variant.FamilyId == ChosenPuzzleFamily))
        {
            VariantsByTemplate.FindOrAdd(Variant.TemplateId).AddUnique(Variant.VariantId);
        }
    }
    TArray<FName> Templates;
    VariantsByTemplate.GetKeys(Templates);
    Templates.Sort(FNameLexicalLess());

    // Scale finite authoring weights before summing them, including when a catalog has very large weights.
    double MaxTemplateWeight = 0.0;
    Weights.Reset(Templates.Num());
    for (FName Template : Templates)
    {
        const double* BaseWeight = Slot.TemplateBaseWeights.Find(Template);
        const double Weight = ResolveExpeditionTemplateWeight(BaseWeight ? *BaseWeight : 1.0, false)
            * (UsedTemplateIds.Contains(Template) ? Budget.GetTypeTuning().RepeatTemplateWeight : 1.0);
        MaxTemplateWeight = FMath::Max(MaxTemplateWeight, Weight);
        Weights.Add(Weight);
    }
    if (MaxTemplateWeight <= 0.0)
    {
        return {};
    }
    for (double& Weight : Weights)
    {
        Weight /= MaxTemplateWeight;
    }
    const FName Template = Templates[DrawWeightedIndex(Weights, Random)];
    auto& VariantIds = VariantsByTemplate.FindChecked(Template);
    VariantIds.Sort(FNameLexicalLess());
    return FGirlSaviorExpeditionRoomChoice{ ChosenType, Template, VariantIds[Random.RandHelper(VariantIds.Num())] };
}

int32 ResolveExpeditionContentTier(const FGirlSaviorExpeditionLaunchBudget& Budget, bool bRiskBranch)
{
    const double Difficulty = GetSlotDifficulty(Budget, bRiskBranch);
    const auto& Tuning = Budget.GetTypeTuning();
    return FMath::Max(Tuning.BaselineEnemyTier,
        1 + (Difficulty >= Tuning.TierTwoThreshold) + (Difficulty >= Tuning.TierThreeThreshold));
}

FGirlSaviorResolvedWaveSettings ResolveExpeditionWaveSettings(const FGirlSaviorExpeditionLaunchBudget& Budget, bool bRiskBranch,
    const FGirlSaviorExpeditionWaveLimits& Limits)
{
    using EMode = EGirlSaviorExpeditionWaveMode;
    if (Limits.Mode == EMode::Authored)
    {
        return { Limits.BaseTargetCount, Limits.BaseRefillThreshold, Limits.BaseIntervalSeconds, Limits.BaseMaximumGroupSize };
    }

    const double Difficulty = GetSlotDifficulty(Budget, bRiskBranch);
    const int32 Capacity = FMath::Clamp(Limits.RoomCapacity, 0, 8);
    if (Limits.Mode == EMode::Quiet)
    {
        const int32 Target = FMath::Clamp(Limits.BaseTargetCount, 0, FMath::Min(2, Capacity));
        const int32 MaxGroup = FMath::Min3(Target, FMath::Max(0, Limits.BaseMaximumGroupSize), FMath::Max(0, Limits.ApproachCapacity));
        return { Target, FMath::Clamp(Limits.BaseRefillThreshold, 0, FMath::Min(1, Target)), Limits.BaseIntervalSeconds, MaxGroup };
    }

    const auto& Tuning = Budget.GetTypeTuning();
    const int32 Target = FMath::Min(Capacity, FMath::Clamp(Limits.BaseTargetCount, 0, 8)
        + RoundHalfUp(Tuning.WaveTargetDifficultyGain * Difficulty));
    const int32 MinimumHalfSeconds = FMath::CeilToInt(2.0 * Tuning.MinimumWaveIntervalSeconds);
    const int32 ResolvedHalfSeconds = RoundHalfUp(2.0
        * (Limits.BaseIntervalSeconds - Tuning.WaveIntervalDifficultyReductionSeconds * Difficulty));
    const double Interval = 0.5 * FMath::Max(MinimumHalfSeconds, ResolvedHalfSeconds);
    const int32 AuthoredMaximum = FMath::Max(0, FMath::Min(Limits.BaseMaximumGroupSize, Limits.ApproachCapacity));
    const int32 TunedGroupMaximum = Difficulty < Tuning.LargeGroupDifficultyThreshold
        ? FMath::Min(Tuning.SmallGroupMaximumSize, Tuning.MaximumGroupSize) : Tuning.MaximumGroupSize;
    const int32 MaxGroup = FMath::Min3(Target, TunedGroupMaximum, AuthoredMaximum);
    const int32 Tier = ResolveExpeditionContentTier(Budget, bRiskBranch);
    return { Target, FMath::Max(0, Target - Tuning.WaveRefillVacancies), Interval, MaxGroup, Tier,
        Tuning.EnemyHealthScales[Tier - 1], Tuning.EnemyDamageScales[Tier - 1] };
}

FGirlSaviorResolvedWaveSettings ResolveFiniteEncounterWaveSettings(const FGirlSaviorExpeditionLaunchBudget& Budget,
    bool bRiskBranch, bool bReinforced, double IntervalSeconds)
{
    const double Difficulty = GetSlotDifficulty(Budget, bRiskBranch);
    const int32 GroupSize = bReinforced ? 5 + int32(Difficulty >= 2.0 / 3.0) : 3 + int32(Difficulty >= 1.0 / 3.0);
    const int32 Tier = ResolveExpeditionContentTier(Budget, bRiskBranch);
    const auto& Tuning = Budget.GetTypeTuning();
    return {GroupSize, 0, IntervalSeconds, GroupSize, Tier, Tuning.EnemyHealthScales[Tier - 1], Tuning.EnemyDamageScales[Tier - 1]};
}

double ResolveExpeditionTrapIntervalSeconds(double BaseIntervalSeconds, double SafeMinimumSeconds, int32 ContentTier)
{
    return FMath::Max(SafeMinimumSeconds, BaseIntervalSeconds / (1.0 + 0.15 * (FMath::Clamp(ContentTier, 1, 3) - 1)));
}
}
