#pragma once

#include "CoreMinimal.h"

struct FGirlSaviorRunLootSnapshot;

namespace GirlSavior::ExpeditionRewards
{
TConstArrayView<FName> GetGeneralPool();
FName ForWeapon(FName WeaponId);
FName ForSupportSkill(FName SkillId);
FName GetFrozenMaterial(const FGirlSaviorRunLootSnapshot& Snapshot);
}
