#include "Camp/GirlSaviorCampUpgradeStation.h"
#include "Camp/GirlSaviorCampPlayerController.h"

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
