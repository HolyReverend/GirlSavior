#pragma once

#include "CoreMinimal.h"
#include "Save/GirlSaviorCampaignVisits.h"

namespace GirlSavior::Passage
{
using EMode = EGirlSaviorExpeditionResultRunType;
struct FEntranceBinding
{
    FName Mission;
    EMode SearchMode;
    const TCHAR* Shell;
    int32 Lane;
    FName Region = TEXT("Abyss.Start");

    FVector Offset() const { return FVector(1700., Lane * 1100., 0.); }
    FVector Threshold() const { return FVector(1100.,245.,0.) + Offset(); }
    FString Package() const { return FString(TEXT("/Game/Maps/Passages/")) + Shell; }

    bool Accepts(const FGirlSaviorVisitDoor& Door) const
    {
        return Door.DoorId == Mission && Door.MissionId == Mission && Door.RegionId == Region
            && (Door.Mode == SearchMode || (SearchMode == EMode::Weapon && Door.Mode == EMode::ResourceReplay));
    }
};

inline const TArray<FEntranceBinding>& EntranceRoster()
{
    static const TArray<FEntranceBinding> Roster = {
        {TEXT("Rescue.Liora"), EMode::HeroineRescue, TEXT("LioraShell"), -3},
        {TEXT("Hunt.Stonebreaker"), EMode::Hunt, TEXT("HuntShell"), -2},
        {TEXT("Reconnaissance.Borderland"), EMode::Reconnaissance, TEXT("ReconShell"), -1},
        {TEXT("ResourceGathering.Weapon"), EMode::ResourceGathering, TEXT("GatheringShell"), 0},
        {TEXT("ResourceGathering.Borderland"), EMode::ResourceGathering, TEXT("BorderlandShell"), 1, TEXT("Abyss.Borderland")},
        {TEXT("WeaponSearch.Shotgun"), EMode::Weapon, TEXT("VaultShell"), 2},
        {TEXT("WeaponSearch.AssaultRifle"), EMode::Weapon, TEXT("GuardroomShell"), 3}
    };
    return Roster;
}

inline const FEntranceBinding* FindEntrance(FName MissionId)
{
    return EntranceRoster().FindByPredicate([MissionId](const FEntranceBinding& Row) { return Row.Mission == MissionId; });
}

inline bool IsPlayableDoor(const FGirlSaviorVisitDoor& Door)
{
    const FEntranceBinding* Binding = FindEntrance(Door.MissionId);
    return Binding && Binding->Accepts(Door);
}
}
