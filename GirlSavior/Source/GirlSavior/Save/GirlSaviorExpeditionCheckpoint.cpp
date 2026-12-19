#include "Save/GirlSaviorExpeditionCheckpoint.h"

#include "Containers/StringConv.h"
#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRouteSize.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeCatalog.h"
#include "Misc/PackageName.h"
#include "Progression/GirlSaviorRescueObjectiveReceipt.h"
#include "Save/GirlSaviorRuntimeExpeditionCheckpoint.h"
#include "Serialization/Archive.h"
#include "Support/GirlSaviorSupportTypes.h"
#include "UObject/Class.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"

void FGirlSaviorExpeditionCheckpointWeapon::ApplySavedTuningTo(FGirlSaviorWeaponRow& Row) const
{
    Row.DamagePerProjectile = DamagePerProjectile;
    Row.ShotsPerSecond = ShotsPerSecond;
    Row.ProjectileRadius = ProjectileRadiusCm;
    Row.ProjectileSpeed = ProjectileSpeedCmPerSecond;
    Row.FullDamageDistance = FullDamageDistanceCm;
    Row.MaxDistance = MaxDistanceCm;
    Row.ProjectileCount = ProjectileCount;
    Row.PelletStepDegrees = PelletStepDegrees;
    Row.TightShotCount = TightShotCount;
    Row.TightSpreadDegrees = TightSpreadDegrees;
    Row.SustainedSpreadDegrees = SustainedSpreadDegrees;
    Row.SpreadResetSeconds = SpreadResetSeconds;
}

bool FGirlSaviorExpeditionCheckpointHero::TryKeepCheckpointWeapons(TFunctionRef<bool(int32, FName)> CanKeepWeapon)
{
    if (!WeaponSlots.IsValidIndex(ActiveWeaponSlot) || WeaponSlots[ActiveWeaponSlot].WeaponId.IsNone())
    {
        return false;
    }

    const double FireCooldownSeconds = WeaponSlots[ActiveWeaponSlot].FireCooldownSeconds;
    int32 FirstKeptSlot = INDEX_NONE;
    for (int32 Index = 0; Index < WeaponSlots.Num(); ++Index)
    {
        auto& Slot = WeaponSlots[Index];
        if (Slot.WeaponId.IsNone())
        {
            continue;
        }
        if (!CanKeepWeapon(Index, Slot.WeaponId))
        {
            Slot = {};
        }
        else if (FirstKeptSlot == INDEX_NONE)
        {
            FirstKeptSlot = Index;
        }
    }
    if (FirstKeptSlot == INDEX_NONE)
    {
        return false;
    }
    if (WeaponSlots[ActiveWeaponSlot].WeaponId.IsNone())
    {
        // The shot deadline is shared across weapons, even when the active slot is removed.
        ActiveWeaponSlot = FirstKeptSlot;
        WeaponSlots[ActiveWeaponSlot].FireCooldownSeconds = FireCooldownSeconds;
    }
    return true;
}

namespace GirlSavior::ExpeditionCheckpoint
{
namespace
{
// Current routes top out at 12 main-path rooms. Leave room for branches and authored variants.
constexpr int32 MaxRooms = FGirlSaviorExpeditionCheckpointRoute::MaxRoomCount;
constexpr int32 MaxRuntimeRooms = GirlSavior::ExpeditionAssembly::MaximumRuntimeExpeditionRooms;
using FRuntimeRoute = FGirlSaviorRuntimeCheckpointRoute;
constexpr int32 MaxConnections = 256;
constexpr int32 MaxOpenings = 16;
constexpr int32 MaxSources = 512;
constexpr int32 MaxMaterials = 128;
constexpr int32 MaxAwards = 64;
constexpr int32 MaxFinds = 1;
constexpr int32 MaxOrdinaryRoles = 4;
constexpr int32 MaxExperienceRanks = 3;
constexpr int32 MaxPuzzleInputs = 32;
constexpr int32 MaxEnemies = 512;
constexpr int32 MaxProjectiles = 512;
constexpr int32 MaxWaveMembers = 8;
constexpr int32 MaxFiniteEncounterMembers = 6;
constexpr int32 MaxAttackVertices = 256;
constexpr int32 MaxOfferCards = 8;
constexpr int32 MaxNameBytes = NAME_SIZE * 4;
constexpr int32 MaxTypeSnapshotBytes = 16 * 1024;

bool TransferCount(FArchive& Ar, int32& Count, int32 Maximum)
{
    if (Ar.IsError())
    {
        return false;
    }
    Ar << Count;
    if (Ar.IsError() || Count < 0 || Count > Maximum)
    {
        Ar.SetError();
        return false;
    }
    return true;
}

template <typename ValueType>
void Transfer(FArchive& Ar, ValueType& Value)
{
    Ar << Value;
}

void TransferBoundedText(FArchive& Ar, FString& Value, int32 MaxBytes)
{
    if (Ar.IsLoading())
    {
        int32 ByteCount = 0;
        if (!TransferCount(Ar, ByteCount, MaxBytes))
        {
            return;
        }
        if (ByteCount == 0)
        {
            Value.Reset();
            return;
        }

        TArray<UTF8CHAR, TInlineAllocator<256>> Bytes;
        Bytes.SetNumUninitialized(ByteCount);
        Ar.Serialize(Bytes.GetData(), ByteCount);
        if (Ar.IsError() || Bytes.Contains(UTF8CHAR(0)))
        {
            Ar.SetError();
            return;
        }
        const auto Decoded = StringCast<TCHAR>(Bytes.GetData(), ByteCount);
        Value = FString(Decoded.Length(), Decoded.Get());
        return;
    }

    const auto Encoded = StringCast<UTF8CHAR>(*Value, Value.Len());
    int32 ByteCount = Encoded.Length();
    if (TransferCount(Ar, ByteCount, MaxBytes) && ByteCount > 0)
    {
        Ar.Serialize(const_cast<UTF8CHAR*>(Encoded.Get()), ByteCount);
    }
}

bool HasValidTypeSnapshot(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    return Checkpoint.TypeSnapshot == FGirlSaviorExpeditionTypeSnapshot{}
        || (Checkpoint.RecordVersion >= FGirlSaviorExpeditionCheckpoint::TypeSnapshotRecordVersion
            && Checkpoint.TypeSnapshot.IsValid());
}

void Transfer(FArchive& Ar, FName& Name)
{
    FString Spelling = Ar.IsSaving() && !Name.IsNone() ? Name.ToString() : FString();
    TransferBoundedText(Ar, Spelling, MaxNameBytes);
    if (Ar.IsLoading() && !Ar.IsError())
    {
        if (Spelling.Len() >= NAME_SIZE)
        {
            Ar.SetError();
            return;
        }
        Name = Spelling.IsEmpty() ? NAME_None : FName(*Spelling);
    }
}

void Transfer(FArchive& Ar, FSoftObjectPath& Path)
{
    if (!Path.GetSubPathString().IsEmpty())
    {
        Ar.SetError();
        return;
    }
    FName Package = Path.GetLongPackageFName();
    FName Asset = Path.GetAssetFName();
    Transfer(Ar, Package);
    Transfer(Ar, Asset);
    if (Ar.IsLoading() && !Ar.IsError())
    {
        if (Package.IsNone() != Asset.IsNone())
        {
            Ar.SetError();
            return;
        }
        Path = FSoftObjectPath(FTopLevelAssetPath(Package, Asset));
    }
}

void Transfer(FArchive& Ar, FGirlSaviorRoomOpeningRef& Value);
void Transfer(FArchive& Ar, FGirlSaviorMaterialAward& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionObjectiveSnapshot& Value);
void Transfer(FArchive& Ar, FGirlSaviorExperienceTotals& Value);
void Transfer(FArchive& Ar, FGirlSaviorExperienceRules& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionExperienceReceipt& Value);
void Transfer(FArchive& Ar, FGirlSaviorRunFind& Value);
void Transfer(FArchive& Ar, FGirlSaviorRunBagState& Value);
void Transfer(FArchive& Ar, FGirlSaviorRoomLootState& Value);
void Transfer(FArchive& Ar, FGirlSaviorRunCacheState& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointMarker& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointWaveSettings& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointRoom& Value, int32 MaximumOpenings);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointConnection& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointRoomSource& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointPuzzle& Value);
void Transfer(FArchive& Ar, FGirlSaviorRuntimeExpeditionSpur& Value);
void Transfer(FArchive& Ar, FGirlSaviorRuntimeCheckpointRoomBinding& Value);
void Transfer(FArchive& Ar, FGirlSaviorRuntimeCheckpointSideContent& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointWeapon& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointLaunch& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointHero& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointAttack& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointEnemy& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointWaveMember& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointProjectile& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointSupportSlow& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointSupportTurret& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointSupportSlot& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointCampfire& Value);
void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointUpgrades& Value);

template <typename ValueType, typename... TransferArgs>
void Transfer(FArchive& Ar, TArray<ValueType>& Values, int32 Maximum, TransferArgs... Args)
{
    int32 Count = Values.Num();
    if (!TransferCount(Ar, Count, Maximum))
    {
        return;
    }
    if (Ar.IsLoading())
    {
        Values.Reset();
        for (int32 Index = 0; Index < Count && !Ar.IsError(); ++Index)
        {
            Transfer(Ar, Values.AddDefaulted_GetRef(), Args...);
        }
        return;
    }
    for (ValueType& Value : Values)
    {
        Transfer(Ar, Value, Args...);
    }
}

void Transfer(FArchive& Ar, TSet<FName>& Values, int32 Maximum)
{
    if (Ar.IsLoading())
    {
        TArray<FName> SortedIds;
        Transfer(Ar, SortedIds, Maximum);
        Values.Reset();
        for (FName Id : SortedIds)
        {
            Values.Add(Id);
        }
        if (Values.Num() != SortedIds.Num())
        {
            Ar.SetError();
        }
        return;
    }

    TArray<FName> SortedIds = Values.Array();
    SortedIds.Sort(FNameLexicalLess());
    Transfer(Ar, SortedIds, Maximum);
}

template <typename KeyType, typename ValueType>
void Transfer(FArchive& Ar, TMap<KeyType, ValueType>& Values, int32 Maximum)
{
    int32 Count = Values.Num();
    if (!TransferCount(Ar, Count, Maximum))
    {
        return;
    }
    if (Ar.IsLoading())
    {
        Values.Reset();
        for (int32 Index = 0; Index < Count && !Ar.IsError(); ++Index)
        {
            KeyType Key{};
            ValueType Value{};
            Transfer(Ar, Key);
            Transfer(Ar, Value);
            if (Values.Contains(Key))
            {
                Ar.SetError();
                return;
            }
            Values.Add(MoveTemp(Key), MoveTemp(Value));
        }
        return;
    }
    TArray<KeyType> SortedKeys;
    Values.GetKeys(SortedKeys);
    if constexpr (std::is_same_v<KeyType, FName>)
    {
        SortedKeys.Sort(FNameLexicalLess());
    }
    else
    {
        SortedKeys.Sort();
    }
    for (KeyType Key : SortedKeys)
    {
        Transfer(Ar, Key);
        Transfer(Ar, Values.FindChecked(Key));
    }
}

void Transfer(FArchive& Ar, FGirlSaviorRoomOpeningRef& Value)
{
    Transfer(Ar, Value.RoomInstanceId);
    Transfer(Ar, Value.OpeningId);
}

void Transfer(FArchive& Ar, FGirlSaviorMaterialAward& Value)
{
    Transfer(Ar, Value.MaterialId);
    Transfer(Ar, Value.Count);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionObjectiveSnapshot& Value)
{
    Transfer(Ar, Value.ObjectiveId);
    Transfer(Ar, Value.Kind);
    Transfer(Ar, Value.bCompleted);
    Transfer(Ar, Value.CurrentCount);
    Transfer(Ar, Value.TargetCount);
}

void Transfer(FArchive& Ar, FGirlSaviorExperienceTotals& Value)
{
    Transfer(Ar, Value.EnemyExperience);
    Transfer(Ar, Value.ObjectiveExperience);
}

void Transfer(FArchive& Ar, FGirlSaviorExperienceRules& Value)
{
    Transfer(Ar, Value.ExperiencePerLevel);
    Transfer(Ar, Value.MaximumLevel);
    Transfer(Ar, Value.ExperiencePerEnemy);
    Transfer(Ar, Value.ExperiencePerObjective);
    Transfer(Ar, Value.RankUnlockLevels, MaxExperienceRanks);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionExperienceReceipt& Value)
{
    Transfer(Ar, Value.bHasExperience);
    Transfer(Ar, Value.StartingExperience);
    Transfer(Ar, Value.EarnedExperience);
    Transfer(Ar, Value.Rules);
}

void Transfer(FArchive& Ar, FGirlSaviorRunFind& Value)
{
    Transfer(Ar, Value.FindInstanceId);
    Transfer(Ar, Value.FindKind);
    Transfer(Ar, Value.DefinitionId);
    Transfer(Ar, Value.SourceId);
}

void Transfer(FArchive& Ar, FGirlSaviorRunBagState& Value)
{
    Transfer(Ar, Value.MaterialCounts, MaxMaterials);
    Transfer(Ar, Value.IndividualFinds, MaxFinds);
}

void Transfer(FArchive& Ar, FGirlSaviorRoomLootState& Value)
{
    Transfer(Ar, Value.CreditedOrdinaryKills);
    Transfer(Ar, Value.KillsByRole, MaxOrdinaryRoles);
    Transfer(Ar, Value.OrdinaryUnitsAwarded);
}

void Transfer(FArchive& Ar, FGirlSaviorRunCacheState& Value)
{
    Transfer(Ar, Value.ResolvedAwards, MaxAwards);
    Transfer(Ar, Value.bOpened);
}

void Transfer(FArchive& Ar, FGirlSaviorRunLootSnapshot& Value, int32 MaxRoomRows)
{
    Transfer(Ar, Value.RunId);
    Transfer(Ar, Value.MissionId);
    Transfer(Ar, Value.Bag);
    Transfer(Ar, Value.CombatByRoom, MaxRoomRows);
    Transfer(Ar, Value.Caches, MaxSources);
    Transfer(Ar, Value.AppliedRescueObjectiveId);
    Transfer(Ar, Value.AppliedHuntEliteId);
    Transfer(Ar, Value.AppliedHuntObjectiveId);
    Transfer(Ar, Value.UnlockedPuzzleCacheId);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointMarker& Value)
{
    Transfer(Ar, Value.RoomId);
    Transfer(Ar, Value.MarkerId);
    Transfer(Ar, Value.DisplayLabelKey);
    Transfer(Ar, Value.ConnectionId);
    Transfer(Ar, Value.OpeningId);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointWaveSettings& Value)
{
    Transfer(Ar, Value.TargetCount);
    Transfer(Ar, Value.RefillThreshold);
    Transfer(Ar, Value.IntervalSeconds);
    Transfer(Ar, Value.MaximumGroupSize);
    Transfer(Ar, Value.ContentTier);
    Transfer(Ar, Value.EnemyHealthScale);
    Transfer(Ar, Value.EnemyDamageScale);
    Transfer(Ar, Value.ClosedGateApproaches);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointRoom& Value, int32 MaximumOpenings)
{
    Transfer(Ar, Value.RoomId);
    Transfer(Ar, Value.bVisited);
    Transfer(Ar, Value.bEntryCheckpointHandled);
    Transfer(Ar, Value.bEntryCheckpointSuppressed);
    Transfer(Ar, Value.TemplateId);
    Transfer(Ar, Value.VariantId);
    Transfer(Ar, Value.RoleId);
    Transfer(Ar, Value.ObjectiveId);
    Transfer(Ar, Value.GridCenter);
    Transfer(Ar, Value.YawQuarterTurns);
    Transfer(Ar, Value.bRiskBranch);
    Transfer(Ar, Value.WaveProfile);
    Transfer(Ar, Value.ActiveRescueWaveProfile);
    Transfer(Ar, Value.ActiveOpeningIds, MaximumOpenings);
    Transfer(Ar, Value.WaveSettings);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointConnection& Value)
{
    Transfer(Ar, Value.ConnectionId);
    Transfer(Ar, Value.First);
    Transfer(Ar, Value.Second);
    Transfer(Ar, Value.InsertKind);
    Transfer(Ar, Value.GatePurpose);
    Transfer(Ar, Value.bGateOpen);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointRoomSource& Value)
{
    Transfer(Ar, Value.RoomId);
    Transfer(Ar, Value.Kind);
    Transfer(Ar, Value.SourceId);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointPuzzle& Value)
{
    Transfer(Ar, Value.RoomId);
    Transfer(Ar, Value.PuzzleId);
    Transfer(Ar, Value.FamilyId);
    Transfer(Ar, Value.VariantId);
    Transfer(Ar, Value.GateConnectionId);
    Transfer(Ar, Value.CacheId);
    Transfer(Ar, Value.Role);
    Transfer(Ar, Value.Tier);
    Transfer(Ar, Value.Definition);
    Transfer(Ar, Value.InputOrder, MaxPuzzleInputs);
    Transfer(Ar, Value.Awards, MaxAwards);
    Transfer(Ar, Value.ErrorCount);
    Transfer(Ar, Value.bHintUnlocked);
    Transfer(Ar, Value.bRequestRead);
    Transfer(Ar, Value.bSolved);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointAssembly& Value, int32 MaximumWallCaps)
{
    Transfer(Ar, Value.Catalog);
    Transfer(Ar, Value.CatalogRevision);
    Transfer(Ar, Value.AlgorithmRevision);
    Transfer(Ar, Value.bAuthoredFallback);
    Transfer(Ar, Value.Seed);
    Transfer(Ar, Value.ShapeId);
    Transfer(Ar, Value.GridStepCm);
    Transfer(Ar, Value.RequestedPathLength);
    Transfer(Ar, Value.PathLength);
    Transfer(Ar, Value.SecondBranchRoomCount);
    Transfer(Ar, Value.bPocketRequested);
    Transfer(Ar, Value.bHasPocket);
    Transfer(Ar, Value.EntryMarkerId);
    Transfer(Ar, Value.EntryConnectionId);
    Transfer(Ar, Value.EntryOpening);
    Transfer(Ar, Value.WallCaps, MaximumWallCaps);
    Transfer(Ar, Value.Profile);
    Transfer(Ar, Value.HeroLevel);
    Transfer(Ar, Value.UnlockedWeaponCount);
    Transfer(Ar, Value.RescuedHeroineCount);
    Transfer(Ar, Value.WeaponRankSum);
    Transfer(Ar, Value.SupportRankSum);
    Transfer(Ar, Value.PassiveRankSum);
    Transfer(Ar, Value.MissionMultiplier);
    Transfer(Ar, Value.ProgressFraction);
    Transfer(Ar, Value.DifficultyBudget);
    Transfer(Ar, Value.NormalizedDifficulty);
    Transfer(Ar, Value.BasePathLength);
    Transfer(Ar, Value.UnlockIds, MaxSources);
    Transfer(Ar, Value.KnownThreatIds, MaxSources);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointRoute& Value)
{
    const bool bRuntime = Value.IsRuntimeGenerated();
    Transfer(Ar, Value.Revision);
    Transfer(Ar, Value.BindingSignature);
    Transfer(Ar, Value.Rooms, bRuntime ? MaxRuntimeRooms : MaxRooms,
        bRuntime ? FRuntimeRoute::MaxDeclaredOpeningsPerRoom : MaxOpenings);
    Transfer(Ar, Value.Connections, bRuntime ? MaxRuntimeRooms : MaxConnections);
    Transfer(Ar, Value.Sources, MaxSources);
    Transfer(Ar, Value.ConsumedSources, MaxSources);
    Transfer(Ar, Value.RescuePhase);
    Transfer(Ar, Value.Assembly, bRuntime ? FRuntimeRoute::MaxWallCaps : MaxConnections);
    Transfer(Ar, Value.Puzzle);
}

void Transfer(FArchive& Ar, FGirlSaviorRuntimeExpeditionSpur& Value)
{
    Transfer(Ar, Value.HostRoomId);
    Transfer(Ar, Value.RoomIds, MaxRuntimeRooms);
}

void Transfer(FArchive& Ar, FGirlSaviorRuntimeCheckpointRoomBinding& Value)
{
    Transfer(Ar, Value.RoomId);
    Transfer(Ar, Value.SourceId);
    Transfer(Ar, Value.ModuleClass);
    Transfer(Ar, Value.ModuleGeometrySignature);
}

void Transfer(FArchive& Ar, FGirlSaviorRuntimeCheckpointSideContent& Value)
{
    Transfer(Ar, Value.RoomId);
    Transfer(Ar, Value.SourceId);
    Transfer(Ar, Value.FamilyId);
    Transfer(Ar, Value.VariantId);
    Transfer(Ar, Value.Definition);
    Transfer(Ar, Value.RewardCacheId);
    Transfer(Ar, Value.Kind);
    Transfer(Ar, Value.Phase);
    Transfer(Ar, Value.bRewardClaimed);
    Transfer(Ar, Value.MechanismStateId);
    Transfer(Ar, Value.PhaseRemainingSeconds);
    // Keep the byte layout of previously shipped trap families unchanged.
    if (Value.FamilyId == TEXT("RollingBoulder")) { Transfer(Ar, Value.BoulderContacts, 128); }
}

void Transfer(FArchive& Ar, FRuntimeRoute& Value)
{
    Transfer(Ar, Value.ProfileId);
    Transfer(Ar, Value.ProfileRevision);
    Transfer(Ar, Value.RegionId);
    Transfer(Ar, Value.Mode);
    Transfer(Ar, Value.ArchClass);
    Transfer(Ar, Value.GateClass);
    Transfer(Ar, Value.WallCapClass);
    Transfer(Ar, Value.PrimaryPath, MaxRuntimeRooms);
    Transfer(Ar, Value.AlternatePath, MaxRuntimeRooms);
    Transfer(Ar, Value.Spurs, FRuntimeRoute::MaxSpurs);
    Transfer(Ar, Value.OrderedMilestoneSourceIds, MaxRuntimeRooms);
    Transfer(Ar, Value.StartSourceId);
    Transfer(Ar, Value.EarlyExitSourceId);
    Transfer(Ar, Value.ObjectiveSourceId);
    Transfer(Ar, Value.FinalExitSourceId);
    Transfer(Ar, Value.FinalGateId);
    Transfer(Ar, Value.RoomBindings, MaxRuntimeRooms);
    Transfer(Ar, Value.Puzzles, FRuntimeRoute::MaxPuzzles);
    for (auto& Puzzle : Value.Puzzles)
    {
        Transfer(Ar, Puzzle.bHintRevealed);
        if (Value.ProfileRevision >= 4) { Ar << Puzzle.SwitchMask; }
    }
    Transfer(Ar, Value.SideContent, FRuntimeRoute::MaxSideContent);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointWeapon& Value)
{
    Transfer(Ar, Value.WeaponId);
    Transfer(Ar, Value.DamagePerProjectile);
    Transfer(Ar, Value.ShotsPerSecond);
    Transfer(Ar, Value.ProjectileRadiusCm);
    Transfer(Ar, Value.ProjectileSpeedCmPerSecond);
    Transfer(Ar, Value.FullDamageDistanceCm);
    Transfer(Ar, Value.MaxDistanceCm);
    Transfer(Ar, Value.ProjectileCount);
    Transfer(Ar, Value.PelletStepDegrees);
    Transfer(Ar, Value.TightShotCount);
    Transfer(Ar, Value.TightSpreadDegrees);
    Transfer(Ar, Value.SustainedSpreadDegrees);
    Transfer(Ar, Value.SpreadResetSeconds);
    Transfer(Ar, Value.FireCooldownSeconds);
    Transfer(Ar, Value.ShotsInBurst);
    Transfer(Ar, Value.SpreadResetRemainingSeconds);
    Transfer(Ar, Value.RandomSeed);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointLaunch& Value)
{
    Transfer(Ar, Value.MissionDefinition);
    Transfer(Ar, Value.WeaponTable);
    Transfer(Ar, Value.MaximumHealthMultiplier);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointHero& Value)
{
    Transfer(Ar, Value.Health);
    Transfer(Ar, Value.MaximumHealth);
    Transfer(Ar, Value.BaseBarrier);
    Transfer(Ar, Value.MaximumBaseBarrier);
    Transfer(Ar, Value.DashCooldownSeconds);
    Transfer(Ar, Value.DashProtectionSeconds);
    Transfer(Ar, Value.DashRemainingSeconds);
    Transfer(Ar, Value.DashDirection);
    Transfer(Ar, Value.ActiveWeaponSlot);
    Transfer(Ar, Value.WeaponSlots, FGirlSaviorWeaponLoadout::SlotCount);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointAttack& Value)
{
    Transfer(Ar, Value.AttackId);
    Transfer(Ar, Value.Phase);
    Transfer(Ar, Value.EliteAttack);
    Transfer(Ar, Value.PhaseRemainingSeconds);
    Transfer(Ar, Value.Origin);
    Transfer(Ar, Value.Direction);
    Transfer(Ar, Value.FloorStart);
    Transfer(Ar, Value.FloorEnd);
    Transfer(Ar, Value.ChargeDistanceCm);
    Transfer(Ar, Value.CrestDistanceCm);
    Transfer(Ar, Value.FloorPolygon, MaxAttackVertices);
    Transfer(Ar, Value.EliteWarningLines, MaxAttackVertices);
    Transfer(Ar, Value.bLocked);
    Transfer(Ar, Value.bContactApplied);
    Transfer(Ar, Value.bHoldsDangerousAttackSlot);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointEnemy& Value)
{
    Transfer(Ar, Value.EnemyId);
    Transfer(Ar, Value.RoomId);
    Transfer(Ar, Value.AuthoredSourceId);
    Transfer(Ar, Value.WaveGroupId);
    Transfer(Ar, Value.WaveMemberIndex);
    Transfer(Ar, Value.RegistrationOrder);
    Transfer(Ar, Value.Role);
    Transfer(Ar, Value.Definition);
    Transfer(Ar, Value.Location);
    Transfer(Ar, Value.Rotation);
    Transfer(Ar, Value.Health);
    Transfer(Ar, Value.MaximumHealth);
    Transfer(Ar, Value.Attack);
    if (Value.Role == EGirlSaviorEnemyRole::RiftWeaver)
    {
        Transfer(Ar, Value.SeamCooldown);
        Transfer(Ar, Value.StepCooldown);
        Transfer(Ar, Value.RiftRecovery);
        Transfer(Ar, Value.StepWindup);
        Transfer(Ar, Value.RiftExit);
    }
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointWaveMember& Value)
{
    Transfer(Ar, Value.Role);
    Transfer(Ar, Value.PlacementId);
    Transfer(Ar, Value.Location);
    Transfer(Ar, Value.Rotation);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointWave& Value, int32 MaxRoomRows)
{
    Transfer(Ar, Value.PressureRoomId);
    Transfer(Ar, Value.LastApproachId);
    Transfer(Ar, Value.NextGroupId);
    Transfer(Ar, Value.RandomSeed);
    Transfer(Ar, Value.GroupsCommitted);
    Transfer(Ar, Value.GroupsRetired);
    Transfer(Ar, Value.LastCommitAgeSeconds);
    Transfer(Ar, Value.NextQueryDelaySeconds);
    Transfer(Ar, Value.ServedIntroductionRoomIds, MaxRoomRows);
    Transfer(Ar, Value.PendingGroupId);
    Transfer(Ar, Value.PendingRoomId);
    Transfer(Ar, Value.PendingEntranceId);
    Transfer(Ar, Value.PendingProfile);
    Transfer(Ar, Value.PendingDelaySeconds);
    Transfer(Ar, Value.PendingMembers, MaxWaveMembers);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointProjectile& Value)
{
    Transfer(Ar, Value.ProjectileId);
    Transfer(Ar, Value.AttackId);
    Transfer(Ar, Value.ShotGroupId);
    Transfer(Ar, Value.SourceId);
    Transfer(Ar, Value.WeaponId);
    Transfer(Ar, Value.OwnerEnemyId);
    Transfer(Ar, Value.ProjectileClass);
    Transfer(Ar, Value.Faction);
    Transfer(Ar, Value.Delivery);
    Transfer(Ar, Value.Location);
    Transfer(Ar, Value.Direction);
    Transfer(Ar, Value.PhysicalDamage);
    Transfer(Ar, Value.MagicalDamage);
    Transfer(Ar, Value.RadiusCm);
    Transfer(Ar, Value.SpeedCmPerSecond);
    Transfer(Ar, Value.DistanceTraveledCm);
    Transfer(Ar, Value.FullDamageDistanceCm);
    Transfer(Ar, Value.MaxDistanceCm);
    Transfer(Ar, Value.RemainingLifetimeSeconds);
    Transfer(Ar, Value.bApplyDamageFalloff);
    Transfer(Ar, Value.bResolveClippedEndContact);
    Transfer(Ar, Value.bHoldsDangerousAttackSlot);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointCombat& Value, int32 MaxRoomRows)
{
    Transfer(Ar, Value.Enemies, MaxEnemies);
    Transfer(Ar, Value.DefeatedAuthoredSources, MaxSources);
    Transfer(Ar, Value.Projectiles, MaxProjectiles);
    Transfer(Ar, Value.Wave, MaxRoomRows);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointSupportSlow& Value)
{
    Transfer(Ar, Value.EnemyId);
    Transfer(Ar, Value.RemainingSeconds);
    Transfer(Ar, Value.SpeedMultiplier);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointSupportTurret& Value)
{
    Transfer(Ar, Value.RoomId);
    Transfer(Ar, Value.FloorLocation);
    Transfer(Ar, Value.NextShotIndex);
    Transfer(Ar, Value.NextShotDelaySeconds);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointSupportSlot& Value)
{
    Transfer(Ar, Value.HeroineId);
    Transfer(Ar, Value.ActiveAbilityId);
    Transfer(Ar, Value.PassiveAbilityId);
    Transfer(Ar, Value.ActiveRank);
    Transfer(Ar, Value.PassiveRank);
    Transfer(Ar, Value.Charges);
    Transfer(Ar, Value.Stacks);
    Transfer(Ar, Value.CooldownSeconds);
    Transfer(Ar, Value.SealReduction);
    Transfer(Ar, Value.SealRemainingSeconds);
    Transfer(Ar, Value.BarrierCapacity);
    Transfer(Ar, Value.BarrierAmount);
    Transfer(Ar, Value.BarrierRechargeRemainingSeconds);
    Transfer(Ar, Value.Slows, MaxEnemies);
    Transfer(Ar, Value.Turret);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointCampfire& Value)
{
    Transfer(Ar, Value.SourceId);
    Transfer(Ar, Value.RoomId);
    Transfer(Ar, Value.Phase);
    Transfer(Ar, Value.BurnRemainingSeconds);
    Transfer(Ar, Value.FadeRemainingSeconds);
}

void Transfer(FArchive& Ar, FGirlSaviorExpeditionCheckpointUpgrades& Value)
{
    Transfer(Ar, Value.Catalog);
    Transfer(Ar, Value.CatalogRevision);
    Transfer(Ar, Value.AcquiredCardIds, MaxSources);
    Transfer(Ar, Value.CheckedSourceIds, MaxSources);
    Transfer(Ar, Value.QueuedSourceIds, MaxSources);
    Transfer(Ar, Value.PendingSourceId);
    Transfer(Ar, Value.PendingCardIds, MaxOfferCards);
}

bool IsAssetPath(const FSoftObjectPath& Path, bool bAllowNull = false)
{
    if (Path.IsNull())
    {
        return bAllowNull;
    }
    const FTopLevelAssetPath& Asset = Path.GetAssetPath();
    return Path.IsValid() && Path.GetSubPathString().IsEmpty() && !Asset.GetAssetName().IsNone()
        && FPackageName::IsValidTextForLongPackageName(Asset.GetPackageName().ToString())
        && FName::IsValidXName(Asset.GetAssetName().ToString(), INVALID_OBJECTNAME_CHARACTERS);
}

template <typename NumberType>
bool IsNonnegative(NumberType Value)
{
    return FMath::IsFinite(Value) && Value >= 0;
}

bool IsPositive(double Value)
{
    return FMath::IsFinite(Value) && Value > 0;
}

bool IsUnitFraction(double Value)
{
    return IsNonnegative(Value) && Value <= 1.0;
}

bool IsKnownOrEmpty(const TSet<FName>& KnownIds, FName Id)
{
    return Id.IsNone() || KnownIds.Contains(Id);
}

bool HasValidIds(TConstArrayView<FName> Ids, int32 Maximum)
{
    if (Ids.Num() > Maximum)
    {
        return false;
    }

    TSet<FName> Seen;
    for (FName Id : Ids)
    {
        if (Id.IsNone() || Seen.Contains(Id))
        {
            return false;
        }
        Seen.Add(Id);
    }
    return true;
}

bool HasValidAwards(TConstArrayView<FGirlSaviorMaterialAward> Awards)
{
    return Awards.Num() <= MaxAwards && (Awards.IsEmpty() || GirlSavior::Rescue::AreCanonicalAwards(Awards));
}

bool HasValidGatheringCacheAwards(TConstArrayView<FGirlSaviorMaterialAward> Awards)
{
    if (Awards.Num() > MaxAwards) { return false; }
    // Resolved cache rows keep their authored order and may end with a random draw.
    TSet<FName> MaterialIds;
    for (const auto& Award : Awards)
    {
        if (Award.MaterialId.IsNone() || Award.Count <= 0 || MaterialIds.Contains(Award.MaterialId))
        {
            return false;
        }
        MaterialIds.Add(Award.MaterialId);
    }
    return true;
}

bool HasValidObjective(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const FGirlSaviorExpeditionObjectiveSnapshot& Objective = Checkpoint.Objective;
    EGirlSaviorExpeditionObjectiveKind ExpectedKind;
    bool bUsesCount = false;
    switch (Checkpoint.RunType)
    {
    case EGirlSaviorExpeditionResultRunType::Weapon:
        ExpectedKind = EGirlSaviorExpeditionObjectiveKind::WeaponPickup;
        break;
    case EGirlSaviorExpeditionResultRunType::ResourceReplay:
    case EGirlSaviorExpeditionResultRunType::CombatClear:
        ExpectedKind = EGirlSaviorExpeditionObjectiveKind::CombatClear;
        bUsesCount = true;
        break;
    case EGirlSaviorExpeditionResultRunType::HeroineRescue:
        ExpectedKind = EGirlSaviorExpeditionObjectiveKind::HeroineRescue;
        break;
    case EGirlSaviorExpeditionResultRunType::Hunt:
        ExpectedKind = EGirlSaviorExpeditionObjectiveKind::MarkedEliteDefeat;
        bUsesCount = true;
        if (Objective.TargetCount != 1)
        {
            return false;
        }
        break;
    case EGirlSaviorExpeditionResultRunType::ResourceGathering:
    case EGirlSaviorExpeditionResultRunType::Reconnaissance:
        ExpectedKind = Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering
            ? EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches
            : EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks;
        bUsesCount = true;
        if (Objective.TargetCount != 2)
        {
            return false;
        }
        break;
    default:
        return false;
    }

    if (Objective.ObjectiveId.IsNone() || Objective.Kind != ExpectedKind)
    {
        return false;
    }
    if (!bUsesCount)
    {
        return Objective.CurrentCount == INDEX_NONE && Objective.TargetCount == INDEX_NONE;
    }
    return Objective.CurrentCount >= 0 && Objective.TargetCount > 0 && Objective.CurrentCount <= Objective.TargetCount
        && Objective.bCompleted == (Objective.CurrentCount == Objective.TargetCount);
}

bool HasValidTrigger(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto& Marker = Checkpoint.Marker;
    const bool bHasDirectionalMarker = !Marker.ConnectionId.IsNone() && !Marker.OpeningId.IsNone();
    if (Marker.RoomId.IsNone() || Marker.MarkerId.IsNone() || Marker.DisplayLabelKey.IsNone()
        || Marker.ConnectionId.IsNone() != Marker.OpeningId.IsNone()
        || bHasDirectionalMarker != (Checkpoint.Trigger == EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry
            || Checkpoint.Trigger == EGirlSaviorExpeditionCheckpointTrigger::SideChallengeUpdated))
    {
        return false;
    }

    switch (Checkpoint.Trigger)
    {
    case EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch:
        return !Checkpoint.Objective.bCompleted;
    case EGirlSaviorExpeditionCheckpointTrigger::SideChallengeUpdated:
        return Checkpoint.Route.IsRuntimeGenerated() && Checkpoint.Route.Runtime.ProfileRevision >= 4
            && ((Checkpoint.Route.Runtime.PrimaryPath.Contains(Marker.RoomId)
                && Checkpoint.Route.Runtime.SideContent.ContainsByPredicate([&Marker](const auto& Side)
                {
                    return Side.RoomId == Marker.RoomId
                        && (Side.FamilyId == TEXT("BetrayingFloor") || Side.FamilyId == TEXT("StickySlime")
                            || Side.FamilyId == TEXT("SlipperyFloor") || Side.FamilyId == TEXT("DuckCurse") || Side.FamilyId == TEXT("RollingBoulder"))
                        && Side.Kind == EGirlSaviorRuntimeCheckpointSideContentKind::Trap
                        && Side.VariantId.ToString().EndsWith(TEXT(".Trial"))
                        && (Side.bRewardClaimed || AGirlSaviorRollingBoulder::HasEarnedMovingReward(Side)
                            || ((Side.FamilyId == TEXT("StickySlime") || Side.FamilyId == TEXT("SlipperyFloor") || Side.FamilyId == TEXT("DuckCurse") || Side.FamilyId == TEXT("RollingBoulder"))
                            && Side.Phase == EGirlSaviorRuntimeCheckpointSideContentPhase::Resolved));
                }))
                || Checkpoint.Route.Runtime.Spurs.ContainsByPredicate([&Marker](const auto& Spur)
                { return !Spur.RoomIds.IsEmpty() && Spur.RoomIds.Last() == Marker.RoomId; })
                || (Checkpoint.Route.Runtime.PrimaryPath.Contains(Marker.RoomId)
                    && Checkpoint.Route.Runtime.Puzzles.ContainsByPredicate([&Marker](const auto& Puzzle)
                    {
                        if (Puzzle.RoomId != Marker.RoomId) { return false; }
                        if (Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Blocking)
                        {
                            return Puzzle.FamilyId == TEXT("RunawayKey") && Puzzle.SwitchMask == 1
                                && Puzzle.GateConnectionId != Marker.ConnectionId;
                        }
                        return Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Side
                            && Puzzle.VariantId.ToString().StartsWith(TEXT("Runtime.Transit."));
                    })));
    case EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry:
        return true;
    case EGirlSaviorExpeditionCheckpointTrigger::BeforeRescueActivation:
        return Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::HeroineRescue && !Checkpoint.Objective.bCompleted;
    case EGirlSaviorExpeditionCheckpointTrigger::ObjectiveCompleted:
        return Checkpoint.Objective.bCompleted;
    case EGirlSaviorExpeditionCheckpointTrigger::ReconnaissanceLandmarkActivated:
        return Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::Reconnaissance
            && Checkpoint.Objective.CurrentCount == 1;
    case EGirlSaviorExpeditionCheckpointTrigger::PersonalRequestItemCollected:
        return Checkpoint.Launch.PersonalRequestId == GirlSavior::ExpeditionRequests::LioraCopperRingId
            && Marker.MarkerId == GirlSavior::ExpeditionRequests::LioraCopperRingSourceId
            && Checkpoint.Loot.Bag.IndividualFinds.Contains(
                GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(Checkpoint.RunId));
    default:
        return false;
    }
}

bool HasValidResourceGatheringState(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto& Loot = Checkpoint.Loot;
    const auto& Awards = Checkpoint.ResourceGatheringObjectiveAwards;
    const FName EarlyCacheId = Checkpoint.ResourceGatheringEarlyTargetCacheId;
    const FName SharedCacheId = Checkpoint.ResourceGatheringSharedTargetCacheId;
    const FName FinalCacheId = Checkpoint.ResourceGatheringFinalCacheId;
    const FName FinalGateId = Checkpoint.ResourceGatheringFinalGateId;
    if (Checkpoint.RunType != EGirlSaviorExpeditionResultRunType::ResourceGathering)
    {
        return EarlyCacheId.IsNone() && SharedCacheId.IsNone() && FinalCacheId.IsNone() && FinalGateId.IsNone()
            && Loot.AppliedResourceGatheringObjectiveId.IsNone() && Awards.IsEmpty();
    }

    const auto& Objective = Checkpoint.Objective;
    const auto* EarlyCache = Loot.Caches.Find(EarlyCacheId);
    const auto* SharedCache = Loot.Caches.Find(SharedCacheId);
    const auto* FinalCache = Loot.Caches.Find(FinalCacheId);
    const auto* FinalGate = Checkpoint.Route.Connections.FindByPredicate(
        [FinalGateId](const auto& Connection) { return Connection.ConnectionId == FinalGateId; });
    using FTrigger = EGirlSaviorExpeditionCheckpointTrigger;
    return Checkpoint.RecordVersion >= FGirlSaviorExpeditionCheckpoint::ResourceGatheringRecordVersion
        && !EarlyCacheId.IsNone() && !SharedCacheId.IsNone() && !FinalCacheId.IsNone() && !FinalGateId.IsNone()
        && EarlyCacheId != SharedCacheId && EarlyCacheId != FinalCacheId && SharedCacheId != FinalCacheId
        && EarlyCache && EarlyCache->bOpened == (Objective.CurrentCount >= 1)
        && SharedCache && SharedCache->bOpened == Objective.bCompleted
        && FinalCache && (!FinalCache->bOpened || (Objective.bCompleted && Checkpoint.Trigger != FTrigger::ObjectiveCompleted))
        && FinalGate && FinalGate->InsertKind == EGirlSaviorRoomInsert::Gate
        && FinalGate->GatePurpose == EGirlSaviorExpeditionGatePurpose::Objective
        && FinalGate->bGateOpen == Objective.bCompleted
        && (Checkpoint.Trigger != FTrigger::InitialLaunch || Objective.CurrentCount == 0)
        && Loot.AppliedResourceGatheringObjectiveId == (Objective.bCompleted ? Objective.ObjectiveId : NAME_None)
        && Awards.IsEmpty() != Objective.bCompleted && HasValidAwards(Awards);
}

bool HasValidReconnaissanceState(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto& Survey = Checkpoint.Reconnaissance;
    const FName FinalGateId = Checkpoint.ReconnaissanceFinalGateId;
    if (Checkpoint.RunType != EGirlSaviorExpeditionResultRunType::Reconnaissance)
    {
        return Survey == FGirlSaviorReconnaissanceSpec{} && FinalGateId.IsNone();
    }

    const auto& Objective = Checkpoint.Objective;
    if (Checkpoint.RecordVersion < FGirlSaviorExpeditionCheckpoint::ReconnaissanceRecordVersion
        || Survey.ObjectiveId.IsNone() || Survey.FirstLandmarkId.IsNone() || Survey.SecondLandmarkId.IsNone()
        || (Survey.TargetRegionId.IsNone() != Survey.MapFindInstanceId.IsNone())
        || Objective.ObjectiveId != Survey.ObjectiveId || !Checkpoint.Launch.RewardWeaponId.IsNone())
    {
        return false;
    }

    TSet<FName> SeenIds{Checkpoint.MissionId};
    for (const FName Id : {Survey.TargetRegionId, Survey.ObjectiveId, Survey.FirstLandmarkId,
        Survey.SecondLandmarkId, Survey.MapFindInstanceId})
    {
        if (Id.IsNone() && Survey.TargetRegionId.IsNone()) continue;
        if (!GirlSavior::ExpeditionUpgrades::IsStableUpgradeId(Id) || SeenIds.Contains(Id))
        {
            return false;
        }
        SeenIds.Add(Id);
    }

    const auto* FinalGate = Checkpoint.Route.Connections.FindByPredicate(
        [FinalGateId](const auto& Connection) { return Connection.ConnectionId == FinalGateId; });
    if (FinalGateId.IsNone() || !FinalGate || FinalGate->InsertKind != EGirlSaviorRoomInsert::Gate
        || FinalGate->GatePurpose != EGirlSaviorExpeditionGatePurpose::Objective
        || FinalGate->bGateOpen != Objective.bCompleted)
    {
        return false;
    }

    using FTrigger = EGirlSaviorExpeditionCheckpointTrigger;
    switch (Checkpoint.Trigger)
    {
    case FTrigger::InitialLaunch:
        return Objective.CurrentCount == 0;
    case FTrigger::ReconnaissanceLandmarkActivated:
        return Checkpoint.Marker.MarkerId == Survey.FirstLandmarkId;
    case FTrigger::ObjectiveCompleted:
        return Checkpoint.Marker.MarkerId == Survey.SecondLandmarkId;
    case FTrigger::SideChallengeUpdated:
    case FTrigger::FirstRoomEntry:
        return true;
    default:
        return false;
    }
}

bool HasValidLoot(const FGirlSaviorExpeditionCheckpoint& Checkpoint, const TSet<FName>& RoomIds)
{
    const auto& Loot = Checkpoint.Loot;
    const auto& Bag = Loot.Bag;
    const bool bGathering = Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering;
    const bool bCompletedRescue = Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::HeroineRescue
        && Checkpoint.Objective.bCompleted;
    const bool bCompletedHunt = Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::Hunt
        && Checkpoint.Objective.bCompleted;
    const bool bCompletedWeaponPickup = Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::Weapon
        && Checkpoint.Objective.bCompleted;
    const bool bCompletedReconnaissance = Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::Reconnaissance
        && Checkpoint.Objective.bCompleted && !Checkpoint.Reconnaissance.TargetRegionId.IsNone();
    const int32 ObjectiveFindCount = int32(bCompletedWeaponPickup || bCompletedReconnaissance);
    const auto RingFind = GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(Checkpoint.RunId);
    int32 RequestFindCount = 0;
    if (!Checkpoint.Launch.PersonalRequestId.IsNone())
        for (const auto& Find : Bag.IndividualFinds) RequestFindCount += int32(Find == RingFind);

    if (Loot.RunId != Checkpoint.RunId || Loot.MissionId != Checkpoint.MissionId
        || Bag.MaterialCounts.Num() > MaxMaterials
        || Bag.IndividualFinds.Num() != ObjectiveFindCount + RequestFindCount
        || RequestFindCount > 1
        || (Checkpoint.Trigger == EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch && RequestFindCount != 0)
        || Loot.CombatByRoom.Num() > RoomIds.Num() || Loot.Caches.Num() > MaxSources
        || Loot.AppliedRescueObjectiveId != (bCompletedRescue ? Checkpoint.Objective.ObjectiveId : NAME_None)
        || Loot.AppliedHuntEliteId != (bCompletedHunt ? Checkpoint.Objective.ObjectiveId : NAME_None)
        || Loot.AppliedHuntObjectiveId != Loot.AppliedHuntEliteId
        || Checkpoint.RescueObjectiveAwards.IsEmpty() == bCompletedRescue
        || !HasValidAwards(Checkpoint.RescueObjectiveAwards) || !HasValidResourceGatheringState(Checkpoint))
    {
        return false;
    }

    for (const auto& Entry : Bag.MaterialCounts)
    {
        if (Entry.Key.IsNone() || Entry.Value <= 0)
        {
            return false;
        }
    }
    for (const auto& Find : Bag.IndividualFinds)
    {
        if (RequestFindCount && Find == RingFind) continue;
        if (bCompletedReconnaissance)
        {
            if (Find != Checkpoint.Reconnaissance.MakeRegionMapFind(Checkpoint.RunId))
            {
                return false;
            }
        }
        else if (!bCompletedWeaponPickup || !Find.FindInstanceId.IsValid() || Find.FindKind != EGirlSaviorRunFindKind::Weapon
            || Find.DefinitionId.IsNone() || Find.SourceId.IsNone()
            || (Checkpoint.Combat.bHasRuntimeState && Checkpoint.Route.IsRuntimeGenerated()
                && (Find.DefinitionId != Checkpoint.Launch.RewardWeaponId
                    || !Checkpoint.Route.Sources.ContainsByPredicate([&Find](const auto& Source)
                    {
                        return Source.Kind == TEXT("WeaponPickup") && Source.SourceId == Find.SourceId;
                    }))))
        {
            return false;
        }
    }

    // The trusted loot owner resolves combat material identity and verifies all award definitions on readmission.
    TMap<FName, int64> KnownAwards;
    for (const auto& Entry : Loot.Caches)
    {
        if (Entry.Key.IsNone() || !(bGathering ? HasValidGatheringCacheAwards(Entry.Value.ResolvedAwards)
            : HasValidAwards(Entry.Value.ResolvedAwards)))
        {
            return false;
        }
        if (Entry.Value.bOpened)
        {
            for (const auto& Award : Entry.Value.ResolvedAwards)
            {
                KnownAwards.FindOrAdd(Award.MaterialId) += Award.Count;
            }
        }
    }
    for (const auto& Award : Checkpoint.RescueObjectiveAwards)
    {
        KnownAwards.FindOrAdd(Award.MaterialId) += Award.Count;
    }
    for (const auto& Award : Checkpoint.ResourceGatheringObjectiveAwards)
    {
        KnownAwards.FindOrAdd(Award.MaterialId) += Award.Count;
    }
    if (Checkpoint.DepositedMaterials.Num() > MaxMaterials) { return false; }
    TMap<FName, int64> Collected;
    for (const auto& Entry : Checkpoint.DepositedMaterials)
    {
        if (Entry.Key.IsNone() || Entry.Value <= 0) { return false; }
        Collected.Add(Entry.Key, Entry.Value);
    }
    for (const auto& Entry : Bag.MaterialCounts) { Collected.FindOrAdd(Entry.Key) += Entry.Value; }
    for (const auto& Entry : KnownAwards)
    {
        if (Entry.Value > Collected.FindRef(Entry.Key))
        {
            return false;
        }
    }
    int64 CombatAwardedUnits = 0;
    for (const auto& Entry : Loot.CombatByRoom)
    {
        const auto& Combat = Entry.Value;
        if (!RoomIds.Contains(Entry.Key) || Combat.CreditedOrdinaryKills <= 0
            || Combat.KillsByRole.Num() > MaxOrdinaryRoles || Combat.OrdinaryUnitsAwarded < 0
            || Combat.OrdinaryUnitsAwarded > Combat.CreditedOrdinaryKills)
        {
            return false;
        }
        int64 CreditedKills = 0;
        for (const auto& RoleCount : Combat.KillsByRole)
        {
            if (!IsWaveEnemyRole(RoleCount.Key) || RoleCount.Value <= 0)
            {
                return false;
            }
            CreditedKills += RoleCount.Value;
        }
        if (CreditedKills != Combat.CreditedOrdinaryKills)
        {
            return false;
        }
        CombatAwardedUnits += Combat.OrdinaryUnitsAwarded;
    }
    if (!bGathering)
    {
        return true;
    }
    int32 CombatMaterialKinds = 0;
    int64 BagCombatUnits = 0;
    for (const auto& Entry : Collected)
    {
        const int64 CombatUnits = int64(Entry.Value) - KnownAwards.FindRef(Entry.Key);
        CombatMaterialKinds += (CombatUnits > 0);
        BagCombatUnits += CombatUnits;
    }
    return CombatMaterialKinds <= 1 && BagCombatUnits == CombatAwardedUnits;
}

bool HasValidAssembly(const FGirlSaviorExpeditionCheckpointRoute& Route, const TSet<FGirlSaviorRoomOpeningRef>& Openings)
{
    const auto& Assembly = Route.Assembly;
    const bool bRuntime = Route.IsRuntimeGenerated();
    if (Assembly.Catalog.IsNull())
    {
        const FGirlSaviorExpeditionCheckpointAssembly EmptyAssembly;
        return !bRuntime
            && FGirlSaviorExpeditionCheckpointAssembly::StaticStruct()->CompareScriptStruct(&Assembly, &EmptyAssembly, 0);
    }

    const EGirlSaviorExpeditionSelectionProfile Profile = Assembly.Profile;
    const int32 MaxPathLength = bRuntime ? MaxRuntimeRooms : MaxRooms;
    const bool bValidBudget = IsAssetPath(Assembly.Catalog) && Assembly.CatalogRevision > 0 && Assembly.AlgorithmRevision > 0
        && Profile <= EGirlSaviorExpeditionSelectionProfile::Rescue
        && Assembly.HeroLevel > 0 && Assembly.UnlockedWeaponCount > 0 && Assembly.RescuedHeroineCount >= 0
        && Assembly.WeaponRankSum >= 0 && Assembly.SupportRankSum >= 0 && Assembly.PassiveRankSum >= 0
        && IsPositive(Assembly.MissionMultiplier) && IsUnitFraction(Assembly.ProgressFraction)
        && IsPositive(Assembly.DifficultyBudget) && IsUnitFraction(Assembly.NormalizedDifficulty)
        && Assembly.BasePathLength > 0 && Assembly.BasePathLength <= MaxPathLength
        && Assembly.RequestedPathLength > 0 && Assembly.RequestedPathLength <= MaxPathLength
        && Assembly.UnlockIds.Num() <= MaxSources && !Assembly.UnlockIds.Contains(NAME_None)
        && Assembly.KnownThreatIds.Num() <= MaxSources && !Assembly.KnownThreatIds.Contains(NAME_None);
    if (bRuntime)
    {
        return bValidBudget && !Assembly.bAuthoredFallback && Assembly.ShapeId.IsNone()
            && !Assembly.bPocketRequested && !Assembly.bHasPocket && IsPositive(Assembly.GridStepCm)
            && Assembly.PathLength > 0 && Assembly.PathLength <= MaxPathLength && Assembly.SecondBranchRoomCount >= 0
            && Assembly.WallCaps.Num() <= FRuntimeRoute::MaxWallCaps
            && (Assembly.EntryConnectionId.IsNone()
                ? !Assembly.EntryOpening.RoomInstanceId.IsNone() && Assembly.EntryOpening.OpeningId.IsNone()
                : Openings.Contains(Assembly.EntryOpening));
    }

    return bValidBudget && (Assembly.bAuthoredFallback || (!Assembly.ShapeId.IsNone() && IsPositive(Assembly.GridStepCm)
            && Assembly.PathLength > 0 && Assembly.SecondBranchRoomCount >= 0
            && int64(Assembly.PathLength) + Assembly.SecondBranchRoomCount + int32(Assembly.bHasPocket) == Route.Rooms.Num()
            && Openings.Contains(Assembly.EntryOpening)))
        && Assembly.WallCaps.Num() <= MaxConnections;
}

bool HasValidSources(TConstArrayView<FGirlSaviorExpeditionCheckpointRoomSource> Sources, const TSet<FName>& RoomIds)
{
    if (Sources.Num() > MaxSources)
    {
        return false;
    }
    TMap<FName, TMap<FName, TSet<FName>>> SeenByRoom;
    for (const auto& Source : Sources)
    {
        if (!RoomIds.Contains(Source.RoomId) || Source.Kind.IsNone() || Source.SourceId.IsNone())
        {
            return false;
        }
        auto& SeenByKind = SeenByRoom.FindOrAdd(Source.RoomId).FindOrAdd(Source.Kind);
        if (SeenByKind.Contains(Source.SourceId))
        {
            return false;
        }
        SeenByKind.Add(Source.SourceId);
    }
    return true;
}

bool HasValidRoute(const FGirlSaviorExpeditionCheckpoint& Checkpoint, TSet<FName>& RoomIds)
{
    const auto& Route = Checkpoint.Route;
    const auto& Marker = Checkpoint.Marker;
    const auto& Loot = Checkpoint.Loot;
    const bool bRuntime = Route.IsRuntimeGenerated();
    const bool bEvacuated = Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::HeroineRescue
        && Checkpoint.Objective.bCompleted;

    if (Route.Revision <= 0 || Route.Rooms.IsEmpty() || Route.Rooms.Num() > (bRuntime ? MaxRuntimeRooms : MaxRooms)
        || Route.Connections.Num() > (bRuntime ? MaxRuntimeRooms : MaxConnections)
        || Route.RescuePhase != (bEvacuated ? EGirlSaviorExpeditionCheckpointRescuePhase::Evacuated
                                          : EGirlSaviorExpeditionCheckpointRescuePhase::Inactive))
    {
        return false;
    }

    const bool bGenerated = !Route.Assembly.Catalog.IsNull() && !Route.Assembly.bAuthoredFallback;
    bool bFoundMarkerRoom = false;
    TSet<FGirlSaviorRoomOpeningRef> Openings;
    for (const auto& Room : Route.Rooms)
    {
        const auto& Wave = Room.WaveSettings;
        if (Room.RoomId.IsNone() || RoomIds.Contains(Room.RoomId) || Room.YawQuarterTurns < 0 || Room.YawQuarterTurns > 3
            || (Room.bEntryCheckpointHandled && Room.bEntryCheckpointSuppressed)
            || ((Room.bEntryCheckpointHandled || Room.bEntryCheckpointSuppressed) && !Room.bVisited)
            || (bGenerated && (Room.TemplateId.IsNone() || Room.VariantId.IsNone() || Room.RoleId.IsNone()))
            || (!Room.FiniteEncounterRoles.IsEmpty() && (!bGenerated || Room.WaveProfile.IsNull()
                || !Room.ActiveRescueWaveProfile.IsNull()))
            || !HasValidIds(Room.ActiveOpeningIds, bRuntime ? FRuntimeRoute::MaxDeclaredOpeningsPerRoom : MaxOpenings)
            || !IsAssetPath(Room.WaveProfile, true)
            || !IsAssetPath(Room.ActiveRescueWaveProfile, true) || !IsNonnegative(Wave.IntervalSeconds)
            || Wave.TargetCount < 0 || Wave.RefillThreshold < 0 || Wave.MaximumGroupSize < 0 || Wave.ContentTier <= 0
            || Wave.ClosedGateApproaches < 0 || !IsPositive(Wave.EnemyHealthScale) || !IsPositive(Wave.EnemyDamageScale))
        {
            return false;
        }
        RoomIds.Add(Room.RoomId);
        for (FName OpeningId : Room.ActiveOpeningIds)
        {
            Openings.Add({Room.RoomId, OpeningId});
        }
        if (Room.RoomId == Marker.RoomId)
        {
            if (!Room.bVisited
                || ((Checkpoint.Trigger == EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch
                    || Checkpoint.Trigger == EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry)
                    && !Room.bEntryCheckpointHandled))
            {
                return false;
            }
            bFoundMarkerRoom = true;
        }
    }
    if (!bFoundMarkerRoom || !HasValidAssembly(Route, Openings)
        || !HasValidSources(Route.Sources, RoomIds) || !HasValidSources(Route.ConsumedSources, RoomIds))
    {
        return false;
    }

    TSet<FName> ConnectionIds;
    TSet<FGirlSaviorRoomOpeningRef> JoinedOpenings;
    const FGirlSaviorExpeditionCheckpointConnection* PuzzleGate = nullptr;
    for (const auto& Connection : Route.Connections)
    {
        if (Connection.ConnectionId.IsNone() || ConnectionIds.Contains(Connection.ConnectionId)
            || Connection.First.RoomInstanceId == Connection.Second.RoomInstanceId
            || !Openings.Contains(Connection.First) || !Openings.Contains(Connection.Second)
            || JoinedOpenings.Contains(Connection.First) || JoinedOpenings.Contains(Connection.Second)
            || Connection.InsertKind > EGirlSaviorRoomInsert::Gate
            || Connection.GatePurpose > EGirlSaviorExpeditionGatePurpose::Puzzle
            || (Connection.InsertKind != EGirlSaviorRoomInsert::Gate
                && (Connection.bGateOpen || Connection.GatePurpose != EGirlSaviorExpeditionGatePurpose::None)))
        {
            return false;
        }
        ConnectionIds.Add(Connection.ConnectionId);
        JoinedOpenings.Add(Connection.First);
        JoinedOpenings.Add(Connection.Second);
        if (Connection.ConnectionId == Marker.ConnectionId)
        {
            const FGirlSaviorRoomOpeningRef Incoming{Marker.RoomId, Marker.OpeningId};
            if (Connection.First != Incoming && Connection.Second != Incoming)
            {
                return false;
            }
        }
        if (!bRuntime && Connection.GatePurpose == EGirlSaviorExpeditionGatePurpose::Puzzle)
        {
            if (PuzzleGate || Connection.ConnectionId != Route.Puzzle.GateConnectionId)
            {
                return false;
            }
            PuzzleGate = &Connection;
        }
    }
    if (!IsKnownOrEmpty(ConnectionIds, Marker.ConnectionId)
        || !IsKnownOrEmpty(ConnectionIds, Route.Assembly.EntryConnectionId))
    {
        return false;
    }

    const auto& Puzzle = Route.Puzzle;
    if (bRuntime)
    {
        const FGirlSaviorExpeditionCheckpointPuzzle EmptyPuzzle;
        return Loot.UnlockedPuzzleCacheId.IsNone()
            && FGirlSaviorExpeditionCheckpointPuzzle::StaticStruct()->CompareScriptStruct(&Puzzle, &EmptyPuzzle, 0)
            && GirlSavior::ExpeditionAssembly::HasValidRuntimeExpeditionCheckpointRoute(Checkpoint);
    }

    if (Puzzle.PuzzleId.IsNone())
    {
        const FGirlSaviorExpeditionCheckpointPuzzle EmptyPuzzle;
        return !PuzzleGate && Loot.UnlockedPuzzleCacheId.IsNone()
            && FGirlSaviorExpeditionCheckpointPuzzle::StaticStruct()->CompareScriptStruct(&Puzzle, &EmptyPuzzle, 0);
    }
    const auto* PuzzleCache = Loot.Caches.Find(Puzzle.CacheId);
    return RoomIds.Contains(Puzzle.RoomId) && !Puzzle.FamilyId.IsNone() && !Puzzle.VariantId.IsNone()
        && (Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Blocking || Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Side)
        && Puzzle.Tier > 0 && IsAssetPath(Puzzle.Definition) && Puzzle.ErrorCount >= 0
        && Puzzle.bHintUnlocked == (Puzzle.ErrorCount >= 2) && (!Puzzle.bHintRevealed || Puzzle.bHintUnlocked)
        && Puzzle.InputOrder.Num() <= MaxPuzzleInputs && !Puzzle.InputOrder.Contains(NAME_None)
        && HasValidAwards(Puzzle.Awards) && PuzzleCache && PuzzleCache->ResolvedAwards == Puzzle.Awards
        && (Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Blocking
            ? PuzzleGate && PuzzleGate->bGateOpen == Puzzle.bSolved : !PuzzleGate && Puzzle.GateConnectionId.IsNone())
        && Loot.UnlockedPuzzleCacheId == (Puzzle.bSolved ? Puzzle.CacheId : NAME_None)
        && (!PuzzleCache->bOpened || Puzzle.bSolved);
}

bool HasValidHero(const FGirlSaviorExpeditionCheckpointHero& Hero)
{
    if (!IsPositive(Hero.Health) || !IsPositive(Hero.MaximumHealth) || Hero.Health > Hero.MaximumHealth
        || !IsNonnegative(Hero.BaseBarrier) || !IsNonnegative(Hero.MaximumBaseBarrier)
        || Hero.BaseBarrier > Hero.MaximumBaseBarrier || !IsNonnegative(Hero.DashCooldownSeconds)
        || !IsNonnegative(Hero.DashProtectionSeconds) || !IsNonnegative(Hero.DashRemainingSeconds)
        || Hero.DashDirection.ContainsNaN() || (Hero.DashRemainingSeconds > 0.0 && !Hero.DashDirection.IsNormalized()))
    {
        return false;
    }

    if (Hero.WeaponSlots.IsEmpty())
    {
        return Hero.ActiveWeaponSlot == INDEX_NONE;
    }
    if (Hero.WeaponSlots.Num() != FGirlSaviorWeaponLoadout::SlotCount
        || !Hero.WeaponSlots.IsValidIndex(Hero.ActiveWeaponSlot) || Hero.WeaponSlots[Hero.ActiveWeaponSlot].WeaponId.IsNone())
    {
        return false;
    }

    TSet<FName> WeaponIds;
    for (const auto& Weapon : Hero.WeaponSlots)
    {
        if (Weapon.WeaponId.IsNone())
        {
            const FGirlSaviorExpeditionCheckpointWeapon EmptyWeapon;
            if (!FGirlSaviorExpeditionCheckpointWeapon::StaticStruct()->CompareScriptStruct(&Weapon, &EmptyWeapon, 0))
            {
                return false;
            }
            continue;
        }
        if (WeaponIds.Contains(Weapon.WeaponId) || !IsPositive(Weapon.DamagePerProjectile) || !IsPositive(Weapon.ShotsPerSecond)
            || !IsPositive(Weapon.ProjectileRadiusCm) || !IsPositive(Weapon.ProjectileSpeedCmPerSecond)
            || !IsNonnegative(Weapon.FullDamageDistanceCm) || !IsPositive(Weapon.MaxDistanceCm)
            || Weapon.FullDamageDistanceCm > Weapon.MaxDistanceCm || Weapon.ProjectileCount <= 0
            || !IsNonnegative(Weapon.PelletStepDegrees) || Weapon.TightShotCount < 0
            || !IsNonnegative(Weapon.TightSpreadDegrees) || !IsNonnegative(Weapon.SustainedSpreadDegrees)
            || !IsNonnegative(Weapon.SpreadResetSeconds) || !IsNonnegative(Weapon.FireCooldownSeconds)
            || !IsNonnegative(Weapon.SpreadResetRemainingSeconds) || Weapon.ShotsInBurst < 0)
        {
            return false;
        }
        WeaponIds.Add(Weapon.WeaponId);
    }
    return true;
}

bool HasValidAttack(const FGirlSaviorExpeditionCheckpointAttack& Attack, EGirlSaviorEnemyRole Role)
{
    const auto ValidRanges = [](const TArray<float>& Ranges)
    {
        return Ranges.Num() <= MaxAttackVertices && !Ranges.ContainsByPredicate([](float Value) { return !IsNonnegative(Value); });
    };
    if (!IsNonnegative(Attack.PhaseAgeSeconds) || !IsNonnegative(Attack.LockRemainingSeconds)
        || !IsNonnegative(Attack.NextHeavyAdmissionSeconds) || !IsNonnegative(Attack.NextStoneWaveSeconds)
        || !IsNonnegative(Attack.NextShapeRefreshSeconds) || !IsNonnegative(Attack.StraightRangeCm)
        || !IsNonnegative(Attack.LockedStraightRangeCm)
        || !ValidRanges(Attack.CurrentRangesCm) || !ValidRanges(Attack.LockedRangesCm)
        || !ValidRanges(Attack.LockedStonebreakerReachCm) || !ValidRanges(Attack.CurrentStonebreakerReachCm))
    {
        return false;
    }
    if (Attack.AttackId == 0)
    {
        const FGirlSaviorExpeditionCheckpointAttack EmptyAttack;
        auto WithoutScheduler = Attack;
        WithoutScheduler.Phase = EGirlSaviorEnemyAttackPhase::Approach;
        WithoutScheduler.EliteAttack = EGirlSaviorEliteAttackKind::None;
        WithoutScheduler.PhaseAgeSeconds = WithoutScheduler.PhaseRemainingSeconds = 0.0;
        WithoutScheduler.NextHeavyAdmissionSeconds = WithoutScheduler.NextStoneWaveSeconds = WithoutScheduler.NextShapeRefreshSeconds = 0.0;
        return (Attack.Phase == EGirlSaviorEnemyAttackPhase::Approach || Attack.Phase == EGirlSaviorEnemyAttackPhase::Recovery)
            && IsNonnegative(Attack.PhaseRemainingSeconds) && Attack.EliteAttack <= EGirlSaviorEliteAttackKind::StoneWave
            && (Role == EGirlSaviorEnemyRole::Stonebreaker || Attack.EliteAttack == EGirlSaviorEliteAttackKind::None)
            && FGirlSaviorExpeditionCheckpointAttack::StaticStruct()->CompareScriptStruct(&WithoutScheduler, &EmptyAttack, 0);
    }
    if (Attack.AttackId < 0 || Attack.Phase == EGirlSaviorEnemyAttackPhase::Approach
        || Attack.Phase > EGirlSaviorEnemyAttackPhase::Recovery || Attack.EliteAttack > EGirlSaviorEliteAttackKind::StoneWave
        || (Attack.EliteAttack != EGirlSaviorEliteAttackKind::None && Role != EGirlSaviorEnemyRole::Stonebreaker)
        || !IsNonnegative(Attack.PhaseRemainingSeconds) || Attack.Origin.ContainsNaN() || !Attack.Direction.IsNormalized()
        || Attack.FloorStart.ContainsNaN() || Attack.FloorEnd.ContainsNaN() || !IsNonnegative(Attack.ChargeDistanceCm)
        || !IsNonnegative(Attack.CrestDistanceCm) || Attack.FloorPolygon.Num() > MaxAttackVertices
        || Attack.EliteWarningLines.Num() > MaxAttackVertices || Attack.EliteWarningLines.Num() % 2 != 0)
    {
        return false;
    }

    const auto IsNonfinitePoint = [](const FVector& Point) { return Point.ContainsNaN(); };
    return !Attack.FloorPolygon.ContainsByPredicate(IsNonfinitePoint)
        && !Attack.EliteWarningLines.ContainsByPredicate(IsNonfinitePoint);
}

bool HasValidWave(const FGirlSaviorExpeditionCheckpointWave& Wave, const TSet<FName>& RoomIds)
{
    if (Wave.NextGroupId <= 0 || Wave.GroupsCommitted < 0 || Wave.GroupsRetired < 0
        || !IsKnownOrEmpty(RoomIds, Wave.PressureRoomId) || !IsNonnegative(Wave.LastCommitAgeSeconds)
        || !IsNonnegative(Wave.NextQueryDelaySeconds) || Wave.ServedIntroductionRoomIds.Num() > RoomIds.Num())
    {
        return false;
    }
    for (FName RoomId : Wave.ServedIntroductionRoomIds)
    {
        if (!RoomIds.Contains(RoomId))
        {
            return false;
        }
    }

    if (Wave.PendingGroupId == 0)
    {
        return Wave.PendingRoomId.IsNone() && Wave.PendingEntranceId.IsNone() && Wave.PendingProfile.IsNull()
            && Wave.PendingDelaySeconds == 0.0 && Wave.PendingMembers.IsEmpty();
    }
    if (Wave.PendingGroupId < 0 || !RoomIds.Contains(Wave.PendingRoomId) || Wave.PendingEntranceId.IsNone()
        || !IsAssetPath(Wave.PendingProfile) || !IsNonnegative(Wave.PendingDelaySeconds)
        || Wave.PendingMembers.IsEmpty() || Wave.PendingMembers.Num() > MaxWaveMembers)
    {
        return false;
    }
    for (const auto& Member : Wave.PendingMembers)
    {
        if (!IsWaveEnemyRole(Member.Role) || Member.Location.ContainsNaN() || Member.Rotation.ContainsNaN())
        {
            return false;
        }
    }
    return true;
}

bool HasValidCombat(const FGirlSaviorExpeditionCheckpointCombat& Combat, const TSet<FName>& RoomIds, TSet<FName>& EnemyIds, bool bBoulderActive)
{
    if (Combat.Enemies.Num() > MaxEnemies || Combat.Projectiles.Num() > MaxProjectiles
        || !HasValidSources(Combat.DefeatedAuthoredSources, RoomIds) || !HasValidWave(Combat.Wave, RoomIds))
    {
        return false;
    }

    TMap<FName, TSet<FName>> AuthoredSourcesByRoom;
    TMap<int64, TSet<int32>> WaveMembersByGroup;
    TSet<int64> EnemyRegistrationOrders;
    TSet<int64> AttackIds;
    int32 DangerousSlotHolders = int32(bBoulderActive);
    for (const auto& Source : Combat.DefeatedAuthoredSources)
    {
        AuthoredSourcesByRoom.FindOrAdd(Source.RoomId).Add(Source.SourceId);
    }
    for (const auto& Enemy : Combat.Enemies)
    {
        const bool bAuthored = !Enemy.AuthoredSourceId.IsNone();
        if (Enemy.EnemyId.IsNone() || EnemyIds.Contains(Enemy.EnemyId) || !RoomIds.Contains(Enemy.RoomId)
            || Enemy.RegistrationOrder < 0 || EnemyRegistrationOrders.Contains(Enemy.RegistrationOrder)
            || (Enemy.Role > EGirlSaviorEnemyRole::Shieldbearer && Enemy.Role != EGirlSaviorEnemyRole::RiftWeaver)
            || (Enemy.Role == EGirlSaviorEnemyRole::RiftWeaver && (!bAuthored
                || !IsNonnegative(Enemy.SeamCooldown) || Enemy.SeamCooldown > 6.
                || !IsNonnegative(Enemy.StepCooldown) || Enemy.StepCooldown > 7.
                || !IsNonnegative(Enemy.RiftRecovery) || Enemy.RiftRecovery > .81
                || !IsNonnegative(Enemy.StepWindup) || Enemy.StepWindup > .61 || Enemy.RiftExit.ContainsNaN()
                || Enemy.Attack.bHoldsDangerousAttackSlot != (Enemy.Attack.AttackId > 0)
                || (Enemy.Attack.AttackId > 0 && ((Enemy.Attack.Phase != EGirlSaviorEnemyAttackPhase::Preparation
                    && Enemy.Attack.Phase != EGirlSaviorEnemyAttackPhase::Active)
                    || Enemy.Attack.PhaseRemainingSeconds > 2.01
                    || FVector::Dist(Enemy.Attack.FloorStart, Enemy.Attack.FloorEnd) > 450.01))))
            || !IsAssetPath(Enemy.Definition)
            || Enemy.Location.ContainsNaN() || Enemy.Rotation.ContainsNaN() || !IsPositive(Enemy.Health)
            || !IsKnownOrEmpty(RoomIds, Enemy.OccupiedRoomId) || !IsNonnegative(Enemy.Barrier) || Enemy.ConsecutivePathFailures < 0
            || !IsPositive(Enemy.MaximumHealth) || Enemy.Health > Enemy.MaximumHealth
            || !HasValidAttack(Enemy.Attack, Enemy.Role)
            || (Enemy.Attack.AttackId != 0 && AttackIds.Contains(Enemy.Attack.AttackId)))
        {
            return false;
        }
        if (bAuthored)
        {
            auto& RoomSources = AuthoredSourcesByRoom.FindOrAdd(Enemy.RoomId);
            if (Enemy.WaveGroupId != 0 || Enemy.WaveMemberIndex != INDEX_NONE || RoomSources.Contains(Enemy.AuthoredSourceId))
            {
                return false;
            }
            RoomSources.Add(Enemy.AuthoredSourceId);
        }
        else
        {
            if (Enemy.WaveGroupId <= 0 || Enemy.WaveGroupId == Combat.Wave.PendingGroupId
                || Enemy.WaveMemberIndex < 0 || Enemy.WaveMemberIndex >= MaxWaveMembers)
            {
                return false;
            }
            auto& Members = WaveMembersByGroup.FindOrAdd(Enemy.WaveGroupId);
            if (Members.Contains(Enemy.WaveMemberIndex))
            {
                return false;
            }
            Members.Add(Enemy.WaveMemberIndex);
        }
        EnemyIds.Add(Enemy.EnemyId);
        EnemyRegistrationOrders.Add(Enemy.RegistrationOrder);
        if (Enemy.Attack.AttackId != 0)
        {
            AttackIds.Add(Enemy.Attack.AttackId);
        }
        DangerousSlotHolders += int32(Enemy.Attack.bHoldsDangerousAttackSlot);
    }

    TSet<int64> ProjectileIds;
    for (const auto& Projectile : Combat.Projectiles)
    {
        if (Projectile.ProjectileId <= 0 || ProjectileIds.Contains(Projectile.ProjectileId)
            || Projectile.AttackId < 0 || Projectile.ShotGroupId < 0 || Projectile.Faction > EGirlSaviorFaction::Enemy
            || Projectile.Delivery > EGirlSaviorDamageDelivery::SupportStrike || !IsAssetPath(Projectile.ProjectileClass)
            || Projectile.Location.ContainsNaN() || !Projectile.Direction.IsNormalized()
            || Projectile.Origin.ContainsNaN() || !IsNonnegative(Projectile.TrailLengthCm) || !IsNonnegative(Projectile.TrailWidth)
            || !IsNonnegative(Projectile.TrailFadeSeconds) || !FMath::IsFinite(Projectile.TrailColor.R)
            || !FMath::IsFinite(Projectile.TrailColor.G) || !FMath::IsFinite(Projectile.TrailColor.B)
            || !FMath::IsFinite(Projectile.TrailColor.A)
            || !IsNonnegative(Projectile.PhysicalDamage) || !IsNonnegative(Projectile.MagicalDamage)
            || !IsPositive(Projectile.RadiusCm) || !IsPositive(Projectile.SpeedCmPerSecond)
            || !IsPositive(Projectile.MaxDistanceCm) || !IsNonnegative(Projectile.FullDamageDistanceCm)
            || Projectile.FullDamageDistanceCm > Projectile.MaxDistanceCm
            || !IsNonnegative(Projectile.DistanceTraveledCm) || Projectile.DistanceTraveledCm > Projectile.MaxDistanceCm
            || !IsNonnegative(Projectile.RemainingLifetimeSeconds)
            || (Projectile.bHoldsDangerousAttackSlot
                && (Projectile.AttackId <= 0 || Projectile.Faction != EGirlSaviorFaction::Enemy)))
        {
            return false;
        }
        ProjectileIds.Add(Projectile.ProjectileId);
        DangerousSlotHolders += int32(Projectile.bHoldsDangerousAttackSlot);
    }
    return DangerousSlotHolders <= 1;
}

bool HasValidSupport(TConstArrayView<FGirlSaviorExpeditionCheckpointSupportSlot> Slots,
    const TSet<FName>& RoomIds, const TSet<FName>& EnemyIds, bool bInactive = false)
{
    if (!bInactive && !Slots.IsEmpty() && Slots.Num() != FGirlSaviorSupportLoadout::SlotCount)
    {
        return false;
    }

    TSet<FName> HeroineIds;
    for (const auto& Slot : Slots)
    {
        if (Slot.HeroineId.IsNone())
        {
            const FGirlSaviorExpeditionCheckpointSupportSlot EmptySlot;
            if (!FGirlSaviorExpeditionCheckpointSupportSlot::StaticStruct()->CompareScriptStruct(&Slot, &EmptySlot, 0))
            {
                return false;
            }
            continue;
        }
        if (HeroineIds.Contains(Slot.HeroineId) || Slot.ActiveRank < 0 || Slot.ActiveRank > 3
            || Slot.PassiveRank < 0 || Slot.PassiveRank > 3
            || (Slot.HeroineId != TEXT("Liora") && (Slot.ActiveRank > 0 || Slot.PassiveRank > 0))
            || (Slot.ActiveRank > 0 && Slot.ActiveAbilityId.IsNone()) || (Slot.PassiveRank > 0 && Slot.PassiveAbilityId.IsNone())
            || Slot.Charges < 0 || Slot.Stacks < 0 || !IsNonnegative(Slot.CooldownSeconds) || !IsUnitFraction(Slot.SealReduction)
            || !IsNonnegative(Slot.SealRemainingSeconds) || !IsNonnegative(Slot.BarrierCapacity)
            || !IsNonnegative(Slot.BarrierAmount) || Slot.BarrierAmount > Slot.BarrierCapacity
            || !IsNonnegative(Slot.BarrierRechargeRemainingSeconds) || Slot.Slows.Num() > EnemyIds.Num())
        {
            return false;
        }
        HeroineIds.Add(Slot.HeroineId);

        TSet<FName> SlowTargetIds;
        for (const auto& Slow : Slot.Slows)
        {
            if (!EnemyIds.Contains(Slow.EnemyId) || SlowTargetIds.Contains(Slow.EnemyId)
                || !IsNonnegative(Slow.RemainingSeconds) || !IsUnitFraction(Slow.SpeedMultiplier))
            {
                return false;
            }
            SlowTargetIds.Add(Slow.EnemyId);
        }

        const auto& Turret = Slot.Turret;
        if (!IsKnownOrEmpty(RoomIds, Turret.RoomId) || Turret.FloorLocation.ContainsNaN() || Turret.NextShotIndex < 0
            || !IsNonnegative(Turret.NextShotDelaySeconds) || (Turret.RoomId.IsNone()
                && (Turret.FloorLocation != FVector::ZeroVector || Turret.NextShotIndex != 0 || Turret.NextShotDelaySeconds != 0.0)))
        {
            return false;
        }
    }
    return true;
}

bool HasValidCampfires(TConstArrayView<FGirlSaviorExpeditionCheckpointCampfire> Campfires, const TSet<FName>& RoomIds,
    int32 MaxRoomRows)
{
    if (Campfires.Num() > MaxRoomRows)
    {
        return false;
    }
    TSet<FName> SourceIds;
    for (const auto& Campfire : Campfires)
    {
        if (Campfire.SourceId.IsNone() || SourceIds.Contains(Campfire.SourceId) || !RoomIds.Contains(Campfire.RoomId)
            || Campfire.Phase > EGirlSaviorCampfirePhase::Spent || !IsNonnegative(Campfire.BurnRemainingSeconds)
            || !IsNonnegative(Campfire.FadeRemainingSeconds) || Campfire.FadeRemainingSeconds > Campfire.BurnRemainingSeconds
            || (Campfire.Phase != EGirlSaviorCampfirePhase::Burning
                && (Campfire.BurnRemainingSeconds != 0.0 || Campfire.FadeRemainingSeconds != 0.0)))
        {
            return false;
        }
        SourceIds.Add(Campfire.SourceId);
    }
    return true;
}

bool MatchesRuntimeCampfireSources(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    if (!Checkpoint.Route.IsRuntimeGenerated())
    {
        return true;
    }
    int32 BoundCampfireCount = 0;
    for (const auto& Source : Checkpoint.Route.Sources)
    {
        if (Source.Kind == TEXT("Campfire"))
        {
            if (!Checkpoint.Campfires.ContainsByPredicate([&Source](const auto& Campfire)
                { return Campfire.RoomId == Source.RoomId && Campfire.SourceId == Source.SourceId; }))
            {
                return false;
            }
            ++BoundCampfireCount;
        }
    }
    return BoundCampfireCount == Checkpoint.Campfires.Num();
}

bool HasValidUpgrades(const FGirlSaviorExpeditionCheckpointUpgrades& Upgrades)
{
    if (Upgrades.Catalog.IsNull())
    {
        const FGirlSaviorExpeditionCheckpointUpgrades EmptyUpgrades;
        return FGirlSaviorExpeditionCheckpointUpgrades::StaticStruct()->CompareScriptStruct(&Upgrades, &EmptyUpgrades, 0);
    }
    if (!IsAssetPath(Upgrades.Catalog) || Upgrades.CatalogRevision <= 0 || !HasValidIds(Upgrades.AcquiredCardIds, MaxSources)
        || Upgrades.CheckedSourceIds.Num() > MaxSources || Upgrades.CheckedSourceIds.Contains(NAME_None)
        || !HasValidIds(Upgrades.QueuedSourceIds, MaxSources) || !HasValidIds(Upgrades.PendingCardIds, MaxOfferCards)
        || Upgrades.PendingSourceId.IsNone() != Upgrades.PendingCardIds.IsEmpty()
        || !IsKnownOrEmpty(Upgrades.CheckedSourceIds, Upgrades.PendingSourceId)
        || Upgrades.QueuedSourceIds.Contains(Upgrades.PendingSourceId))
    {
        return false;
    }
    for (FName SourceId : Upgrades.QueuedSourceIds)
    {
        if (!Upgrades.CheckedSourceIds.Contains(SourceId))
        {
            return false;
        }
    }
    for (FName CardId : Upgrades.PendingCardIds)
    {
        if (Upgrades.AcquiredCardIds.Contains(CardId))
        {
            return false;
        }
    }
    return true;
}

bool HasValidRouteFormat(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto& Route = Checkpoint.Route;
    if (Checkpoint.RecordVersion >= FGirlSaviorExpeditionCheckpoint::RuntimeRouteRecordVersion)
    {
        return Route.IsRuntimeGenerated();
    }

    const FRuntimeRoute EmptyRuntime;
    return Route.Format == EGirlSaviorExpeditionCheckpointRouteFormat::Legacy
        && FRuntimeRoute::StaticStruct()->CompareScriptStruct(&Route.Runtime, &EmptyRuntime, 0);
}
}
}

bool FGirlSaviorExpeditionCheckpoint::HasValidFiniteEncounterState() const
{
    using namespace GirlSavior::ExpeditionCheckpoint;

    TMap<FName, const TArray<EGirlSaviorEnemyRole>*> RecipesByRoom;
    for (const auto& Room : Route.Rooms)
    {
        const auto& Roles = Room.FiniteEncounterRoles;
        if (Roles.IsEmpty()) { continue; }
        const bool bBoulderPair = Room.RoleId == TEXT("RollingBoulder") && Roles.Num() == 2
            && Roles[0] == EGirlSaviorEnemyRole::Pursuer && Roles[1] == EGirlSaviorEnemyRole::Pursuer;
        if (RecordVersion < FiniteEncounterRecordVersion || Room.RoomId.IsNone() || RecipesByRoom.Contains(Room.RoomId)
            || (!bBoulderPair && Roles.Num() < 3) || Roles.Num() > MaxFiniteEncounterMembers || !Roles.Contains(EGirlSaviorEnemyRole::Pursuer)
            || Roles.ContainsByPredicate([](EGirlSaviorEnemyRole Role) { return !IsWaveEnemyRole(Role); }))
        {
            return false;
        }
        RecipesByRoom.Add(Room.RoomId, &Roles);
    }

    const auto& Wave = Combat.Wave;
    const bool bUsesBatches = RecordVersion >= FiniteEncounterBatchRecordVersion;
    const auto& Committed = Wave.CommittedFiniteWaveGroups;
    const auto& Spawned = Wave.FiniteEncounterSpawnedMembers;
    if (Committed.Num() > RecipesByRoom.Num() || Committed.Num() > MaxRooms
        || Spawned.Num() > RecipesByRoom.Num() || Spawned.Num() > (Route.IsRuntimeGenerated() ? MaxRuntimeRooms : MaxRooms)
        || (!Spawned.IsEmpty() && !bUsesBatches)
        || (!Committed.IsEmpty() && RecordVersion != FiniteEncounterRecordVersion))
    {
        return false;
    }
    TSet<int64> CommittedGroupIds;
    for (const auto& [RoomId, GroupId] : Committed)
    {
        if (!RecipesByRoom.Contains(RoomId) || GroupId <= 0 || GroupId >= Wave.NextGroupId
            || GroupId == Wave.PendingGroupId || CommittedGroupIds.Contains(GroupId))
        {
            return false;
        }
        CommittedGroupIds.Add(GroupId);
    }

    for (const auto& [RoomId, SpawnedMask] : Spawned)
    {
        const auto* Recipe = RecipesByRoom.Find(RoomId);
        if (!Recipe || SpawnedMask == 0 || SpawnedMask >= (1u << (*Recipe)->Num())) { return false; }
    }

    if (const auto* PendingRoles = RecipesByRoom.Find(Wave.PendingRoomId))
    {
        const auto& Roles = **PendingRoles;
        if (Wave.PendingGroupId <= 0 || Wave.PendingGroupId >= Wave.NextGroupId || Wave.bPendingIntroduction
            || Committed.Contains(Wave.PendingRoomId) || Wave.PendingMembers.IsEmpty()
            || Wave.PendingMembers.Num() > Roles.Num() || (!bUsesBatches && Wave.PendingMembers.Num() != Roles.Num()))
        {
            return false;
        }
        TSet<int32> SlotIndices;
        uint8 UnavailableMembers = Spawned.FindRef(Wave.PendingRoomId);
        for (int32 Index = 0; Index < Wave.PendingMembers.Num(); ++Index)
        {
            const auto& Member = Wave.PendingMembers[Index];
            const int32 RecipeIndex = bUsesBatches ? Member.FiniteRecipeMemberIndex : Index;
            if (!Roles.IsValidIndex(RecipeIndex) || Member.Role != Roles[RecipeIndex]
                || (!bUsesBatches && Member.FiniteRecipeMemberIndex != INDEX_NONE)
                || Member.EntranceSlotIndex < 0 || SlotIndices.Contains(Member.EntranceSlotIndex))
            {
                return false;
            }
            const uint8 MemberBit = uint8(1u << RecipeIndex);
            if ((UnavailableMembers & MemberBit) != 0) { return false; }
            UnavailableMembers |= MemberBit;
            SlotIndices.Add(Member.EntranceSlotIndex);
        }
    }
    else if (Wave.PendingMembers.ContainsByPredicate([](const auto& Member)
        { return Member.FiniteRecipeMemberIndex != INDEX_NONE; }))
    {
        return false;
    }

    TMap<FName, uint8> SurvivingMembers;
    TMap<int64, FName> FiniteBatchRooms;
    for (const auto& Enemy : Combat.Enemies)
    {
        if (!Enemy.AuthoredSourceId.IsNone()) { continue; }
        const auto* Recipe = RecipesByRoom.Find(Enemy.RoomId);
        if (!Recipe)
        {
            if (CommittedGroupIds.Contains(Enemy.WaveGroupId)) { return false; }
            continue;
        }
        const auto& Roles = **Recipe;
        if (!Roles.IsValidIndex(Enemy.WaveMemberIndex) || Roles[Enemy.WaveMemberIndex] != Enemy.Role)
        {
            return false;
        }
        const uint8 MemberBit = uint8(1u << Enemy.WaveMemberIndex);
        if (bUsesBatches)
        {
            if ((Spawned.FindRef(Enemy.RoomId) & MemberBit) == 0
                || Enemy.WaveGroupId <= 0 || Enemy.WaveGroupId >= Wave.NextGroupId
                || Enemy.WaveGroupId == Wave.PendingGroupId)
            {
                return false;
            }
            const FName& BatchRoomId = FiniteBatchRooms.FindOrAdd(Enemy.WaveGroupId, Enemy.RoomId);
            if (BatchRoomId != Enemy.RoomId) { return false; }
        }
        else
        {
            const auto* GroupId = Committed.Find(Enemy.RoomId);
            if (!GroupId || Enemy.WaveGroupId != *GroupId) { return false; }
        }
        auto& SurvivingMask = SurvivingMembers.FindOrAdd(Enemy.RoomId);
        if ((SurvivingMask & MemberBit) != 0) { return false; }
        SurvivingMask |= MemberBit;
    }
    if (bUsesBatches)
    {
        const bool bFiniteBatchPending = RecipesByRoom.Contains(Wave.PendingRoomId);
        for (const auto& Enemy : Combat.Enemies)
        {
            if (!Enemy.AuthoredSourceId.IsNone()) { continue; }
            const auto* BatchRoomId = FiniteBatchRooms.Find(Enemy.WaveGroupId);
            if ((BatchRoomId && *BatchRoomId != Enemy.RoomId)
                || (bFiniteBatchPending && Enemy.WaveGroupId == Wave.PendingGroupId))
            {
                return false;
            }
        }
    }
    return true;
}

FGirlSaviorRunLootSnapshot FGirlSaviorExpeditionCheckpoint::MakeLiveLootSnapshot() const
{
    // Runtime saves keep the primary unlock exclusively on the puzzle row.
    auto LiveLoot = Loot;
    if (Route.IsRuntimeGenerated() && Route.Runtime.ProfileRevision < 5 && !Route.Runtime.Puzzles.IsEmpty() && Route.Runtime.Puzzles[0].bSolved)
    {
        LiveLoot.UnlockedPuzzleCacheId = Route.Runtime.Puzzles[0].CacheId;
    }
    return LiveLoot;
}

bool FGirlSaviorExpeditionCheckpoint::IsStructurallyValid() const
{
    using namespace GirlSavior::ExpeditionCheckpoint;

    int64 FinalExperience = 0;
    const bool bWeaponMission = RunType == EGirlSaviorExpeditionResultRunType::Weapon
        || RunType == EGirlSaviorExpeditionResultRunType::ResourceReplay;
    if (RecordVersion < 1 || RecordVersion > LatestSupportedRecordVersion
        || (RecordVersion < VisitRecordVersion && (!DepositedMaterials.IsEmpty() || FrozenRescueChargeSeconds != 0.
            || !InactiveWeapons.IsEmpty() || !InactiveSupport.IsEmpty()))
        || InactiveWeapons.Num() > 32 || InactiveSupport.Num() > 32
        || !IsNonnegative(FrozenRescueChargeSeconds)
        || (FrozenRescueChargeSeconds > 0. && (RunType != EGirlSaviorExpeditionResultRunType::HeroineRescue || Objective.bCompleted))
        || !HasValidRouteFormat(*this) || !HasValidTypeSnapshot(*this)
        || (!Launch.PersonalRequestId.IsNone()
            && (RecordVersion < PersonalRequestRecordVersion
                || Launch.PersonalRequestId != GirlSavior::ExpeditionRequests::LioraCopperRingId
                || (RunType != EGirlSaviorExpeditionResultRunType::ResourceGathering
                    && RunType != EGirlSaviorExpeditionResultRunType::Weapon)))
        || (RecordVersion == 1 && (!Route.Assembly.FallbackReason.IsEmpty() || Route.Puzzle.bHintRevealed))
        || (!Route.Assembly.bAuthoredFallback && !Route.Assembly.FallbackReason.IsEmpty())
        || !RunId.IsValid() || !OperationId.IsValid() || RunId == OperationId
        || MissionId.IsNone() || !IsAssetPath(DestinationMap) || !HasValidObjective(*this) || !HasValidTrigger(*this)
        || !Experience.TryGetFinalExperience(Objective.bCompleted, FinalExperience)
        || !IsAssetPath(Launch.MissionDefinition, true) || !IsAssetPath(Launch.WeaponTable, true)
        || (RecordVersion < 4 && !Launch.RewardWeaponId.IsNone())
        || (RecordVersion >= 4 && Combat.bHasRuntimeState && bWeaponMission == Launch.RewardWeaponId.IsNone())
        || (!Launch.RewardWeaponId.IsNone() && Loot.Bag.IndividualFinds.ContainsByPredicate([this](const auto& Find)
            { return Find.FindKind == EGirlSaviorRunFindKind::Weapon && Find.DefinitionId != Launch.RewardWeaponId; }))
        || !IsPositive(Launch.MaximumHealthMultiplier) || !HasValidHero(Hero) || !HasValidUpgrades(Upgrades)
        || !IsNonnegative(Hero.DashSpeedCmPerSecond) || Combat.Wave.LastApproachLocation.ContainsNaN()
        || (Combat.bHasRuntimeState && (RecordVersion < 3 || Hero.WeaponSlots.IsEmpty()
            || SupportSlots.Num() != FGirlSaviorSupportLoadout::SlotCount
            || Combat.LastAttackId < 0 || Combat.NextEnemyRegistrationOrder < 0
            || Hero.WeaponSlots.ContainsByPredicate([](const auto& Weapon)
                { return !Weapon.WeaponId.IsNone() && (!IsAssetPath(Weapon.FirearmClass) || !IsAssetPath(Weapon.ProjectileClass)); })
            || Combat.Enemies.ContainsByPredicate([this](const auto& Enemy)
                {
                    return Enemy.Attack.AttackId > Combat.LastAttackId || Enemy.RegistrationOrder >= Combat.NextEnemyRegistrationOrder
                        || Enemy.WaveGroupId >= Combat.Wave.NextGroupId;
                })
            || Combat.Projectiles.ContainsByPredicate([this](const auto& Projectile)
                { return Projectile.AttackId > Combat.LastAttackId || Projectile.ShotGroupId > Combat.LastAttackId; }))))
    {
        return false;
    }

    TSet<FName> InactiveIds;
    for (const auto& Weapon : InactiveWeapons)
    {
        if (Weapon.WeaponId.IsNone() || InactiveIds.Contains(Weapon.WeaponId)
            || !IsNonnegative(Weapon.FireCooldownSeconds) || !IsNonnegative(Weapon.SpreadResetRemainingSeconds)
            || Weapon.ShotsInBurst < 0 || Hero.WeaponSlots.ContainsByPredicate([&](const auto& Active)
                { return Active.WeaponId == Weapon.WeaponId; })) { return false; }
        InactiveIds.Add(Weapon.WeaponId);
    }
    for (const auto& Support : InactiveSupport)
    {
        if (Support.HeroineId.IsNone() || SupportSlots.ContainsByPredicate([&](const auto& Active)
            { return Active.HeroineId == Support.HeroineId; })) { return false; }
    }
    TSet<FName> RoomIds;
    TSet<FName> EnemyIds;
    return HasValidRoute(*this, RoomIds) && HasValidReconnaissanceState(*this) && HasValidLoot(*this, RoomIds)
        && HasValidCombat(Combat, RoomIds, EnemyIds, Route.Runtime.SideContent.ContainsByPredicate([](const auto& Side)
        {
            return Side.FamilyId == TEXT("RollingBoulder") && Side.Phase == EGirlSaviorRuntimeCheckpointSideContentPhase::Active;
        })) && HasValidFiniteEncounterState()
        && HasValidSupport(SupportSlots, RoomIds, EnemyIds)
        && HasValidSupport(InactiveSupport, RoomIds, EnemyIds, true)
        && HasValidCampfires(Campfires, RoomIds, Route.IsRuntimeGenerated() ? MaxRuntimeRooms : MaxRooms)
        && MatchesRuntimeCampfireSources(*this);
}

bool FGirlSaviorExpeditionCheckpoint::MatchesRescueReceipt(const FGirlSaviorRescueObjectiveReceipt& Receipt) const
{
    return RunType == EGirlSaviorExpeditionResultRunType::HeroineRescue && Objective.bCompleted
        && Objective.Kind == EGirlSaviorExpeditionObjectiveKind::HeroineRescue
        && Receipt.RunId == RunId && Receipt.MissionId == MissionId && Receipt.HeroineId == Objective.ObjectiveId
        && Receipt.HasCanonicalAwards() && Receipt.Awards == RescueObjectiveAwards;
}

bool FGirlSaviorExpeditionCheckpoint::MatchesIntent(const FGirlSaviorExpeditionCheckpoint& Other) const
{
    // Reflected maps and sets compare by membership. Ordered route, equipment and offer arrays compare by position.
    return StaticStruct()->CompareScriptStruct(this, &Other, 0);
}

bool FGirlSaviorExpeditionCheckpoint::Serialize(FArchive& Ar)
{
    using namespace GirlSavior::ExpeditionCheckpoint;

    if (!Ar.IsPersistent() || (!Ar.IsLoading() && !Ar.IsSaving()))
    {
        return false;
    }

    // Only the active checkpoint uses this format. Its version comes before any collection.
    Ar << RecordVersion;
    if (Ar.IsError() || RecordVersion < 1 || RecordVersion > LatestSupportedRecordVersion
        || (Ar.IsSaving() && (Route.IsRuntimeGenerated() ? !IsStructurallyValid()
            : !HasValidRouteFormat(*this) || !HasValidTypeSnapshot(*this) || !HasValidFiniteEncounterState())))
    {
        Ar.SetError();
        return true;
    }
    if (RecordVersion >= RuntimeRouteRecordVersion)
    {
        uint8 Format = static_cast<uint8>(Route.Format);
        Ar << Format;
        if (Ar.IsError() || Format != static_cast<uint8>(EGirlSaviorExpeditionCheckpointRouteFormat::RuntimeGenerated))
        {
            Ar.SetError();
            return true;
        }
        Route.Format = static_cast<EGirlSaviorExpeditionCheckpointRouteFormat>(Format);
    }
    else if (Ar.IsLoading())
    {
        Route.Format = EGirlSaviorExpeditionCheckpointRouteFormat::Legacy;
        Route.Runtime = {};
    }

    const int32 MaxRoomRows = Route.IsRuntimeGenerated() ? MaxRuntimeRooms : MaxRooms;
    Transfer(Ar, RunId);
    Transfer(Ar, OperationId);
    Transfer(Ar, MissionId);
    Transfer(Ar, DestinationMap);
    Transfer(Ar, RunType);
    Transfer(Ar, Trigger);
    Transfer(Ar, Marker);
    Transfer(Ar, Route);
    Transfer(Ar, Launch);
    Transfer(Ar, Objective);
    Transfer(Ar, Experience);
    Transfer(Ar, Loot, MaxRoomRows);
    Transfer(Ar, Hero);
    Transfer(Ar, Combat, MaxRoomRows);
    Transfer(Ar, SupportSlots, FGirlSaviorSupportLoadout::SlotCount);
    Transfer(Ar, Campfires, MaxRoomRows);
    Transfer(Ar, Upgrades);
    Transfer(Ar, RescueObjectiveAwards, MaxAwards);
    if (RecordVersion >= 2)
    {
        TransferBoundedText(Ar, Route.Assembly.FallbackReason, MaxNameBytes);
        Transfer(Ar, Route.Puzzle.bHintRevealed);
    }
    if (RecordVersion >= 3)
    {
        Transfer(Ar, Hero.DashSpeedCmPerSecond);
        Transfer(Ar, Hero.bDashSliding);
        for (auto& Weapon : Hero.WeaponSlots)
        {
            Transfer(Ar, Weapon.FirearmClass);
            Transfer(Ar, Weapon.ProjectileClass);
        }
        Transfer(Ar, Combat.bHasRuntimeState);
        Transfer(Ar, Combat.bCombatActive);
        Transfer(Ar, Combat.LastAttackId);
        Transfer(Ar, Combat.NextEnemyRegistrationOrder);
        Transfer(Ar, Combat.Wave.LastApproachLocation);
        Transfer(Ar, Combat.Wave.bHasLastApproachLocation);
        Transfer(Ar, Combat.Wave.bHasLastCommit);
        Transfer(Ar, Combat.Wave.bPendingIntroduction);
        for (auto& Member : Combat.Wave.PendingMembers)
        {
            Transfer(Ar, Member.EntranceSlotIndex);
        }
        for (auto& Enemy : Combat.Enemies)
        {
            Transfer(Ar, Enemy.OccupiedRoomId);
            Transfer(Ar, Enemy.Barrier);
            Transfer(Ar, Enemy.bUsesGeneratedTuning);
            Transfer(Ar, Enemy.ConsecutivePathFailures);
            auto& Attack = Enemy.Attack;
            Transfer(Ar, Attack.PhaseAgeSeconds);
            Transfer(Ar, Attack.LockRemainingSeconds);
            Transfer(Ar, Attack.NextHeavyAdmissionSeconds);
            Transfer(Ar, Attack.NextStoneWaveSeconds);
            Transfer(Ar, Attack.NextShapeRefreshSeconds);
            Transfer(Ar, Attack.StraightRangeCm);
            Transfer(Ar, Attack.LockedStraightRangeCm);
            Transfer(Ar, Attack.CurrentRangesCm, MaxAttackVertices);
            Transfer(Ar, Attack.LockedRangesCm, MaxAttackVertices);
            Transfer(Ar, Attack.LockedStonebreakerReachCm, MaxAttackVertices);
            Transfer(Ar, Attack.CurrentStonebreakerReachCm, MaxAttackVertices);
        }
        for (auto& Projectile : Combat.Projectiles)
        {
            Transfer(Ar, Projectile.Origin);
            TransferBoundedText(Ar, Projectile.Cause, MaxNameBytes);
            Transfer(Ar, Projectile.bHasTrail);
            Transfer(Ar, Projectile.TrailLengthCm);
            Transfer(Ar, Projectile.TrailWidth);
            Transfer(Ar, Projectile.TrailFadeSeconds);
            Transfer(Ar, Projectile.TrailColor);
        }
        for (auto& Slot : SupportSlots)
        {
            Transfer(Ar, Slot.bBarrierRechargePending);
            Transfer(Ar, Slot.bSealActive);
        }
        for (auto& Campfire : Campfires)
        {
            Transfer(Ar, Campfire.bFadeWarningPending);
        }
    }
    if (RecordVersion >= 4)
    {
        Transfer(Ar, Launch.RewardWeaponId);
    }
    if (RecordVersion >= ResourceGatheringRecordVersion)
    {
        Transfer(Ar, Loot.AppliedResourceGatheringObjectiveId);
        Transfer(Ar, ResourceGatheringEarlyTargetCacheId);
        Transfer(Ar, ResourceGatheringSharedTargetCacheId);
        Transfer(Ar, ResourceGatheringFinalCacheId);
        Transfer(Ar, ResourceGatheringFinalGateId);
        Transfer(Ar, ResourceGatheringObjectiveAwards, MaxAwards);
    }
    if (RecordVersion >= ReconnaissanceRecordVersion)
    {
        Transfer(Ar, Reconnaissance.TargetRegionId);
        Transfer(Ar, Reconnaissance.ObjectiveId);
        Transfer(Ar, Reconnaissance.FirstLandmarkId);
        Transfer(Ar, Reconnaissance.SecondLandmarkId);
        Transfer(Ar, Reconnaissance.MapFindInstanceId);
        Transfer(Ar, ReconnaissanceFinalGateId);
    }
    else
    {
        if (Ar.IsLoading())
        {
            Reconnaissance = {};
            ReconnaissanceFinalGateId = NAME_None;
        }
        if (RunType == EGirlSaviorExpeditionResultRunType::Reconnaissance
            || Objective.Kind == EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks
            || Trigger == EGirlSaviorExpeditionCheckpointTrigger::ReconnaissanceLandmarkActivated
            || Reconnaissance != FGirlSaviorReconnaissanceSpec{} || !ReconnaissanceFinalGateId.IsNone()
            || Loot.Bag.IndividualFinds.ContainsByPredicate([](const auto& Find)
                { return Find.FindKind == EGirlSaviorRunFindKind::RegionMap; }))
        {
            Ar.SetError();
        }
    }
    if (RecordVersion >= PersonalRequestRecordVersion)
    {
        Transfer(Ar, Launch.PersonalRequestId);
    }
    else if (Ar.IsLoading())
    {
        Launch.PersonalRequestId = NAME_None;
    }
    if (RecordVersion >= TypeSnapshotRecordVersion)
    {
        FString SnapshotJson;
        if (Ar.IsSaving() && TypeSnapshot.IsSet()
            && !GirlSavior::ExpeditionSelection::TrySerializeExpeditionTypeSnapshot(TypeSnapshot, SnapshotJson))
        {
            Ar.SetError();
        }
        TransferBoundedText(Ar, SnapshotJson, MaxTypeSnapshotBytes);
        if (Ar.IsLoading())
        {
            TypeSnapshot = {};
            if (!Ar.IsError() && !SnapshotJson.IsEmpty()
                && (!GirlSavior::ExpeditionSelection::TryDeserializeExpeditionTypeSnapshot(SnapshotJson, TypeSnapshot)
                    || !TypeSnapshot.IsValid()))
            {
                Ar.SetError();
            }
        }
    }
    else if (Ar.IsLoading())
    {
        TypeSnapshot = {};
    }
    if (RecordVersion >= FiniteEncounterRecordVersion)
    {
        for (auto& Room : Route.Rooms)
        {
            Transfer(Ar, Room.FiniteEncounterRoles, MaxFiniteEncounterMembers);
        }
    }
    if (RecordVersion == FiniteEncounterRecordVersion)
    {
        Transfer(Ar, Combat.Wave.CommittedFiniteWaveGroups, MaxRooms);
    }
    else if (Ar.IsLoading())
    {
        Combat.Wave.CommittedFiniteWaveGroups.Reset();
    }
    if (RecordVersion >= FiniteEncounterBatchRecordVersion)
    {
        Transfer(Ar, Combat.Wave.FiniteEncounterSpawnedMembers, MaxRoomRows);
        for (auto& Member : Combat.Wave.PendingMembers)
        {
            Transfer(Ar, Member.FiniteRecipeMemberIndex);
        }
    }
    else if (Ar.IsLoading())
    {
        Combat.Wave.FiniteEncounterSpawnedMembers.Reset();
    }
    if (Route.IsRuntimeGenerated())
    {
        Transfer(Ar, Route.Runtime);
    }
    if (RecordVersion >= VisitRecordVersion)
    {
        Transfer(Ar, DepositedMaterials, MaxMaterials);
        Transfer(Ar, FrozenRescueChargeSeconds);
        Transfer(Ar, InactiveWeapons, 32);
        for (auto& Slot : InactiveWeapons)
        {
            Transfer(Ar, Slot.FirearmClass);
            Transfer(Ar, Slot.ProjectileClass);
        }
        Transfer(Ar, InactiveSupport, 32);
        for (auto& Slot : InactiveSupport)
        {
            Transfer(Ar, Slot.bBarrierRechargePending);
            Transfer(Ar, Slot.bSealActive);
        }
    }
    else if (Ar.IsLoading())
    {
        DepositedMaterials.Reset();
        InactiveWeapons.Reset();
        InactiveSupport.Reset();
        FrozenRescueChargeSeconds = 0.;
    }
    if (Ar.IsLoading() && !Ar.IsError()
        && (Route.IsRuntimeGenerated() ? !IsStructurallyValid() : !HasValidFiniteEncounterState()))
    {
        Ar.SetError();
    }
    return true;
}
