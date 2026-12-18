#include "Camp/GirlSaviorCampUpgradeStation.h"
#include "Camp/GirlSaviorCampPlayerController.h"

#include "Camp/CampObjects.h"
#include "Camp/CampFurniture.h"
#include "Camp/CampHearth.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "Engine/Level.h"
#include "Engine/World.h"

void AGirlSaviorCampUpgradeStation::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    if (!ActorHasTag(CampObjects::Version)) return;
    if (Station == EGirlSaviorCampProgressionStation::Workshop)
    {
        CampFurniture::BuildWorkshop(*this);
        CampObjects::AddFootprint(*this, {0,120,-48}, {92,54,42}, 165);
        return;
    }

    UPointLightComponent* Ember = nullptr;
    for (AActor* Actor : GetLevel()->Actors)
    {
        if (auto* Light = Cast<APointLight>(Actor); Light && Light->ActorHasTag(CampObjects::Version))
        {
            Ember = Light->FindComponentByClass<UPointLightComponent>();
            break;
        }
    }
    // Consume this travel option once, even if the Camp streams in again in this world.
    auto& URL = GetWorld()->URL;
    const bool bIgnite = URL.HasOption(TEXT("CampIgnition"));
    if (bIgnite) URL.RemoveOption(TEXT("CampIgnition"));
    CampHearth::Build(*this, bIgnite, Ember);
    for (float Angle : {0.f, 45.f, 90.f, 135.f})
        CampObjects::AddFootprint(*this, {0,110,-69}, {96,40,21}, Angle);
}

void AGirlSaviorCampUpgradeStation::Interact(AGirlSaviorCampPlayerController& Controller) const
{
    Controller.OpenProgressionStation(Station);
}

FText AGirlSaviorCampUpgradeStation::GetInteractionName() const
{
    return Station == EGirlSaviorCampProgressionStation::Campfire
        ? NSLOCTEXT("CampUpgrade", "CampfirePrompt", "Костёр · Герой")
        : NSLOCTEXT("CampUpgrade", "WorkshopPrompt", "Мастерская · Оружие");
}
