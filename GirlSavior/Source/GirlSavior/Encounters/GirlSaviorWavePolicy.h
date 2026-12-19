#pragma once

#include "Encounters/GirlSaviorWaveSettings.h"

// Live and reserved places share the same budget. Pass the live count alone when committing its own reservation.
struct FGirlSaviorWavePopulation
{
    int32 Total = 0;
    int32 Shooters = 0;
    int32 Chargers = 0;
    int32 Stonebreakers = 0;
    int32 Shieldbearers = 0;
    int32 Summoners = 0;
    int32 Burrowers = 0;

    int32 Get(EGirlSaviorEnemyRole Role) const;
    void Add(EGirlSaviorEnemyRole Role);
};

namespace GirlSaviorWavePolicy
{
inline constexpr int32 MinFiniteGroupSize = 3;
inline constexpr int32 MaxFiniteGroupSize = 6;

int32 GetBudget(const UGirlSaviorWaveSettings& Settings, const UGirlSaviorWaveProfile& Profile, int32 Occupied);
bool TimingAllows(const UGirlSaviorWaveSettings& Settings, const UGirlSaviorWaveProfile& Profile,
    const TOptional<double>& LastCommit, double Now, bool bEmptyWithNoImminentApproach);
bool CanAddGroup(const UGirlSaviorWaveSettings& Settings, const UGirlSaviorWaveProfile& Profile,
    FGirlSaviorWavePopulation Live, TConstArrayView<EGirlSaviorEnemyRole> ReservedRoles);
bool IsFiniteRecipeSupported(const UGirlSaviorWaveSettings& Settings, TConstArrayView<EGirlSaviorEnemyRole> Roles,
    bool bAllowsFinitePursuerPair = false);
bool CanAddFiniteMember(const UGirlSaviorWaveSettings& Settings, const FGirlSaviorWavePopulation& Live,
    EGirlSaviorEnemyRole Role);
int32 AssignLargestFiniteBatch(const UGirlSaviorWaveSettings& Settings, FGirlSaviorWavePopulation Live,
    TConstArrayView<EGirlSaviorEnemyRole> Roles, TConstArrayView<TArray<int32>> EligibleSlotsByMember, int32 BatchLimit,
    TFunctionRef<bool(int32 Member, int32 Slot, int32 OtherMember, int32 OtherSlot)> AreSlotsSeparated,
    TArray<int32>& OutSlotsByMember);
TArray<EGirlSaviorEnemyRole> SelectRepeatRoles(const UGirlSaviorWaveSettings& Settings,
    TConstArrayView<EGirlSaviorEnemyRole> Recipe, int32 Budget, FGirlSaviorWavePopulation Live);
}
