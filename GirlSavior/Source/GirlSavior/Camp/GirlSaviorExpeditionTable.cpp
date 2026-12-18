#include "Camp/GirlSaviorExpeditionTable.h"

#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampConstruction.h"
#include "Camp/GirlSaviorLivingShelterSite.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"

#include "Camp/CampObjects.h"
#include "Camp/CampFurniture.h"

void AGirlSaviorExpeditionTable::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    if (ActorHasTag(CampObjects::Version))
    {
        CampFurniture::BuildTable(*this, PresentedTableLevel == 2);
        CampObjects::AddFootprint(*this, {65,65,-48}, {86,54,42}, 115);
    }
}

bool AGirlSaviorExpeditionTable::HasTablePresentation() const
{
    if (ActorHasTag(CampObjects::Version))
        return CampObjects::HasParts(*this, TEXT("CampFurnitureBase"), 2)
            && CampObjects::HasParts(*this, TEXT("CampSurvey"), 1);
    // Standalone CampPrototype retains its original attached actors.
    if (!IsValid(ConstructionSign) || ConstructionSign->GetWorld() != GetWorld() || SurveyDetails.IsEmpty())
    {
        return false;
    }
    for (const AStaticMeshActor* Detail : SurveyDetails)
    {
        if (!IsValid(Detail) || Detail->GetAttachParentActor() != this || !Detail->GetStaticMeshComponent()->GetStaticMesh())
        {
            return false;
        }
    }
    return true;
}

bool AGirlSaviorExpeditionTable::HasConstructionPresentation() const
{
    return HasTablePresentation() && IsValid(LivingShelterSite) && LivingShelterSite->GetWorld() == GetWorld()
        && LivingShelterSite->HasConstructionPresentation();
}

void AGirlSaviorExpeditionTable::ApplyConstructionLevels(const FGirlSaviorCampBuildingLevels& Levels)
{
    const bool bHasSurveyRail = Levels.ExpeditionTableLevel == 2 && HasTablePresentation();
    PresentedTableLevel = bHasSurveyRail ? 2 : 1;
    if (ActorHasTag(CampObjects::Version))
        CampObjects::ShowParts(*this, TEXT("CampSurvey"), bHasSurveyRail);
    for (AStaticMeshActor* Detail : SurveyDetails)
    {
        if (IsValid(Detail) && Detail->GetAttachParentActor() == this)
        {
            Detail->SetActorHiddenInGame(!bHasSurveyRail);
            Detail->SetActorEnableCollision(false);
        }
    }
    if (IsValid(ConstructionSign) && ConstructionSign->GetWorld() == GetWorld())
    {
        ConstructionSign->GetTextRender()->SetText(bHasSurveyRail
            ? NSLOCTEXT("CampConstructionWorld", "TableSurvey", "TABLE II")
            : NSLOCTEXT("CampConstructionWorld", "TableStarter", "TABLE I"));
    }
    if (IsValid(LivingShelterSite) && LivingShelterSite->GetWorld() == GetWorld())
    {
        LivingShelterSite->ApplyShelterLevel(Levels.LivingShelterLevel);
    }
}

// The table is available once its mission catalog is assigned.
bool AGirlSaviorExpeditionTable::IsInteractionEnabled() const
{
    return Super::IsInteractionEnabled() && IsValid(Catalog);
}

// Dispatch through the controller, which owns the table visit and input focus.
void AGirlSaviorExpeditionTable::Interact(AGirlSaviorCampPlayerController& Controller) const
{
    if (IsValid(Catalog))
    {
        Controller.OpenExpeditionTable(*Catalog);
    }
}

// The prompt uses the same name as the map marker.
FText AGirlSaviorExpeditionTable::GetInteractionName() const
{
    return NSLOCTEXT("GirlSaviorCampInteraction", "TableName", "Стол экспедиций");
}
