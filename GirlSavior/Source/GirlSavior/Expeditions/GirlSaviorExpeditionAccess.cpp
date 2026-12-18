#include "Expeditions/GirlSaviorExpeditionAccess.h"

#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorFixedTestExpedition.h"
#include "Save/GirlSaviorCampaignSaveGame.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionAccess"

namespace GirlSavior::ExpeditionAccess
{
EGirlSaviorExpeditionCampaignAccess GetExpeditionCampaignAccess(const FGirlSaviorExpeditionSpec& Mission,
    const FGirlSaviorCampaignState& CampaignState)
{
    using EAccess = EGirlSaviorExpeditionCampaignAccess;
#if !UE_BUILD_SHIPPING
    if (FixedTestExpedition::IsMission(Mission.MissionId))
    {
        return EAccess::Available;
    }
#endif
    if (Mission.Mode == EGirlSaviorExpeditionMode::HeroineRescue)
    {
        const bool bIda = Mission.MissionId == TEXT("Rescue.Ida");
        const bool bSaira = Mission.MissionId == TEXT("Rescue.Saira");
        if ((bIda || bSaira) && !CampaignState.RescuedHeroineIds.Contains(TEXT("Liora")))
        {
            return EAccess::RequiresLioraRescue;
        }
        if (bSaira && !CampaignState.RescuedHeroineIds.Contains(TEXT("Ida")))
        {
            return EAccess::RequiresIdaRescue;
        }
    }
    if (!Mission.RegionId.IsNone() && Mission.RegionId != UGirlSaviorExpeditionCatalog::GetStartingRegionId()
        && !CampaignState.UnlockedRegionIds.Contains(Mission.RegionId))
    {
        return EAccess::RegionLocked;
    }
    if (Mission.Mode == EGirlSaviorExpeditionMode::Reconnaissance)
    {
        if (CampaignState.UnlockedRegionIds.Contains(Mission.Reconnaissance.TargetRegionId))
        {
            return EAccess::ReconnaissanceCompleted;
        }
        if (CampaignState.CampBuildings.ExpeditionTableLevel != 2)
        {
            return EAccess::RequiresTableTwo;
        }
    }
    return EAccess::Available;
}

FText GetAccessMessage(EGirlSaviorExpeditionCampaignAccess Access)
{
    using EAccess = EGirlSaviorExpeditionCampaignAccess;
    switch (Access)
    {
    case EAccess::RegionLocked:
        return LOCTEXT("RegionLocked", "Сначала откройте регион.");
    case EAccess::RequiresTableTwo:
        return LOCTEXT("RequiresTableTwo", "Нужен Стол экспедиций II.");
    case EAccess::ReconnaissanceCompleted:
        return LOCTEXT("RegionAlreadyOpen", "Регион открыт.");
    case EAccess::RequiresLioraRescue:
        return LOCTEXT("RequiresLioraRescue", "Сначала спасите Лиору.");
    case EAccess::RequiresIdaRescue:
        return LOCTEXT("RequiresIdaRescue", "Сначала спасите Иду.");
    default:
        return FText::GetEmpty();
    }
}

bool ValidateExpeditionCampaignAccess(const FGirlSaviorExpeditionSpec& Mission,
    const FGirlSaviorCampaignState& CampaignState, FText& OutError)
{
    const auto Access = GetExpeditionCampaignAccess(Mission, CampaignState);
    if (Access == EGirlSaviorExpeditionCampaignAccess::Available)
    {
        return true;
    }
    OutError = GetAccessMessage(Access);
    return false;
}
}

#undef LOCTEXT_NAMESPACE
