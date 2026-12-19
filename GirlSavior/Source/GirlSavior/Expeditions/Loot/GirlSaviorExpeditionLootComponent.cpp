#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"

#include "Algo/AllOf.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Progression/GirlSaviorRescueObjectiveReceipt.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Loot/GirlSaviorFinalReward.h"
#include "Math/RandomStream.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionLoot"

namespace
{
// Keep a distinct kill counter even when a pre-existing table only defines the basic melee cadence.
int32 KillsForRoleAward(const TMap<EGirlSaviorEnemyRole, int32>& Cadences, EGirlSaviorEnemyRole Role)
{
    if ((Role == EGirlSaviorEnemyRole::Shieldbearer || Role == EGirlSaviorEnemyRole::Summoner) && Cadences.FindRef(Role) <= 0)
    {
        return Cadences.FindChecked(EGirlSaviorEnemyRole::Pursuer);
    }
    return Cadences.FindChecked(Role);
}

struct FValidatedCacheAwards
{
    TArray<FGirlSaviorMaterialAward> Fixed;
    TOptional<TArray<FGirlSaviorMaterialAward>> LegacyFixed;
    TArray<FName> Pool;
    TArray<FGirlSaviorMaterialAward> AuthoredFixed;
    TArray<FName> AuthoredPool;
    bool bUsesFinalReward = false;
};

bool AreMaterialAwardRowsAvailable(const UDataTable* Table, TConstArrayView<FGirlSaviorMaterialAward> Awards)
{
    return IsValid(Table) && Table->GetRowStruct() == FGirlSaviorMaterialRow::StaticStruct()
        && Algo::AllOf(Awards, [Table](const FGirlSaviorMaterialAward& Award)
        {
            return Table->FindRow<FGirlSaviorMaterialRow>(Award.MaterialId, TEXT("ExpeditionMaterialAward"), false) != nullptr;
        });
}

bool ValidateRunInit(const FGirlSaviorRunLootInit& Init, TMap<FName, FValidatedCacheAwards>& OutCaches,
    TArray<FGirlSaviorMaterialAward>& OutHuntAwardTotal, FText& OutError)
{
    if (!Init.RunId.IsValid() || Init.MissionId.IsNone() || Init.RoomIds.IsEmpty()
        || Init.RoomIds.Contains(NAME_None) || !IsValid(Init.CombatLootProfile))
    {
        OutError = LOCTEXT("InvalidRun", "Не удалось связать добычу с комнатами вылазки.");
        return false;
    }
    if (!Init.CombatLootProfile->ValidateProfile(OutError))
    {
        return false;
    }
    if (Init.RescueObjectiveId.IsNone() != Init.RescueObjectiveAwards.IsEmpty()
        || (!Init.RescueObjectiveId.IsNone() && (!GirlSavior::Rescue::AreCanonicalAwards(Init.RescueObjectiveAwards)
            || !AreMaterialAwardRowsAvailable(Init.CombatLootProfile->MaterialTable, Init.RescueObjectiveAwards))))
    {
        OutError = LOCTEXT("InvalidRescueAwards", "Проверьте цель спасения и состав её награды.");
        return false;
    }
    if (!Init.PersonalRequestId.IsNone()
        && (Init.PersonalRequestId != GirlSavior::ExpeditionRequests::LioraCopperRingId
            || (Init.ResourceGathering.ObjectiveId.IsNone() && Init.RewardWeaponId.IsNone())))
    {
        OutError = LOCTEXT("InvalidRequestItem", "Данные личной просьбы не совпадают с вылазкой.");
        return false;
    }
    if (Init.WeaponPickupSourceId.IsNone() != Init.RewardWeaponId.IsNone())
    {
        OutError = LOCTEXT("InvalidWeaponSource", "У оружейной находки должны быть ключ точки подбора и ключ оружия.");
        return false;
    }
    const bool bHunt = !Init.HuntTargetInstanceId.IsNone();
    if (bHunt == Init.HuntEliteAwards.IsEmpty() || bHunt == Init.HuntObjectiveAwards.IsEmpty()
        || (bHunt && (!Init.RescueObjectiveId.IsNone() || !Init.WeaponPickupSourceId.IsNone()
            || !GirlSavior::Rescue::AreCanonicalAwards(Init.HuntEliteAwards)
            || !GirlSavior::Rescue::AreCanonicalAwards(Init.HuntObjectiveAwards))))
    {
        OutError = LOCTEXT("InvalidHuntAwards", "Проверьте цель охоты и обе её награды.");
        return false;
    }
    if (bHunt)
    {
        OutHuntAwardTotal = Init.HuntEliteAwards;
        if (!Algo::AllOf(Init.HuntObjectiveAwards, [&OutHuntAwardTotal](const FGirlSaviorMaterialAward& Award)
            {
                return GirlSavior::Loot::TryAccumulateMaterialAward(OutHuntAwardTotal, Award);
            }) || !AreMaterialAwardRowsAvailable(Init.CombatLootProfile->MaterialTable, OutHuntAwardTotal))
        {
            OutError = LOCTEXT("InvalidHuntAwardTotal", "Проверьте материалы и общий размер награды за охоту.");
            return false;
        }
    }
    if (!Init.ResourceGathering.IsEmpty() || !Init.ResourceGatheringFinalCacheId.IsNone())
    {
        const auto& Gathering = Init.ResourceGathering;
        if (!Gathering.Validate(Init.CombatLootProfile, OutError))
        {
            return false;
        }
        const FName FinalCacheId = Init.ResourceGatheringFinalCacheId;
        if (bHunt || !Init.RescueObjectiveId.IsNone() || !Init.WeaponPickupSourceId.IsNone()
            || Init.CacheDefinitions.Contains(Gathering.ObjectiveId)
            || FinalCacheId.IsNone() || FinalCacheId == Gathering.EarlyTargetCacheId || FinalCacheId == Gathering.SharedTargetCacheId
            || !Init.CacheDefinitions.Contains(Gathering.EarlyTargetCacheId)
            || !Init.CacheDefinitions.Contains(Gathering.SharedTargetCacheId) || !Init.CacheDefinitions.Contains(FinalCacheId)
            || Init.PuzzleCacheId == Gathering.EarlyTargetCacheId || Init.PuzzleCacheId == Gathering.SharedTargetCacheId
            || Init.PuzzleCacheId == FinalCacheId)
        {
            OutError = LOCTEXT("InvalidGatheringSources", "Назначьте два разных целевых тайника и отдельный финальный сундук.");
            return false;
        }
    }
    for (const FName CacheId : Init.WeaponGatedCacheIds)
    {
        if (Init.WeaponPickupSourceId.IsNone() || !Init.CacheDefinitions.Contains(CacheId))
        {
            OutError = LOCTEXT("InvalidCacheGate", "Сундук с условием должен ссылаться на действующую находку оружия.");
            return false;
        }
    }
    for (const FName CacheId : Init.RescueGatedCacheIds)
    {
        if (Init.RescueObjectiveId.IsNone() || !Init.CacheDefinitions.Contains(CacheId) || Init.WeaponGatedCacheIds.Contains(CacheId))
        {
            OutError = LOCTEXT("InvalidRescueCacheGate", "Сундук с условием спасения должен ссылаться на цель этой вылазки.");
            return false;
        }
    }
    for (const FName CacheId : Init.HuntGatedCacheIds)
    {
        if (!bHunt || !Init.CacheDefinitions.Contains(CacheId))
        {
            OutError = LOCTEXT("InvalidHuntCacheGate", "Сундук с условием охоты должен ссылаться на цель этой вылазки.");
            return false;
        }
    }

    const auto HasValidPuzzleCache = [&Init](FName CacheId, const TArray<FGirlSaviorMaterialAward>& Awards)
    {
        return !CacheId.IsNone() && Init.CacheDefinitions.Contains(CacheId)
            && !Init.WeaponGatedCacheIds.Contains(CacheId) && !Init.RescueGatedCacheIds.Contains(CacheId)
            && !Init.HuntGatedCacheIds.Contains(CacheId) && CacheId != Init.ResourceGatheringFinalCacheId
            && CacheId != Init.ResourceGathering.EarlyTargetCacheId && CacheId != Init.ResourceGathering.SharedTargetCacheId
            && GirlSavior::Rescue::AreCanonicalAwards(Awards)
            && AreMaterialAwardRowsAvailable(Init.CombatLootProfile->MaterialTable, Awards);
    };
    if (Init.PuzzleCacheId.IsNone() != Init.PuzzleCacheAwards.IsEmpty()
        || (!Init.PuzzleCacheId.IsNone() && (Init.RuntimePuzzleCacheAwards.Contains(Init.PuzzleCacheId)
            || !HasValidPuzzleCache(Init.PuzzleCacheId, Init.PuzzleCacheAwards))))
    {
        OutError = LOCTEXT("InvalidPuzzleCache", "Проверьте ключ сундука головоломки и состав его награды.");
        return false;
    }
    for (const auto& Entry : Init.RuntimePuzzleCacheAwards)
    {
        if (!HasValidPuzzleCache(Entry.Key, Entry.Value))
        {
            OutError = LOCTEXT("InvalidRuntimePuzzleCache", "Проверьте ключ и награду каждого сундука загадки.");
            return false;
        }
    }
    if (!Init.FloorTrialCacheId.IsNone() && !Init.RuntimePuzzleCacheAwards.Contains(Init.FloorTrialCacheId))
    {
        OutError = LOCTEXT("InvalidFloorTrialCache", "Проверьте сундук испытания и состав его награды.");
        return false;
    }
    for (const FName CacheId : Init.RestoredUnlockedPuzzleCacheIds)
    {
        if (!Init.RuntimePuzzleCacheAwards.Contains(CacheId))
        {
            OutError = LOCTEXT("InvalidRestoredPuzzleCache", "Сохранённое состояние загадки ссылается на неизвестный сундук.");
            return false;
        }
    }
    for (const auto& Entry : Init.RestoredRuntimeEncounterAwards)
    {
        if (Entry.Key.IsNone() || Init.CacheDefinitions.Contains(Entry.Key) || Entry.Key == Init.HuntTargetInstanceId
            || !GirlSavior::Rescue::AreCanonicalAwards(Entry.Value)
            || !AreMaterialAwardRowsAvailable(Init.CombatLootProfile->MaterialTable, Entry.Value))
        {
            OutError = LOCTEXT("InvalidRuntimeEncounterAward", "Проверьте источник и награду сохранённой боковой встречи.");
            return false;
        }
    }

    if (!Init.FinalRewardCacheId.IsNone()
        && (!Init.CacheDefinitions.Contains(Init.FinalRewardCacheId)
            || Init.FinalRewardCacheId == Init.PuzzleCacheId
            || Init.RuntimePuzzleCacheAwards.Contains(Init.FinalRewardCacheId)))
    {
        OutError = LOCTEXT("InvalidFinalRewardCache", "Не найден сундук для финальной награды.");
        return false;
    }
    for (const auto& Entry : Init.CacheDefinitions)
    {
        const auto* Definition = Entry.Value;
        if (Entry.Key.IsNone() || Entry.Key == Init.WeaponPickupSourceId || !IsValid(Definition))
        {
            OutError = LOCTEXT("InvalidCacheSource", "У каждого сундука должны быть отдельный ключ и определение награды.");
            return false;
        }
        auto& Cache = OutCaches.Add(Entry.Key);
        const auto* PuzzleAwards = Entry.Key == Init.PuzzleCacheId ? &Init.PuzzleCacheAwards
            : Init.RuntimePuzzleCacheAwards.Find(Entry.Key);
        if (PuzzleAwards)
        {
            if (Definition->DisplayName.IsEmptyOrWhitespace())
            {
                OutError = LOCTEXT("MissingPuzzleCacheName", "У сундука головоломки должно быть название.");
                return false;
            }
            Cache.Fixed = *PuzzleAwards;
            continue;
        }
        if (!Definition->TryValidateAwards(*Init.CombatLootProfile->MaterialTable, Cache.Fixed, OutError))
        {
            return false;
        }
        if (!Definition->SupplementalAwards.IsEmpty()
            && !Definition->TryValidateAwards(*Init.CombatLootProfile->MaterialTable, Cache.LegacyFixed.Emplace(), OutError, false))
        {
            return false;
        }
        Cache.Pool = Definition->RandomMaterialPool;
        if (Entry.Key == Init.FinalRewardCacheId)
        {
            using namespace GirlSavior::ExpeditionRewards;
            Cache.bUsesFinalReward = true;
            Cache.AuthoredFixed = Cache.Fixed;
            Cache.AuthoredPool = MoveTemp(Cache.Pool);
            Cache.Fixed.RemoveAll([&Init](const FGirlSaviorMaterialAward& Award)
            {
                const auto* Material = Init.CombatLootProfile->MaterialTable->FindRow<FGirlSaviorMaterialRow>(
                    Award.MaterialId, TEXT("FinalReward"), false);
                return Material && Material->Tier == EGirlSaviorMaterialTier::Unique;
            });
            for (const FName MaterialId : GetGeneralPool())
            {
                const auto* Material = Init.CombatLootProfile->MaterialTable->FindRow<FGirlSaviorMaterialRow>(
                    MaterialId, TEXT("FinalReward"), false);
                if (!Material || Material->Tier != EGirlSaviorMaterialTier::Unique)
                {
                    OutError = LOCTEXT("InvalidFinalRewardPool", "В таблице материалов отсутствует уникальная финальная награда.");
                    return false;
                }
                Cache.Pool.Add(MaterialId);
            }
        }
    }
    return true;
}

bool CanFitMaterialAwards(const TMap<FName, int32>& Counts, TConstArrayView<FGirlSaviorMaterialAward> Awards)
{
    return Algo::AllOf(Awards, [&Counts](const FGirlSaviorMaterialAward& Award)
    {
        return Counts.FindRef(Award.MaterialId) <= MAX_int32 - Award.Count;
    });
}

bool TryAddMaterialAwards(TMap<FName, int32>& Counts, TConstArrayView<FGirlSaviorMaterialAward> Awards,
    TConstArrayView<FGirlSaviorMaterialAward> ReservedAwards = {})
{
    TMap<FName, int32> Candidate = Counts;
    for (const auto& Award : Awards)
    {
        if (Award.MaterialId.IsNone() || Award.Count < 1)
        {
            return false;
        }
        int32& Count = Candidate.FindOrAdd(Award.MaterialId);
        if (Count > MAX_int32 - Award.Count)
        {
            return false;
        }
        Count += Award.Count;
    }
    if (!CanFitMaterialAwards(Candidate, ReservedAwards))
    {
        return false;
    }
    Counts = MoveTemp(Candidate);
    return true;
}

bool TryCountCombatAwards(const FGirlSaviorRunLootInit& Init, const FGirlSaviorRunLootSnapshot& Snapshot,
    int32& OutAwardedUnits)
{
    const auto& Profile = *Init.CombatLootProfile;
    int64 TotalAwardedUnits = 0;
    for (const auto& Entry : Snapshot.CombatByRoom)
    {
        const FGirlSaviorRoomLootState& Room = Entry.Value;
        if (!Init.RoomIds.Contains(Entry.Key) || Room.CreditedOrdinaryKills < 1)
        {
            return false;
        }

        int64 KillsByRoleTotal = 0;
        int64 EarnedUnits = 0;
        const bool bCountByRole = Profile.CountingMode == EGirlSaviorCombatLootCountingMode::PerRole;
        for (const auto& RoleCount : Room.KillsByRole)
        {
            if (!IsWaveEnemyRole(RoleCount.Key) || RoleCount.Value < 1)
            {
                return false;
            }
            KillsByRoleTotal += RoleCount.Value;
            if (bCountByRole)
            {
                EarnedUnits += RoleCount.Value / KillsForRoleAward(Profile.KillsPerAwardByRole, RoleCount.Key);
            }
        }

        if (!bCountByRole)
        {
            EarnedUnits = Room.CreditedOrdinaryKills / Profile.TotalKillsPerAward;
        }
        if (KillsByRoleTotal != Room.CreditedOrdinaryKills
            || Room.OrdinaryUnitsAwarded != FMath::Min<int64>(EarnedUnits, Profile.OrdinaryUnitsPerRoom))
        {
            return false;
        }
        TotalAwardedUnits += Room.OrdinaryUnitsAwarded;
    }

    if (TotalAwardedUnits > MAX_int32)
    {
        return false;
    }
    OutAwardedUnits = static_cast<int32>(TotalAwardedUnits);
    return true;
}

bool MatchesResolvedAwards(const TArray<FGirlSaviorMaterialAward>& Fixed, const TArray<FName>& Pool,
    const TArray<FGirlSaviorMaterialAward>& Saved)
{
    if (Pool.IsEmpty())
    {
        return Saved == Fixed;
    }
    return Pool.ContainsByPredicate([&](FName SelectedId)
    {
        auto Expected = Fixed;
        return GirlSavior::Loot::TryAccumulateMaterialAward(Expected, {SelectedId, 1}) && Saved == Expected;
    });
}

bool MatchesCacheAwards(const FValidatedCacheAwards& Cache, const TArray<FGirlSaviorMaterialAward>& Saved)
{
    if (MatchesResolvedAwards(Cache.Fixed, Cache.Pool, Saved))
    {
        return true;
    }
    const auto& LegacyPool = Cache.bUsesFinalReward ? Cache.AuthoredPool : Cache.Pool;
    return (Cache.bUsesFinalReward && MatchesResolvedAwards(Cache.AuthoredFixed, LegacyPool, Saved))
        || (Cache.LegacyFixed.IsSet() && MatchesResolvedAwards(*Cache.LegacyFixed, LegacyPool, Saved));
}

bool MatchesRescueObjective(const FGirlSaviorRescueObjectiveReceipt& Receipt, FGuid RunId, FName MissionId,
    FName HeroineId, const TArray<FGirlSaviorMaterialAward>& CanonicalAwards)
{
    return !HeroineId.IsNone() && Receipt.RunId == RunId && Receipt.MissionId == MissionId
        && Receipt.HeroineId == HeroineId && Receipt.Awards == CanonicalAwards;
}

bool ValidateSnapshot(const FGirlSaviorRunLootInit& Init, const TMap<FName, FValidatedCacheAwards>& Caches,
    TConstArrayView<FGirlSaviorMaterialAward> HuntAwardTotal, const FGirlSaviorRunLootSnapshot& Snapshot,
    const FGirlSaviorRescueObjectiveReceipt* VerifiedRescueReceipt)
{
    if (Snapshot.RunId != Init.RunId || Snapshot.MissionId != Init.MissionId || Snapshot.Caches.Num() != Caches.Num()
        || (!Snapshot.UnlockedPuzzleCacheId.IsNone() && Snapshot.UnlockedPuzzleCacheId != Init.PuzzleCacheId))
    {
        return false;
    }
    const bool bHuntAwardsApplied = !Snapshot.AppliedHuntEliteId.IsNone();
    if (Snapshot.AppliedHuntEliteId != Snapshot.AppliedHuntObjectiveId
        || (bHuntAwardsApplied && Snapshot.AppliedHuntEliteId != Init.HuntTargetInstanceId))
    {
        return false;
    }
    const auto& Gathering = Init.ResourceGathering;
    const auto* EarlyTarget = Snapshot.Caches.Find(Gathering.EarlyTargetCacheId);
    const auto* SharedTarget = Snapshot.Caches.Find(Gathering.SharedTargetCacheId);
    const bool bSharedTargetOpened = SharedTarget && SharedTarget->bOpened;
    const bool bGatheringAwardApplied = !Snapshot.AppliedResourceGatheringObjectiveId.IsNone();
    if (bSharedTargetOpened != bGatheringAwardApplied
        || (bGatheringAwardApplied && (Snapshot.AppliedResourceGatheringObjectiveId != Gathering.ObjectiveId
            || !EarlyTarget || !EarlyTarget->bOpened)))
    {
        return false;
    }

    int32 CombatAwardedUnits = 0;
    if (!TryCountCombatAwards(Init, Snapshot, CombatAwardedUnits))
    {
        return false;
    }
    TMap<FName, int32> ExpectedMaterialCounts;
    if (CombatAwardedUnits > 0)
    {
        ExpectedMaterialCounts.Add(Init.CombatLootProfile->OrdinaryMaterialId, CombatAwardedUnits);
    }
    for (const auto& Entry : Snapshot.Caches)
    {
        const auto* Definition = Caches.Find(Entry.Key);
        const auto& Cache = Entry.Value;
        if (!Definition || !MatchesCacheAwards(*Definition, Cache.ResolvedAwards)
            || (Cache.bOpened && Init.WeaponGatedCacheIds.Contains(Entry.Key)
                && !Snapshot.Bag.IndividualFinds.ContainsByPredicate([&Init](const auto& Find)
                    { return Find.FindKind == EGirlSaviorRunFindKind::Weapon && Find.SourceId == Init.WeaponPickupSourceId; }))
            || (Cache.bOpened && Init.RescueGatedCacheIds.Contains(Entry.Key) && Snapshot.AppliedRescueObjectiveId.IsNone())
            || (Cache.bOpened && Init.HuntGatedCacheIds.Contains(Entry.Key) && !bHuntAwardsApplied)
            || (Cache.bOpened && Entry.Key == Init.ResourceGatheringFinalCacheId && !bGatheringAwardApplied)
            || (Cache.bOpened && Entry.Key == Init.PuzzleCacheId && Snapshot.UnlockedPuzzleCacheId != Entry.Key)
            || (Cache.bOpened && Entry.Key != Init.FloorTrialCacheId && Init.RuntimePuzzleCacheAwards.Contains(Entry.Key)
                && !Init.RestoredUnlockedPuzzleCacheIds.Contains(Entry.Key))
            || (Cache.bOpened && !TryAddMaterialAwards(ExpectedMaterialCounts, Cache.ResolvedAwards)))
        {
            return false;
        }
    }

    if (Snapshot.AppliedRescueObjectiveId.IsNone())
    {
        if (!CanFitMaterialAwards(ExpectedMaterialCounts, Init.RescueObjectiveAwards))
        {
            return false;
        }
    }
    else if (Snapshot.AppliedRescueObjectiveId != Init.RescueObjectiveId
        || !VerifiedRescueReceipt || !MatchesRescueObjective(*VerifiedRescueReceipt, Init.RunId, Init.MissionId,
            Init.RescueObjectiveId, Init.RescueObjectiveAwards)
        || !TryAddMaterialAwards(ExpectedMaterialCounts, Init.RescueObjectiveAwards))
    {
        return false;
    }
    if (bHuntAwardsApplied ? !TryAddMaterialAwards(ExpectedMaterialCounts, HuntAwardTotal)
        : !CanFitMaterialAwards(ExpectedMaterialCounts, HuntAwardTotal))
    {
        return false;
    }
    if (bGatheringAwardApplied && !TryAddMaterialAwards(ExpectedMaterialCounts, Gathering.ObjectiveAwards))
    {
        return false;
    }
    for (const auto& Entry : Init.RestoredRuntimeEncounterAwards)
    {
        if (!TryAddMaterialAwards(ExpectedMaterialCounts, Entry.Value)) { return false; }
    }

    const auto& Finds = Snapshot.Bag.IndividualFinds;
    if (Finds.Num() > 1)
    {
        return false;
    }
    if (!Finds.IsEmpty())
    {
        const auto& Find = Finds[0];
        const bool bValidMap = !Init.Reconnaissance.TargetRegionId.IsNone()
            && Find == Init.Reconnaissance.MakeRegionMapFind(Init.RunId);
        const bool bValidWeapon = !Init.WeaponPickupSourceId.IsNone() && Find.FindInstanceId.IsValid()
            && Find.FindKind == EGirlSaviorRunFindKind::Weapon
            && Find.DefinitionId == Init.RewardWeaponId && Find.SourceId == Init.WeaponPickupSourceId;
        const bool bValidRequestItem = !Init.PersonalRequestId.IsNone()
            && Find == GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(Init.RunId);
        if (!bValidMap && !bValidWeapon && !bValidRequestItem)
        {
            return false;
        }
    }
    for (const auto& Deposit : Init.PreviouslyDepositedMaterials)
    {
        auto* Earned = ExpectedMaterialCounts.Find(Deposit.Key);
        if (!Earned || Deposit.Value <= 0 || *Earned < Deposit.Value) { return false; }
        *Earned -= Deposit.Value;
        if (!*Earned) { ExpectedMaterialCounts.Remove(Deposit.Key); }
    }
    return ExpectedMaterialCounts.OrderIndependentCompareEqual(Snapshot.Bag.MaterialCounts);
}
}

bool UGirlSaviorExpeditionLootComponent::TryInitializeRun(const FGirlSaviorRunLootInit& Init, FText& OutError,
    FRandomStream* RandomStream)
{
    if (!Init.RestoredUnlockedPuzzleCacheIds.IsEmpty() || !Init.RestoredRuntimeEncounterAwards.IsEmpty())
    {
        OutError = LOCTEXT("UnexpectedRestoredLootState", "Новая вылазка не может получить добычу из сохранённого состояния.");
        return false;
    }
    if (HasActiveRun())
    {
        OutError = LOCTEXT("AlreadyInitialized", "Добыча для текущей вылазки уже настроена.");
        return false;
    }
    TMap<FName, FValidatedCacheAwards> Caches;
    TArray<FGirlSaviorMaterialAward> ValidatedHuntAwardTotal;
    if (!ValidateRunInit(Init, Caches, ValidatedHuntAwardTotal, OutError))
    {
        return false;
    }

    FGirlSaviorRunLootSnapshot Snapshot;
    Snapshot.RunId = Init.RunId;
    Snapshot.MissionId = Init.MissionId;
    TArray<FName> CacheIds;
    Caches.GetKeys(CacheIds);
    CacheIds.Sort(FNameLexicalLess());
    FRandomStream NewRunStream(static_cast<int32>(GetTypeHash(FGuid::NewGuid())));
    FRandomStream& Stream = RandomStream ? *RandomStream : NewRunStream;
    FName HuntMaterial;
    if (!Init.FinalRewardCacheId.IsNone() && !Init.HuntTargetInstanceId.IsNone())
    {
        using namespace GirlSavior::ExpeditionRewards;
        HuntMaterial = ForWeapon(Init.HuntRewardTargetId);
        if (HuntMaterial.IsNone())
        {
            HuntMaterial = ForSupportSkill(Init.HuntRewardTargetId);
        }
        if (HuntMaterial.IsNone())
        {
            OutError = LOCTEXT("InvalidHuntRewardTarget", "Выберите цель охоты для финальной награды.");
            return false;
        }
    }
    for (const FName CacheId : CacheIds)
    {
        const auto& Definition = Caches.FindChecked(CacheId);
        auto& Resolved = Snapshot.Caches.Add(CacheId).ResolvedAwards;
        Resolved = Definition.Fixed;
        if (!Definition.Pool.IsEmpty())
        {
            const FName AwardId = Definition.bUsesFinalReward && !HuntMaterial.IsNone()
                ? HuntMaterial : Definition.Pool[Stream.RandRange(0, Definition.Pool.Num() - 1)];
            if (!GirlSavior::Loot::TryAccumulateMaterialAward(Resolved, {AwardId, 1}))
            {
                OutError = LOCTEXT("InvalidCacheRoll", "Не удалось подготовить награду сундука.");
                return false;
            }
        }
    }
    AdoptRun(Init, MoveTemp(Snapshot), MoveTemp(ValidatedHuntAwardTotal));
    return true;
}

bool UGirlSaviorExpeditionLootComponent::TryRestoreRunLoot(const FGirlSaviorRunLootInit& Init,
    const FGirlSaviorRunLootSnapshot& Snapshot, FText& OutError, const FGirlSaviorRescueObjectiveReceipt* VerifiedRescueReceipt)
{
    if (HasActiveRun())
    {
        OutError = LOCTEXT("AlreadyInitialized", "Добыча для текущей вылазки уже настроена.");
        return false;
    }
    TMap<FName, FValidatedCacheAwards> Caches;
    TArray<FGirlSaviorMaterialAward> ValidatedHuntAwardTotal;
    if (!ValidateRunInit(Init, Caches, ValidatedHuntAwardTotal, OutError))
    {
        return false;
    }
    if (!ValidateSnapshot(Init, Caches, ValidatedHuntAwardTotal, Snapshot, VerifiedRescueReceipt))
    {
        OutError = LOCTEXT("InvalidSnapshot", "Сумка или счётчики добычи не совпадают с данными вылазки.");
        return false;
    }
    AdoptRun(Init, Snapshot, MoveTemp(ValidatedHuntAwardTotal));
    return true;
}

void UGirlSaviorExpeditionLootComponent::AdoptRun(const FGirlSaviorRunLootInit& Init, FGirlSaviorRunLootSnapshot Snapshot,
    TArray<FGirlSaviorMaterialAward> InHuntAwardTotal)
{
    Snapshot.FinalRewardCacheId = Init.FinalRewardCacheId;
    const UGirlSaviorCombatLootProfile& Profile = *Init.CombatLootProfile;
    MaterialTable = Profile.MaterialTable;
    Rules = {Profile.OrdinaryMaterialId, Profile.OrdinaryUnitsPerRoom, Profile.CountingMode,
        Profile.TotalKillsPerAward, Profile.KillsPerAwardByRole};
    RoomIds = Init.RoomIds;
    WeaponPickupSourceId = Init.WeaponPickupSourceId;
    PersonalRequestId = Init.PersonalRequestId;
    RewardWeaponId = Init.RewardWeaponId;
    WeaponGatedCacheIds = Init.WeaponGatedCacheIds;
    RescueGatedCacheIds = Init.RescueGatedCacheIds;
    RescueObjectiveId = Init.RescueObjectiveId;
    RescueObjectiveAwards = Init.RescueObjectiveAwards;
    HuntGatedCacheIds = Init.HuntGatedCacheIds;
    HuntTargetInstanceId = Init.HuntTargetInstanceId;
    HuntEliteAwards = Init.HuntEliteAwards;
    HuntObjectiveAwards = Init.HuntObjectiveAwards;
    HuntAwardTotal = MoveTemp(InHuntAwardTotal);
    PuzzleCacheId = Init.PuzzleCacheId;
    for (const auto& Entry : Init.RuntimePuzzleCacheAwards)
    {
        RuntimePuzzleCacheIds.Add(Entry.Key);
    }
    FloorTrialCacheId = Init.FloorTrialCacheId;
    UnlockedRuntimePuzzleCacheIds = Init.RestoredUnlockedPuzzleCacheIds;
    ResourceGathering = Init.ResourceGathering;
    ResourceGatheringFinalCacheId = Init.ResourceGatheringFinalCacheId;
    Reconnaissance = Init.Reconnaissance;
    State = MoveTemp(Snapshot);
    OnRunLootStateReplaced.Broadcast();
}

bool UGirlSaviorExpeditionLootComponent::TryAddRunMaterialAwards(TConstArrayView<FGirlSaviorMaterialAward> Awards)
{
    return TryAddMaterialAwards(State.Bag.MaterialCounts, Awards, GetReservedObjectiveMaterialAwards());
}

TConstArrayView<FGirlSaviorMaterialAward> UGirlSaviorExpeditionLootComponent::GetReservedObjectiveMaterialAwards() const
{
    if (!HuntTargetInstanceId.IsNone())
    {
        return State.AppliedHuntObjectiveId.IsNone() ? TConstArrayView<FGirlSaviorMaterialAward>(HuntAwardTotal)
            : TConstArrayView<FGirlSaviorMaterialAward>();
    }
    return State.AppliedRescueObjectiveId.IsNone() ? TConstArrayView<FGirlSaviorMaterialAward>(RescueObjectiveAwards)
        : TConstArrayView<FGirlSaviorMaterialAward>();
}

bool UGirlSaviorExpeditionLootComponent::RecordCreditedOrdinaryKill(FName RoomId, EGirlSaviorEnemyRole EnemyRole)
{
    if (!HasActiveRun() || !HasRoom(RoomId) || !IsWaveEnemyRole(EnemyRole))
    {
        return false;
    }

    FGirlSaviorRoomLootState Candidate = State.CombatByRoom.FindRef(RoomId);
    if (Candidate.CreditedOrdinaryKills == MAX_int32)
    {
        return false;
    }
    ++Candidate.CreditedOrdinaryKills;
    const int32 RoleKills = ++Candidate.KillsByRole.FindOrAdd(EnemyRole);

    const bool bCountByRole = Rules.CountingMode == EGirlSaviorCombatLootCountingMode::PerRole;
    const int32 KillCount = bCountByRole ? RoleKills : Candidate.CreditedOrdinaryKills;
    const int32 Cadence = bCountByRole ? KillsForRoleAward(Rules.KillsPerAwardByRole, EnemyRole) : Rules.TotalKillsPerAward;
    const bool bAwardDue = Candidate.OrdinaryUnitsAwarded < Rules.OrdinaryUnitsPerRoom && KillCount % Cadence == 0;
    if (!bAwardDue)
    {
        State.CombatByRoom.Add(RoomId, MoveTemp(Candidate));
        return true;
    }

    FGirlSaviorLootCommit Commit;
    Commit.MaterialAwards.Add({Rules.OrdinaryMaterialId, 1});
    if (!TryAddRunMaterialAwards(Commit.MaterialAwards))
    {
        return false;
    }

    ++Candidate.OrdinaryUnitsAwarded;
    State.CombatByRoom.Add(RoomId, MoveTemp(Candidate));
    PublishLoot(MoveTemp(Commit));
    return true;
}

bool UGirlSaviorExpeditionLootComponent::TryUnlockPuzzleCache(FName CacheId)
{
    if (HasActiveRun() && CacheId != FloorTrialCacheId && RuntimePuzzleCacheIds.Contains(CacheId))
    {
        bool bWasUnlocked = false;
        UnlockedRuntimePuzzleCacheIds.Add(CacheId, &bWasUnlocked);
        return !bWasUnlocked;
    }
    if (!HasActiveRun() || CacheId.IsNone() || CacheId != PuzzleCacheId || !State.UnlockedPuzzleCacheId.IsNone())
    {
        return false;
    }
    State.UnlockedPuzzleCacheId = CacheId;
    return true;
}

bool UGirlSaviorExpeditionLootComponent::IsPuzzleCacheUnlocked(FName CacheId) const
{
    return HasActiveRun() && !CacheId.IsNone()
        && (State.UnlockedPuzzleCacheId == CacheId || UnlockedRuntimePuzzleCacheIds.Contains(CacheId));
}

bool UGirlSaviorExpeditionLootComponent::TryOpenCache(FName CacheId, FText& OutError)
{
    auto* Cache = HasActiveRun() ? State.Caches.Find(CacheId) : nullptr;
    if (!Cache || Cache->bOpened || CacheId == FloorTrialCacheId
        || (WeaponGatedCacheIds.Contains(CacheId) && GetCollectedWeaponId(WeaponPickupSourceId).IsNone())
        || (RescueGatedCacheIds.Contains(CacheId) && State.AppliedRescueObjectiveId != RescueObjectiveId)
        || (HuntGatedCacheIds.Contains(CacheId) && State.AppliedHuntObjectiveId != HuntTargetInstanceId)
        || CacheId == ResourceGathering.SharedTargetCacheId
        || (CacheId == ResourceGatheringFinalCacheId && State.AppliedResourceGatheringObjectiveId.IsNone())
        || ((CacheId == PuzzleCacheId || RuntimePuzzleCacheIds.Contains(CacheId)) && !IsPuzzleCacheUnlocked(CacheId))
        || !TryAddRunMaterialAwards(Cache->ResolvedAwards))
    {
        OutError = LOCTEXT("CacheUnavailable", "Не удалось забрать содержимое сундука.");
        return false;
    }
    Cache->bOpened = true;
    FGirlSaviorLootCommit Commit;
    Commit.SourceKind = EGirlSaviorLootSourceKind::Cache;
    Commit.MaterialAwards = Cache->ResolvedAwards;
    OutError = FText::GetEmpty();
    PublishLoot(MoveTemp(Commit));
    return true;
}

bool UGirlSaviorExpeditionLootComponent::TryStageFloorTrialCacheClaim(
    FName CacheId, FGirlSaviorRunLootSnapshot& OutSnapshot) const
{
    const auto* Cache = HasActiveRun() && CacheId == FloorTrialCacheId ? State.Caches.Find(CacheId) : nullptr;
    if (!Cache || Cache->bOpened)
    {
        return false;
    }

    auto Candidate = State;
    if (!TryAddMaterialAwards(Candidate.Bag.MaterialCounts, Cache->ResolvedAwards, GetReservedObjectiveMaterialAwards()))
    {
        return false;
    }
    Candidate.Caches.FindChecked(CacheId).bOpened = true;
    OutSnapshot = MoveTemp(Candidate);
    return true;
}

bool UGirlSaviorExpeditionLootComponent::TryApplyVerifiedFloorTrialCacheClaim(const FGirlSaviorRunLootSnapshot& Snapshot)
{
    FGirlSaviorRunLootSnapshot Expected;
    if (!TryStageFloorTrialCacheClaim(FloorTrialCacheId, Expected)
        || !FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&Expected, &Snapshot, 0))
    {
        return false;
    }
    State = Snapshot;
    return true;
}

void UGirlSaviorExpeditionLootComponent::PublishVerifiedFloorTrialCacheAward()
{
    const auto* Cache = State.Caches.Find(FloorTrialCacheId);
    if (HasActiveRun() && Cache && Cache->bOpened)
    {
        FGirlSaviorLootCommit Commit;
        Commit.SourceKind = EGirlSaviorLootSourceKind::Cache;
        Commit.MaterialAwards = Cache->ResolvedAwards;
        PublishLoot(MoveTemp(Commit));
    }
}

bool UGirlSaviorExpeditionLootComponent::TryStageResourceGatheringCompletion(FName SharedCacheId,
    FGirlSaviorRunLootSnapshot& OutSnapshot, FText& OutError) const
{
    const auto* SharedCache = State.Caches.Find(SharedCacheId);
    if (!HasActiveRun() || ResourceGathering.ObjectiveId.IsNone() || SharedCacheId != ResourceGathering.SharedTargetCacheId
        || !SharedCache || SharedCache->bOpened || !IsCacheOpened(ResourceGathering.EarlyTargetCacheId)
        || !State.AppliedResourceGatheringObjectiveId.IsNone())
    {
        OutError = LOCTEXT("GatheringTargetUnavailable", "Сначала откройте отмеченный тайник у раннего выхода.");
        return false;
    }

    auto Candidate = State;
    if (!TryAddMaterialAwards(Candidate.Bag.MaterialCounts, SharedCache->ResolvedAwards)
        || !TryAddMaterialAwards(Candidate.Bag.MaterialCounts, ResourceGathering.ObjectiveAwards))
    {
        OutError = LOCTEXT("GatheringAwardsDidNotFit", "Не удалось добавить награду за сбор ресурсов в сумку.");
        return false;
    }
    Candidate.Caches.FindChecked(SharedCacheId).bOpened = true;
    Candidate.AppliedResourceGatheringObjectiveId = ResourceGathering.ObjectiveId;
    OutSnapshot = MoveTemp(Candidate);
    OutError = FText::GetEmpty();
    return true;
}

bool UGirlSaviorExpeditionLootComponent::TryApplyVerifiedResourceGatheringCompletion(
    const FGirlSaviorRunLootSnapshot& Snapshot)
{
    FGirlSaviorRunLootSnapshot Expected;
    FText Error;
    if (!TryStageResourceGatheringCompletion(ResourceGathering.SharedTargetCacheId, Expected, Error)
        || !FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&Expected, &Snapshot, 0))
    {
        return false;
    }

    State = Snapshot;
    bHasUnpublishedResourceGatheringAwards = true;
    return true;
}

void UGirlSaviorExpeditionLootComponent::PublishVerifiedResourceGatheringAwards()
{
    const auto* SharedCache = State.Caches.Find(ResourceGathering.SharedTargetCacheId);
    if (!bHasUnpublishedResourceGatheringAwards || !HasActiveRun() || !SharedCache || !SharedCache->bOpened)
    {
        return;
    }

    bHasUnpublishedResourceGatheringAwards = false;
    FGirlSaviorLootCommit CacheCommit;
    CacheCommit.RunId = State.RunId;
    CacheCommit.SourceKind = EGirlSaviorLootSourceKind::Cache;
    CacheCommit.MaterialAwards = SharedCache->ResolvedAwards;
    FGirlSaviorLootCommit ObjectiveCommit;
    ObjectiveCommit.RunId = State.RunId;
    ObjectiveCommit.SourceKind = EGirlSaviorLootSourceKind::Objective;
    ObjectiveCommit.MaterialAwards = ResourceGathering.ObjectiveAwards;
    PublishLoot(MoveTemp(CacheCommit));
    if (State.RunId == ObjectiveCommit.RunId)
    {
        PublishLoot(MoveTemp(ObjectiveCommit));
    }
}

bool UGirlSaviorExpeditionLootComponent::HasPersonalRequestItem() const
{
    return HasActiveRun() && !PersonalRequestId.IsNone()
        && State.Bag.IndividualFinds.Contains(GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(State.RunId));
}

bool UGirlSaviorExpeditionLootComponent::TryStagePersonalRequestItem(FGirlSaviorRunLootSnapshot& OutSnapshot) const
{
    if (!HasActiveRun() || PersonalRequestId.IsNone() || HasPersonalRequestItem())
    {
        return false;
    }
    OutSnapshot = State;
    OutSnapshot.Bag.IndividualFinds.Add(GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(State.RunId));
    return true;
}

bool UGirlSaviorExpeditionLootComponent::TryApplyVerifiedPersonalRequestItem(const FGirlSaviorRunLootSnapshot& Snapshot)
{
    FGirlSaviorRunLootSnapshot Expected;
    if (!TryStagePersonalRequestItem(Expected)
        || !FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&Expected, &Snapshot, 0))
    {
        return false;
    }
    State = Snapshot;
    FGirlSaviorLootCommit Commit;
    Commit.SourceKind = EGirlSaviorLootSourceKind::Pickup;
    Commit.IndividualFinds = State.Bag.IndividualFinds;
    PublishLoot(MoveTemp(Commit));
    return true;
}

bool UGirlSaviorExpeditionLootComponent::TryStageReconnaissanceMap(FGirlSaviorRunLootSnapshot& OutSnapshot, FText& OutError) const
{
    if (!HasActiveRun() || Reconnaissance.TargetRegionId.IsNone() != Reconnaissance.MapFindInstanceId.IsNone()
        || !State.Bag.IndividualFinds.IsEmpty())
    {
        OutError = LOCTEXT("RegionMapUnavailable", "Не удалось получить карту региона.");
        return false;
    }
    OutSnapshot = State;
    if (!Reconnaissance.TargetRegionId.IsNone())
        OutSnapshot.Bag.IndividualFinds.Add(Reconnaissance.MakeRegionMapFind(State.RunId));
    OutError = FText::GetEmpty();
    return true;
}

bool UGirlSaviorExpeditionLootComponent::TryApplyVerifiedReconnaissanceMap(const FGirlSaviorRunLootSnapshot& Snapshot)
{
    FGirlSaviorRunLootSnapshot Expected;
    FText Error;
    if (!TryStageReconnaissanceMap(Expected, Error)
        || !FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&Expected, &Snapshot, 0))
    {
        return false;
    }
    State = Snapshot;
    bHasUnpublishedReconnaissanceMap = !Reconnaissance.TargetRegionId.IsNone();
    return true;
}

void UGirlSaviorExpeditionLootComponent::PublishVerifiedReconnaissanceMap()
{
    if (!bHasUnpublishedReconnaissanceMap || !HasActiveRun())
    {
        return;
    }
    bHasUnpublishedReconnaissanceMap = false;
    FGirlSaviorLootCommit Commit;
    Commit.SourceKind = EGirlSaviorLootSourceKind::Objective;
    Commit.IndividualFinds = State.Bag.IndividualFinds;
    PublishLoot(MoveTemp(Commit));
}

bool UGirlSaviorExpeditionLootComponent::TryCollectWeapon(FName SourceId, FName WeaponId, FText& OutError)
{
    if (!HasActiveRun() || SourceId.IsNone() || SourceId != WeaponPickupSourceId || WeaponId != RewardWeaponId
        || !GetCollectedWeaponId(SourceId).IsNone())
    {
        OutError = LOCTEXT("WeaponUnavailable", "Не удалось забрать оружие.");
        return false;
    }
    FGirlSaviorRunFind Find{FGuid::NewGuid(), EGirlSaviorRunFindKind::Weapon, WeaponId, SourceId};
    State.Bag.IndividualFinds.Add(Find);
    FGirlSaviorLootCommit Commit;
    Commit.SourceKind = EGirlSaviorLootSourceKind::Pickup;
    Commit.IndividualFinds.Add(Find);
    OutError = FText::GetEmpty();
    PublishLoot(MoveTemp(Commit));
    return true;
}

EGirlSaviorRescueAwardResult UGirlSaviorExpeditionLootComponent::TryAddRescueAwardsToSnapshot(
    const FGirlSaviorRescueObjectiveReceipt& Receipt, FGirlSaviorRunLootSnapshot& Snapshot) const
{
    if (!Snapshot.RunId.IsValid()
        || !MatchesRescueObjective(Receipt, Snapshot.RunId, Snapshot.MissionId, RescueObjectiveId, RescueObjectiveAwards))
    {
        return EGirlSaviorRescueAwardResult::Rejected;
    }
    if (Snapshot.AppliedRescueObjectiveId == RescueObjectiveId)
    {
        return EGirlSaviorRescueAwardResult::AlreadyApplied;
    }
    if (!AreMaterialAwardRowsAvailable(MaterialTable, Receipt.Awards)
        || !TryAddMaterialAwards(Snapshot.Bag.MaterialCounts, Receipt.Awards))
    {
        return EGirlSaviorRescueAwardResult::Rejected;
    }

    Snapshot.AppliedRescueObjectiveId = RescueObjectiveId;
    return EGirlSaviorRescueAwardResult::Applied;
}

EGirlSaviorRescueAwardResult UGirlSaviorExpeditionLootComponent::TryProjectRescueAwards(
    const FGirlSaviorRescueObjectiveReceipt& Receipt, FGirlSaviorRunLootSnapshot& OutSnapshot) const
{
    OutSnapshot = {};
    FGirlSaviorRunLootSnapshot Candidate = State;
    const auto Result = TryAddRescueAwardsToSnapshot(Receipt, Candidate);
    if (Result == EGirlSaviorRescueAwardResult::Applied)
    {
        OutSnapshot = MoveTemp(Candidate);
    }
    return Result;
}

EGirlSaviorRescueAwardResult UGirlSaviorExpeditionLootComponent::TryApplyVerifiedRescueAwards(
    const FGirlSaviorRescueObjectiveReceipt& Receipt, FGirlSaviorLootCommit& OutCommit)
{
    OutCommit = {};
    const auto Result = TryAddRescueAwardsToSnapshot(Receipt, State);
    if (Result != EGirlSaviorRescueAwardResult::Applied)
    {
        return Result;
    }

    // Publish only after the encounter has applied its own completion state.
    OutCommit.RunId = State.RunId;
    OutCommit.SourceKind = EGirlSaviorLootSourceKind::Objective;
    OutCommit.MaterialAwards = Receipt.Awards;
    return EGirlSaviorRescueAwardResult::Applied;
}

void UGirlSaviorExpeditionLootComponent::PublishVerifiedRescueAwards(const FGirlSaviorLootCommit& Commit) const
{
    if (HasActiveRun() && !State.AppliedRescueObjectiveId.IsNone() && Commit.RunId == State.RunId
        && Commit.SourceKind == EGirlSaviorLootSourceKind::Objective
        && Commit.MaterialAwards == RescueObjectiveAwards && Commit.IndividualFinds.IsEmpty())
    {
        PublishLoot(Commit);
    }
}

EGirlSaviorHuntAwardResult UGirlSaviorExpeditionLootComponent::TryCommitHuntAwards(
    FGuid RunId, FName TargetInstanceId, FGirlSaviorHuntLootCommits& OutCommits)
{
    using EResult = EGirlSaviorHuntAwardResult;
    OutCommits = {};
    if (!HasActiveRun() || RunId != State.RunId || TargetInstanceId.IsNone() || TargetInstanceId != HuntTargetInstanceId)
    {
        return EResult::Rejected;
    }
    if (State.AppliedHuntEliteId == TargetInstanceId && State.AppliedHuntObjectiveId == TargetInstanceId)
    {
        return EResult::AlreadyApplied;
    }
    if (!State.AppliedHuntEliteId.IsNone() || !State.AppliedHuntObjectiveId.IsNone()
        || !AreMaterialAwardRowsAvailable(MaterialTable, HuntAwardTotal)
        || !TryAddMaterialAwards(State.Bag.MaterialCounts, HuntAwardTotal))
    {
        return EResult::Rejected;
    }

    State.AppliedHuntEliteId = TargetInstanceId;
    State.AppliedHuntObjectiveId = TargetInstanceId;
    OutCommits.Elite = {RunId, EGirlSaviorLootSourceKind::Combat, HuntEliteAwards};
    OutCommits.Objective = {RunId, EGirlSaviorLootSourceKind::Objective, HuntObjectiveAwards};
    return EResult::Applied;
}

void UGirlSaviorExpeditionLootComponent::PublishHuntAwards(const FGirlSaviorHuntLootCommits& Commits) const
{
    if (HasActiveRun() && !HuntTargetInstanceId.IsNone()
        && State.AppliedHuntEliteId == HuntTargetInstanceId && State.AppliedHuntObjectiveId == HuntTargetInstanceId
        && Commits.Elite.RunId == State.RunId && Commits.Elite.SourceKind == EGirlSaviorLootSourceKind::Combat
        && Commits.Elite.MaterialAwards == HuntEliteAwards && Commits.Elite.IndividualFinds.IsEmpty()
        && Commits.Objective.RunId == State.RunId && Commits.Objective.SourceKind == EGirlSaviorLootSourceKind::Objective
        && Commits.Objective.MaterialAwards == HuntObjectiveAwards && Commits.Objective.IndividualFinds.IsEmpty())
    {
        PublishLoot(Commits.Elite);
        if (State.RunId == Commits.Objective.RunId)
        {
            PublishLoot(Commits.Objective);
        }
    }
}

#if !UE_BUILD_SHIPPING
bool UGirlSaviorExpeditionLootComponent::TryGrantFeedFixtureMaterials(const TArray<FGirlSaviorMaterialAward>& Awards)
{
    if (!HasActiveRun() || Awards.IsEmpty())
    {
        return false;
    }
    FGirlSaviorLootCommit Commit;
    Commit.SourceKind = EGirlSaviorLootSourceKind::Objective;
    for (const auto& Award : Awards)
    {
        if (!MaterialTable->FindRow<FGirlSaviorMaterialRow>(Award.MaterialId, TEXT("LootFeedFixture"), false)
            || !GirlSavior::Loot::TryAccumulateMaterialAward(Commit.MaterialAwards, Award))
        {
            return false;
        }
    }
    if (!TryAddRunMaterialAwards(Commit.MaterialAwards))
    {
        return false;
    }
    PublishLoot(MoveTemp(Commit));
    return true;
}
#endif

bool UGirlSaviorExpeditionLootComponent::IsCacheOpened(FName CacheId) const
{
    const auto* Cache = State.Caches.Find(CacheId);
    return Cache && Cache->bOpened;
}

int32 UGirlSaviorExpeditionLootComponent::GetResourceGatheringTargetCount() const
{
    return static_cast<int32>(IsCacheOpened(ResourceGathering.EarlyTargetCacheId))
        + static_cast<int32>(IsCacheOpened(ResourceGathering.SharedTargetCacheId));
}

FName UGirlSaviorExpeditionLootComponent::GetCollectedWeaponId(FName SourceId) const
{
    const auto* Find = State.Bag.IndividualFinds.FindByPredicate([SourceId](const auto& Entry)
    {
        return Entry.SourceId == SourceId && Entry.FindKind == EGirlSaviorRunFindKind::Weapon;
    });
    return Find ? Find->DefinitionId : NAME_None;
}

void UGirlSaviorExpeditionLootComponent::PublishLoot(FGirlSaviorLootCommit Commit) const
{
    Commit.RunId = State.RunId;
    const UWorld* World = GetWorld();
    Commit.GameTimeSeconds = World ? World->GetTimeSeconds() : 0.0;
    OnLootCommitted.Broadcast(Commit);
}

void UGirlSaviorExpeditionLootComponent::ResetRun()
{
    bHasUnpublishedReconnaissanceMap = false;
    bHasUnpublishedResourceGatheringAwards = false;
    const bool bWasActive = HasActiveRun();
    State = {};
    MaterialTable = nullptr;
    RoomIds.Reset();
    Rules = {};
    WeaponPickupSourceId = NAME_None;
    PersonalRequestId = NAME_None;
    RewardWeaponId = NAME_None;
    WeaponGatedCacheIds.Reset();
    RescueGatedCacheIds.Reset();
    RescueObjectiveId = NAME_None;
    RescueObjectiveAwards.Reset();
    HuntGatedCacheIds.Reset();
    HuntTargetInstanceId = NAME_None;
    HuntEliteAwards.Reset();
    HuntObjectiveAwards.Reset();
    HuntAwardTotal.Reset();
    PuzzleCacheId = NAME_None;
    FloorTrialCacheId = NAME_None;
    RuntimePuzzleCacheIds.Reset();
    UnlockedRuntimePuzzleCacheIds.Reset();
    ResourceGathering = {};
    ResourceGatheringFinalCacheId = NAME_None;
    Reconnaissance = {};
    if (bWasActive)
    {
        OnRunLootStateReplaced.Broadcast();
    }
}

void UGirlSaviorExpeditionLootComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    OnLootCommitted.Clear();
    OnRunLootStateReplaced.Clear();
    ResetRun();
    Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
