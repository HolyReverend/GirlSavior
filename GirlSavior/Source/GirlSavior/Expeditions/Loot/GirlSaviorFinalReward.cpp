#include "Expeditions/Loot/GirlSaviorFinalReward.h"

#include "Expeditions/Loot/GirlSaviorExpeditionLootTypes.h"

namespace GirlSavior::ExpeditionRewards
{
namespace
{
const TPair<FName, FName> WeaponMaterials[] = {
    {TEXT("Pistol"), TEXT("WatchmanFiringPin")},
    {TEXT("Shotgun"), TEXT("ThunderIronBolt")},
    {TEXT("AssaultRifle"), TEXT("RunicBurstRegulator")}
};
const TPair<FName, FName> SkillMaterials[] = {
    {TEXT("ChainLightning"), TEXT("StormVein")},
    {TEXT("StaticTrace"), TEXT("SparkAmber")},
    {TEXT("RuneTurret"), TEXT("TargetingRune")},
    {TEXT("MechanismOverdrive"), TEXT("RunicFlywheel")},
    {TEXT("GuardianSeal"), TEXT("WardWax")},
    {TEXT("TravelersBarrier"), TEXT("BarrierBronzePlate")}
};

FName FindMaterial(TConstArrayView<TPair<FName, FName>> Materials, FName TargetId)
{
    for (const auto& Entry : Materials)
    {
        if (Entry.Key == TargetId)
        {
            return Entry.Value;
        }
    }
    return NAME_None;
}

FName FindUniqueAward(const FGirlSaviorRunCacheState& Cache)
{
    const auto* Award = Cache.ResolvedAwards.FindByPredicate([](const FGirlSaviorMaterialAward& Entry)
    {
        return Entry.Count == 1 && GetGeneralPool().Contains(Entry.MaterialId);
    });
    return Award ? Award->MaterialId : NAME_None;
}
}

TConstArrayView<FName> GetGeneralPool()
{
    static const TArray<FName> Materials = []
    {
        TArray<FName> Pool;
        for (const auto& Entry : WeaponMaterials)
        {
            Pool.Add(Entry.Value);
        }
        for (const auto& Entry : SkillMaterials)
        {
            Pool.Add(Entry.Value);
        }
        return Pool;
    }();
    return Materials;
}

FName ForWeapon(FName WeaponId)
{
    return FindMaterial(WeaponMaterials, WeaponId);
}

FName ForSupportSkill(FName SkillId)
{
    return FindMaterial(SkillMaterials, SkillId);
}

FName GetFrozenMaterial(const FGirlSaviorRunLootSnapshot& Snapshot)
{
    if (const auto* Cache = Snapshot.Caches.Find(Snapshot.FinalRewardCacheId))
    {
        return FindUniqueAward(*Cache);
    }

    // Older serialized loot omits the runtime binding but still retains its source IDs.
    for (const auto& Entry : Snapshot.Caches)
    {
        const FString Id = Entry.Key.ToString();
        if (Id.EndsWith(TEXT(".FinalCache")) || Id.EndsWith(TEXT(".Cache.Final")))
        {
            return FindUniqueAward(Entry.Value);
        }
    }
    return NAME_None;
}
}
