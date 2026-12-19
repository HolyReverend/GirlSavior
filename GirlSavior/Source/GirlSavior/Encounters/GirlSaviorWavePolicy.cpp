#include "Encounters/GirlSaviorWavePolicy.h"

int32 FGirlSaviorWavePopulation::Get(EGirlSaviorEnemyRole Role) const
{
    switch (Role)
    {
    case EGirlSaviorEnemyRole::Pursuer: return Total - Shooters - Chargers - Stonebreakers - Shieldbearers - Summoners - Burrowers;
    case EGirlSaviorEnemyRole::Burrower: return Burrowers;
    case EGirlSaviorEnemyRole::Summoner: return Summoners;
    case EGirlSaviorEnemyRole::Shieldbearer: return Shieldbearers;
    case EGirlSaviorEnemyRole::Shooter: return Shooters;
    case EGirlSaviorEnemyRole::Charger: return Chargers;
    case EGirlSaviorEnemyRole::Stonebreaker: return Stonebreakers;
    }
    return 0;
}

void FGirlSaviorWavePopulation::Add(EGirlSaviorEnemyRole Role)
{
    ++Total;
    Shooters += Role == EGirlSaviorEnemyRole::Shooter;
    Chargers += Role == EGirlSaviorEnemyRole::Charger;
    Burrowers += Role == EGirlSaviorEnemyRole::Burrower;
    Summoners += Role == EGirlSaviorEnemyRole::Summoner;
    Shieldbearers += Role == EGirlSaviorEnemyRole::Shieldbearer;
    Stonebreakers += Role == EGirlSaviorEnemyRole::Stonebreaker;
}

int32 GirlSaviorWavePolicy::GetBudget(const UGirlSaviorWaveSettings& Settings,
    const UGirlSaviorWaveProfile& Profile, int32 Occupied)
{
    return Occupied > Profile.RefillThreshold ? 0 : FMath::Max(0,
        FMath::Min3(Profile.TargetCount - Occupied, Settings.GlobalCap - Occupied, Settings.MaxGroupSize));
}

bool GirlSaviorWavePolicy::TimingAllows(const UGirlSaviorWaveSettings& Settings,
    const UGirlSaviorWaveProfile& Profile, const TOptional<double>& LastCommit, double Now, bool bEmptyWithNoImminentApproach)
{
    if (!LastCommit.IsSet())
    {
        return true;
    }
    const double Elapsed = Now - LastCommit.GetValue();
    return Elapsed >= Settings.MinimumGroupGap
        && (Elapsed >= Profile.Interval || (Profile.bAccelerateEmptyFrame && bEmptyWithNoImminentApproach));
}

bool GirlSaviorWavePolicy::CanAddGroup(const UGirlSaviorWaveSettings& Settings, const UGirlSaviorWaveProfile& Profile,
    FGirlSaviorWavePopulation Live, TConstArrayView<EGirlSaviorEnemyRole> ReservedRoles)
{
    if (ReservedRoles.IsEmpty() || ReservedRoles.Num() > GetBudget(Settings, Profile, Live.Total))
    {
        return false;
    }
    for (const auto Role : ReservedRoles)
    {
        if (Role == EGirlSaviorEnemyRole::Stonebreaker || Live.Get(Role) >= Settings.GetRoleCap(Role))
        {
            return false;
        }
        Live.Add(Role);
    }
    return true;
}

bool GirlSaviorWavePolicy::IsFiniteRecipeSupported(const UGirlSaviorWaveSettings& Settings,
    TConstArrayView<EGirlSaviorEnemyRole> Roles, bool bAllowsFinitePursuerPair)
{
    const bool bPursuerPair = bAllowsFinitePursuerPair && Roles.Num() == 2
        && Roles[0] == EGirlSaviorEnemyRole::Pursuer && Roles[1] == EGirlSaviorEnemyRole::Pursuer;
    if ((!bPursuerPair && Roles.Num() < MinFiniteGroupSize) || Roles.Num() > MaxFiniteGroupSize
        || !Roles.Contains(EGirlSaviorEnemyRole::Pursuer))
    {
        return false;
    }
    for (const auto Role : Roles)
    {
        if (!CanAddFiniteMember(Settings, {}, Role))
        {
            return false;
        }
    }
    return true;
}

bool GirlSaviorWavePolicy::CanAddFiniteMember(const UGirlSaviorWaveSettings& Settings,
    const FGirlSaviorWavePopulation& Live, EGirlSaviorEnemyRole Role)
{
    return IsWaveEnemyRole(Role) && Live.Total < Settings.GlobalCap
        && Live.Get(Role) < Settings.GetRoleCap(Role);
}

int32 GirlSaviorWavePolicy::AssignLargestFiniteBatch(const UGirlSaviorWaveSettings& Settings, FGirlSaviorWavePopulation Live,
    TConstArrayView<EGirlSaviorEnemyRole> Roles, TConstArrayView<TArray<int32>> EligibleSlotsByMember, int32 BatchLimit,
    TFunctionRef<bool(int32 Member, int32 Slot, int32 OtherMember, int32 OtherSlot)> AreSlotsSeparated,
    TArray<int32>& OutSlotsByMember)
{
    OutSlotsByMember.Init(INDEX_NONE, Roles.Num());
    const int32 BatchBudget = FMath::Min3(BatchLimit, Settings.GlobalCap - Live.Total, Roles.Num());
    if (Roles.Num() != EligibleSlotsByMember.Num() || Roles.Num() > MaxFiniteGroupSize || BatchBudget <= 0)
    {
        return 0;
    }
    TArray<int32, TInlineAllocator<MaxFiniteGroupSize>> ReadyMembers;
    TSet<int32> DistinctSlots;
    for (int32 Member = 0; Member < Roles.Num(); ++Member)
    {
        if (!EligibleSlotsByMember[Member].IsEmpty() && CanAddFiniteMember(Settings, Live, Roles[Member]))
        {
            ReadyMembers.Add(Member);
            for (const int32 Slot : EligibleSlotsByMember[Member])
            {
                DistinctSlots.Add(Slot);
            }
        }
    }
    const int32 MaximumBatch = FMath::Min3(BatchBudget, ReadyMembers.Num(), DistinctSlots.Num());
    TArray<int32> TrialSlots = OutSlotsByMember;
    int32 BestCount = 0;
    const auto Search = [&](auto& Self, int32 Next, int32 Count, FGirlSaviorWavePopulation Population) -> void
    {
        if (Count > BestCount)
        {
            BestCount = Count;
            OutSlotsByMember = TrialSlots;
        }
        if (BestCount == MaximumBatch || Count + ReadyMembers.Num() - Next <= BestCount)
        {
            return;
        }
        const int32 Member = ReadyMembers[Next];
        if (CanAddFiniteMember(Settings, Population, Roles[Member]))
        {
            auto WithMember = Population;
            WithMember.Add(Roles[Member]);
            for (const int32 Slot : EligibleSlotsByMember[Member])
            {
                bool bFits = true;
                for (int32 Earlier = 0; Earlier < Next && bFits; ++Earlier)
                {
                    const int32 OtherMember = ReadyMembers[Earlier];
                    const int32 OtherSlot = TrialSlots[OtherMember];
                    bFits = OtherSlot == INDEX_NONE || (Slot != OtherSlot && AreSlotsSeparated(Member, Slot, OtherMember, OtherSlot));
                }
                if (!bFits) { continue; }
                TrialSlots[Member] = Slot;
                Self(Self, Next + 1, Count + 1, WithMember);
                TrialSlots[Member] = INDEX_NONE;
                if (BestCount == MaximumBatch) { return; }
            }
        }
        Self(Self, Next + 1, Count, Population);
    };
    Search(Search, 0, 0, Live);
    return BestCount;
}

TArray<EGirlSaviorEnemyRole> GirlSaviorWavePolicy::SelectRepeatRoles(const UGirlSaviorWaveSettings& Settings,
    TConstArrayView<EGirlSaviorEnemyRole> Recipe, int32 Budget, FGirlSaviorWavePopulation Live)
{
    TArray<EGirlSaviorEnemyRole> Selected;
    if (Budget > 0 && Recipe.Num() == 1 && Recipe[0] == EGirlSaviorEnemyRole::Burrower)
    {
        Selected.Add(Recipe[0]);
        return Selected;
    }
    bool bHasPursuer = false;
    for (const auto Role : Recipe)
    {
        if (Role == EGirlSaviorEnemyRole::Stonebreaker)
        {
            continue;
        }
        const int32 PlacesLeft = Budget - Selected.Num();
        if (PlacesLeft <= 0)
        {
            break;
        }
        const bool bIsPursuer = Role == EGirlSaviorEnemyRole::Pursuer;
        // Preserve a place for the required Pursuer even when an earlier recipe entry has priority.
        if ((PlacesLeft > 1 || bHasPursuer || bIsPursuer) && Live.Get(Role) < Settings.GetRoleCap(Role))
        {
            Selected.Add(Role);
            Live.Add(Role);
            bHasPursuer |= bIsPursuer;
        }
    }
    if (!bHasPursuer)
    {
        Selected.Reset();
    }
    return Selected;
}
