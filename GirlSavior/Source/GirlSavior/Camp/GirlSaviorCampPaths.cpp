#include "Camp/GirlSaviorCampPaths.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"

TArray<FName> GirlSavior::CampPaths::Missions(const UGirlSaviorCampDefinition& Camp, const FGirlSaviorCampaignState* State)
{
    FName Weapon = TEXT("ResourceGathering.Weapon");
    FName Rescue = TEXT("Rescue.Liora");
    if (State)
    {
        if (!State->UnlockedWeaponIds.Contains(TEXT("Shotgun"))) Weapon = TEXT("WeaponSearch.Shotgun");
        else if (!State->UnlockedWeaponIds.Contains(TEXT("AssaultRifle"))) Weapon = TEXT("WeaponSearch.AssaultRifle");
        if (State->RescuedHeroineIds.Contains(TEXT("Liora")))
            Rescue = State->RescuedHeroineIds.Contains(TEXT("Ida")) ? TEXT("Rescue.Saira") : TEXT("Rescue.Ida");
        for (const FName Id : {FName(TEXT("Rescue.Liora")), FName(TEXT("Rescue.Ida")), FName(TEXT("Rescue.Saira"))})
            if (State->Visits.FindDoor(Id)) { Rescue = Id; break; }
        // New weapon missions follow the initial pair in authored catalog order.
        if (Weapon == TEXT("ResourceGathering.Weapon") && Camp.ExpeditionCatalog)
        {
            for (const auto& Card : Camp.ExpeditionCatalog->Expeditions)
            {
                if (Card && Card->Mode == EGirlSaviorExpeditionMode::WeaponSearch
                    && !State->UnlockedWeaponIds.Contains(Card->RewardWeaponId))
                {
                    Weapon = Card->MissionId;
                    break;
                }
            }
        }
        // Preserve the actual mission and checkpoint of pre-consolidation campaigns.
        for (const FName Id : {FName(TEXT("WeaponSearch.Shotgun")), FName(TEXT("WeaponSearch.AssaultRifle")),
            FName(TEXT("ResourceGathering.Weapon")), FName(TEXT("ResourceGathering.Borderland"))})
        {
            if (State->Visits.FindDoor(Id)) { Weapon = Id; break; }
        }
    }
    else Weapon = TEXT("WeaponSearch.Shotgun");
    return {Rescue, TEXT("Hunt.Stonebreaker"), Weapon, TEXT("Reconnaissance.Borderland")};
}
