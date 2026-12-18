#pragma once

#include "CoreMinimal.h"
#include "Save/GirlSaviorCampaignVisits.h"

namespace GirlSavior::Passage
{
using EMode = EGirlSaviorExpeditionResultRunType;
// Include the 35 cm wall overhang. Used both by fresh generation and by the streamed support check.
inline FBox2D OccupiedCamp(const FVector2D& Centre)
{
    return FBox2D(Centre - FVector2D(1250.,1250.), Centre + FVector2D(3050.,3050.));
}

struct FEntranceBinding
{
    FName Mission;
    EMode SearchMode;
    const TCHAR* Shell;
    int32 Lane;
    FName Region = TEXT("Abyss.Start");

    // Mission identity survives catalog migrations. Multiple identities can occupy one physical path.
    FName AnchorId() const
    {
        if (SearchMode == EMode::Weapon || SearchMode == EMode::ResourceGathering) return TEXT("WeaponSearch.Shotgun");
        if (SearchMode == EMode::HeroineRescue) return TEXT("Rescue.Liora");
        return Mission;
    }
    bool FacesY() const { return SearchMode == EMode::Hunt || SearchMode == EMode::Reconnaissance; }
    FVector Threshold() const
    {
        if (SearchMode == EMode::HeroineRescue) return FVector(3000,0,0);
        if (SearchMode == EMode::Hunt) return FVector(2100,900,0);
        if (SearchMode == EMode::Reconnaissance) return FVector(0,3000,0);
        return FVector(900,2100,0);
    }
    FVector Offset() const { return Threshold() - (FacesY() ? FVector(-245.,1100.,0.) : FVector(1100.,245.,0.)); }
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
        {TEXT("WeaponSearch.AssaultRifle"), EMode::Weapon, TEXT("GuardroomShell"), 3},
        {TEXT("Rescue.Ida"), EMode::HeroineRescue, TEXT("IdaShell"), 4},
        {TEXT("Rescue.Saira"), EMode::HeroineRescue, TEXT("SairaShell"), 5}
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
