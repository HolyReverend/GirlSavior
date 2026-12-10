#include "Expeditions/Rooms/GirlSaviorExpeditionTypeProfile.h"

#include "Algo/AllOf.h"
#include "Dom/JsonObject.h"
#include "JsonObjectConverter.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

namespace
{
using EContent = EGirlSaviorExpeditionRoomContentType;
using ERole = EGirlSaviorEnemyRole;

bool InRange(double Value, double Min, double Max)
{
    return FMath::IsFinite(Value) && Value >= Min && Value <= Max;
}

constexpr int32 MaxSnapshotJsonCharacters = 16 * 1024;
}

bool FGirlSaviorExpeditionTypeTuning::IsValid() const
{
    if (GirlSavior::ExpeditionSelection::GetExpeditionTypeProfileId(Type).IsNone()
        || !InRange(BasePathHalfRooms, 18, 24) || !InRange(MissionMultiplierQuarters, 4, 12)
        || !InRange(ProgressDifficultyPercent, 0, 100) || !InRange(ProgressLengthRooms, 0, 3)
        || !InRange(MinimumPathLength, 9, MaximumPathLength) || MaximumPathLength > 12
        || !InRange(ShortLengthChance, 0.0, LongLengthThreshold) || !InRange(LongLengthThreshold, 0.0, 1.0)
        || ShortLengthChance >= LongLengthThreshold
        || !InRange(PocketBaseChance, 0.0, 1.0) || !InRange(PocketProgressGain, 0.0, 1.0 - PocketBaseChance)
        || !InRange(RepeatTemplateWeight, 0.01, 1.0)
        || !InRange(ExtraEliteCap, 0, 12) || !InRange(PuzzleCap, 0, 12)
        || !InRange(TrapCap, 0, 12) || !InRange(MixedCap, 0, 12)
        || !InRange(RiskBranchDifficultyBonus, 0.0, 1.0) || !InRange(BaselineEnemyTier, 1, 3)
        || !InRange(TierTwoThreshold, 0.0, 1.0) || !InRange(TierThreeThreshold, 0.0, 1.0)
        || TierTwoThreshold >= TierThreeThreshold || RoomWeights.Num() != 7)
    {
        return false;
    }

    TSet<EContent> RoomTypes;
    for (const auto& Row : RoomWeights)
    {
        if (Row.RoomType > EContent::ResourceEvent || RoomTypes.Contains(Row.RoomType)
            || !InRange(Row.BaseWeight, 0.0, 10000.0)
            || !InRange(Row.BaseWeight + Row.ProgressWeightGain, 0.0, 10000.0))
        {
            return false;
        }
        RoomTypes.Add(Row.RoomType);
    }
    const auto HasOrdinaryWeight = [](const auto& Row)
    {
        return (Row.RoomType == EContent::Quiet || Row.RoomType == EContent::Ordinary)
            && Row.BaseWeight > 0.0 && Row.BaseWeight + Row.ProgressWeightGain > 0.0;
    };
    const auto IsScale = [](double Value) { return InRange(Value, 0.1, 10.0); };
    return RoomWeights.ContainsByPredicate(HasOrdinaryWeight)
        && EnemyHealthScales.Num() == 3 && Algo::AllOf(EnemyHealthScales, IsScale)
        && EnemyDamageScales.Num() == 3 && Algo::AllOf(EnemyDamageScales, IsScale)
        && InRange(EarlyWaveTargetCount, 1, 8) && InRange(LateWaveTargetCount, 1, 8)
        && InRange(EarlyWaveIntervalSeconds, MinimumWaveIntervalSeconds, 60.0)
        && InRange(LateWaveIntervalSeconds, MinimumWaveIntervalSeconds, 60.0)
        && InRange(WaveTargetDifficultyGain, 0, 8) && InRange(WaveRefillVacancies, 1, 8)
        && InRange(WaveIntervalDifficultyReductionSeconds, 0.0, 60.0)
        && InRange(MinimumWaveIntervalSeconds, 0.5, 60.0)
        && InRange(LargeGroupDifficultyThreshold, 0.0, 1.0)
        && InRange(MaximumGroupSize, 1, 4) && InRange(SmallGroupMaximumSize, 1, 4)
        && InRange(MinimumGroupSize, 1, FMath::Min(MaximumGroupSize, SmallGroupMaximumSize))
        && InRange(MinimumGroupGapSeconds, 0.1, 60.0) && InRange(WavePollIntervalSeconds, 0.05, 2.0)
        && AllowedWaveRoles.Contains(ERole::Pursuer) && TSet<ERole>(AllowedWaveRoles).Num() == AllowedWaveRoles.Num()
        && Algo::AllOf(AllowedWaveRoles, [](ERole Role) { return Role <= ERole::Charger; });
}

bool FGirlSaviorExpeditionTypeTuning::AllowsWaveRecipe(TConstArrayView<EGirlSaviorEnemyRole> Roles) const
{
    return !Roles.IsEmpty() && Algo::AllOf(Roles, [this, Roles](ERole Role)
    {
        return AllowedWaveRoles.Contains(Role) && (bAllowMixedWaveRecipes || Role == Roles[0]);
    });
}

bool FGirlSaviorExpeditionTypeSnapshot::IsValid() const
{
    return Revision > 0 && !ProfileId.IsNone()
        && ProfileId == GirlSavior::ExpeditionSelection::GetExpeditionTypeProfileId(Tuning.Type) && Tuning.IsValid();
}

void UGirlSaviorExpeditionTypeProfile::InitializeBaseline(EGirlSaviorExpeditionSelectionProfile Type)
{
    Settings = {GirlSavior::ExpeditionSelection::GetExpeditionTypeProfileId(Type), 1,
        GirlSavior::ExpeditionSelection::MakeLegacyExpeditionTypeTuning(Type)};
}

#if WITH_EDITOR
EDataValidationResult UGirlSaviorExpeditionTypeProfile::IsDataValid(FDataValidationContext& Context) const
{
    if (!Settings.IsValid())
    {
        Context.AddError(NSLOCTEXT("GirlSaviorExpeditionTypeProfile", "InvalidSettings",
            "Enter a matching expedition type ID, positive revision and valid route and wave settings."));
        return EDataValidationResult::Invalid;
    }
    return EDataValidationResult::Valid;
}
#endif

namespace GirlSavior::ExpeditionSelection
{
FName GetExpeditionTypeProfileId(EGirlSaviorExpeditionSelectionProfile Type)
{
    switch (Type)
    {
    case EGirlSaviorExpeditionSelectionProfile::ResourceGathering: return TEXT("ResourceGathering");
    case EGirlSaviorExpeditionSelectionProfile::Reconnaissance: return TEXT("Reconnaissance");
    case EGirlSaviorExpeditionSelectionProfile::Hunt: return TEXT("Hunt");
    case EGirlSaviorExpeditionSelectionProfile::WeaponSearch: return TEXT("WeaponSearch");
    case EGirlSaviorExpeditionSelectionProfile::Rescue: return TEXT("Rescue");
    }
    return NAME_None;
}

FGirlSaviorExpeditionTypeTuning MakeLegacyExpeditionTypeTuning(EGirlSaviorExpeditionSelectionProfile Type)
{
    FGirlSaviorExpeditionTypeTuning Tuning;
    Tuning.Type = Type;
    static constexpr int32 MultiplierQuartersByType[] = {4, 5, 6, 7, 8};
    static constexpr int32 BasePathHalfRoomsByType[] = {18, 19, 20, 21, 22};
    const int32 TypeIndex = static_cast<int32>(Type);
    check(TypeIndex >= 0 && TypeIndex < UE_ARRAY_COUNT(MultiplierQuartersByType));
    Tuning.MissionMultiplierQuarters = MultiplierQuartersByType[TypeIndex];
    Tuning.BasePathHalfRooms = BasePathHalfRoomsByType[TypeIndex];
    const double MissionBonus = Tuning.MissionMultiplierQuarters / 4.0 - 1.0;
    Tuning.RoomWeights = {
        {EContent::Quiet, 30.0 - 8.0 * MissionBonus, -4.0},
        {EContent::Ordinary, 36.0 + 7.0 * MissionBonus, 4.0},
        {EContent::Elite, 4.0 + 3.0 * MissionBonus, 2.0},
        {EContent::Puzzle, 6.0 - 2.0 * MissionBonus, 0.0},
        {EContent::Trap, 5.0 + 2.0 * MissionBonus, 1.0},
        {EContent::Mixed, 4.0 + 3.0 * MissionBonus, 2.0},
        {EContent::ResourceEvent, 15.0 - 5.0 * MissionBonus, -5.0},
    };
    return Tuning;
}

bool TrySerializeExpeditionTypeSnapshot(const FGirlSaviorExpeditionTypeSnapshot& Snapshot, FString& OutJson)
{
    FString Encoded;
    if (!Snapshot.IsValid()
        || !FJsonObjectConverter::UStructToJsonObjectString(Snapshot, Encoded, 0, 0, 0, nullptr, false)
        || Encoded.Len() > MaxSnapshotJsonCharacters)
    {
        return false;
    }
    OutJson = MoveTemp(Encoded);
    return true;
}

bool TryDeserializeExpeditionTypeSnapshot(const FString& Json, FGirlSaviorExpeditionTypeSnapshot& OutSnapshot)
{
    TSharedPtr<FJsonObject> Object;
    FGirlSaviorExpeditionTypeSnapshot Snapshot;
    if (Json.IsEmpty() || Json.Len() > MaxSnapshotJsonCharacters
        || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Object) || !Object
        || !FJsonObjectConverter::JsonObjectToUStruct(Object.ToSharedRef(), &Snapshot, 0, 0, true)
        || !Snapshot.IsValid())
    {
        return false;
    }
    OutSnapshot = MoveTemp(Snapshot);
    return true;
}
}
