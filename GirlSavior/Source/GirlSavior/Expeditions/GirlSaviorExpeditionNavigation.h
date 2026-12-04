#pragma once

#include "CoreMinimal.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"

namespace GirlSavior::ExpeditionNavigation
{
struct FPassage
{
    FGirlSaviorRoomOpeningRef From;
    FName ToRoomId;
};

TSet<FGirlSaviorRoomOpeningRef> ResolveDirections(TConstArrayView<FPassage> OpenPassages,
    FName DestinationRoomId, FName ChoiceRoomId, const TSet<FName>& PreferredChoiceNeighbors = {});

FTransform MakeCueTransform(const AGirlSaviorExpeditionRoomModule& Module, const FGirlSaviorRoomOpening& Opening,
    double GridStepCm, bool bAtJunction = false);
}
