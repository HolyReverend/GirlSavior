#include "Camp/GirlSaviorCampConstruction.h"

#include "Algo/Find.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/Texture2D.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Support/GirlSaviorHeroineDefinition.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampConstruction"

uint8 FGirlSaviorCampBuildingLevels::GetLevel(EGirlSaviorCampBuilding Building) const
{
    check(Building == EGirlSaviorCampBuilding::ExpeditionTable || Building == EGirlSaviorCampBuilding::LivingShelter);
    return Building == EGirlSaviorCampBuilding::ExpeditionTable ? ExpeditionTableLevel : LivingShelterLevel;
}

bool FGirlSaviorCampConstructionPurchaseRequest::IsValid() const
{
    const auto* Offer = GirlSavior::CampConstruction::FindCampConstructionOffer(Building);
    if (!CampaignId.IsValid() || !OperationId.IsValid() || !Offer || ExpectedCurrentLevel != Offer->RequiredCurrentLevel
        || TargetLevel != Offer->TargetLevel || ShownCost.Num() != Offer->Cost.Num())
    {
        return false;
    }

    TSet<FName> MaterialIds;
    for (const FGirlSaviorMaterialAward& Award : ShownCost)
    {
        if (Award.MaterialId.IsNone() || Award.Count <= 0 || MaterialIds.Contains(Award.MaterialId))
        {
            return false;
        }
        MaterialIds.Add(Award.MaterialId);
    }
    return true;
}

bool FGirlSaviorCampConstructionPurchaseRequest::HasSameIntent(
    const FGirlSaviorCampConstructionPurchaseRequest& Other) const
{
    return CampaignId == Other.CampaignId && OperationId == Other.OperationId && Building == Other.Building
        && ExpectedCurrentLevel == Other.ExpectedCurrentLevel && TargetLevel == Other.TargetLevel
        && GirlSavior::Progression::ArePurchaseCostsEqual(ShownCost, Other.ShownCost);
}

namespace GirlSavior::CampConstruction
{
namespace
{
using EBuilding = EGirlSaviorCampBuilding;
using EOfferState = EGirlSaviorCampConstructionOfferState;
using ENextAction = EGirlSaviorCampConstructionNextAction;

const FName BuildingMaterials(TEXT("BuildingMaterials"));
const FName MountingAssembly(TEXT("MountingAssembly"));
const FName Liora(TEXT("Liora"));
}

TConstArrayView<FGirlSaviorCampConstructionOffer> GetCampConstructionOffers()
{
    static const FGirlSaviorCampConstructionOffer Offers[] = {
        {EBuilding::ExpeditionTable, 1, 2, {{BuildingMaterials, 6}, {MountingAssembly, 1}}, ENextAction::Expeditions},
        {EBuilding::LivingShelter, 0, 1, {{BuildingMaterials, 6}}, ENextAction::VisitLivingShelter}
    };
    return MakeArrayView(Offers);
}

const FGirlSaviorCampConstructionOffer* FindCampConstructionOffer(EGirlSaviorCampBuilding Building)
{
    return Algo::FindByPredicate(GetCampConstructionOffers(), [Building](const auto& Entry)
    {
        return Entry.Building == Building;
    });
}

FGirlSaviorCampConstructionOfferView EvaluateCampConstructionOffer(
    const FGirlSaviorCampaignState& State, const UGirlSaviorCampDefinition& Camp, EGirlSaviorCampBuilding Building)
{
    FGirlSaviorCampConstructionOfferView View;
    const auto* Offer = FindCampConstructionOffer(Building);
    if (!Offer)
    {
        View.UnavailableReason = LOCTEXT("UnknownBuilding", "Эта постройка недоступна.");
        return View;
    }

    const bool bExpeditionTable = Building == EBuilding::ExpeditionTable;
    View.CurrentLevel = State.CampBuildings.GetLevel(Building);
    View.TargetLevel = Offer->TargetLevel;
    if (View.CurrentLevel == View.TargetLevel)
    {
        View.State = EOfferState::Built;
        View.NextAction = Offer->BuiltNextAction;
        return View;
    }
    if (View.CurrentLevel != Offer->RequiredCurrentLevel)
    {
        View.UnavailableReason = LOCTEXT("InvalidLevel", "Не удалось определить уровень постройки.");
        return View;
    }
    if (!Camp.ValidateConstructionMaterialTable(View.UnavailableReason))
    {
        return View;
    }

    bool bHasShortage = false;
    View.Materials.Reserve(Offer->Cost.Num());
    for (const FGirlSaviorMaterialAward& Cost : Offer->Cost)
    {
        const auto* Material = Camp.ConstructionMaterialTable->FindRow<FGirlSaviorMaterialRow>(
            Cost.MaterialId, TEXT("Camp construction offer"));
        auto& Line = View.Materials.AddDefaulted_GetRef();
        Line.Cost = Cost;
        Line.DisplayName = Material->DisplayName;
        Line.Icon = Material->Icon.Get();
        Line.Stock = FMath::Max(0, State.Warehouse.FindRef(Cost.MaterialId));
        if (Line.Stock >= Cost.Count)
        {
            Line.RemainingAfterPurchase = Line.Stock - Cost.Count;
        }
        else
        {
            Line.Missing = Cost.Count - Line.Stock;
            bHasShortage = true;
        }
    }

    const bool bRescueSatisfied = bExpeditionTable ? State.RescuedHeroineIds.Contains(Liora)
        : Camp.Roster.ContainsByPredicate([&State](const UGirlSaviorHeroineDefinition* Heroine)
        {
            return IsValid(Heroine) && !Heroine->HeroineId.IsNone() && State.RescuedHeroineIds.Contains(Heroine->HeroineId);
        });
    if (!bRescueSatisfied)
    {
        View.State = EOfferState::RescueRequired;
        View.NextAction = ENextAction::Rescue;
    }
    else if (bHasShortage)
    {
        View.State = EOfferState::Unaffordable;
        View.NextAction = ENextAction::ResourceGathering;
    }
    else
    {
        View.State = EOfferState::Available;
    }
    return View;
}
}

#undef LOCTEXT_NAMESPACE
