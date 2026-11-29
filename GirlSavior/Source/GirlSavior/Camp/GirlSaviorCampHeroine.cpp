#include "Camp/GirlSaviorCampHeroine.h"

#include "Camp/GirlSaviorCampPlayerController.h"
#include "Engine/World.h"
#include "Support/GirlSaviorHeroineDefinition.h"

void AGirlSaviorCampHeroine::BeginPlay()
{
    Super::BeginPlay();
    const auto* Camp = Cast<AGirlSaviorCampPlayerController>(GetWorld()->GetFirstPlayerController());
    RefreshAvailability(Camp ? Camp->GetRescuedHeroineIds() : TSet<FName>());
}

void AGirlSaviorCampHeroine::RefreshAvailability(const TSet<FName>& RescuedHeroineIds)
{
    bRescued = IsValid(HeroineDefinition) && RescuedHeroineIds.Contains(HeroineDefinition->HeroineId);
    SetActorHiddenInGame(!bRescued);
    SetActorEnableCollision(bRescued);
    TArray<AActor*> VisualActors;
    GetAttachedActors(VisualActors, true, true);
    for (AActor* Visual : VisualActors)
    {
        if (IsValid(Visual))
        {
            Visual->SetActorHiddenInGame(!bRescued);
            Visual->SetActorEnableCollision(bRescued);
        }
    }
}

FName AGirlSaviorCampHeroine::GetHeroineId() const
{
    return IsValid(HeroineDefinition) ? HeroineDefinition->HeroineId : NAME_None;
}

// Keep unnamed or unauthored placeholders out of the interaction picker.
bool AGirlSaviorCampHeroine::IsInteractionEnabled() const
{
    return bRescued && Super::IsInteractionEnabled() && IsValid(HeroineDefinition)
        && !HeroineDefinition->DisplayName.IsEmptyOrWhitespace();
}

// Pass the same profile used to name the target to the read-only panel.
void AGirlSaviorCampHeroine::Interact(AGirlSaviorCampPlayerController& Controller) const
{
    if (IsInteractionEnabled())
    {
        Controller.OpenHeroineInfo(*HeroineDefinition);
    }
}

// Keep the prompt in sync with the localized heroine name.
FText AGirlSaviorCampHeroine::GetInteractionName() const
{
    return IsValid(HeroineDefinition) ? HeroineDefinition->DisplayName : FText::GetEmpty();
}
