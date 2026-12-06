#include "Camp/GirlSaviorLivingShelterSite.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"

AGirlSaviorLivingShelterSite::AGirlSaviorLivingShelterSite()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ShelterSite")));
}

bool AGirlSaviorLivingShelterSite::HasConstructionPresentation() const
{
    if (!IsValid(SiteSign) || SiteSign->GetWorld() != GetWorld() || BuiltPieces.IsEmpty())
    {
        return false;
    }
    for (const AStaticMeshActor* Piece : BuiltPieces)
    {
        if (!IsValid(Piece) || Piece->GetAttachParentActor() != this || !Piece->GetStaticMeshComponent()->GetStaticMesh())
        {
            return false;
        }
    }
    return true;
}

void AGirlSaviorLivingShelterSite::ApplyShelterLevel(uint8 Level)
{
    const bool bBuilt = Level == 1 && HasConstructionPresentation();
    PresentedShelterLevel = bBuilt ? 1 : 0;
    for (AStaticMeshActor* Piece : BuiltPieces)
    {
        if (IsValid(Piece) && Piece->GetAttachParentActor() == this)
        {
            Piece->SetActorHiddenInGame(!bBuilt);
            Piece->SetActorEnableCollision(false);
        }
    }
    if (IsValid(SiteSign) && SiteSign->GetWorld() == GetWorld())
    {
        SiteSign->GetTextRender()->SetText(bBuilt
            ? NSLOCTEXT("CampConstructionWorld", "ShelterBuilt", "SHELTER I")
            : NSLOCTEXT("CampConstructionWorld", "ShelterPlot", "SHELTER SITE"));
    }
}
