#include "Camp/GirlSaviorExpeditionTable.h"

#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampConstruction.h"
#include "Camp/GirlSaviorLivingShelterSite.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"

bool AGirlSaviorExpeditionTable::HasTablePresentation() const
{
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
