#pragma once

#include "CoreMinimal.h"

class AGirlSaviorCombatDoor;
class AGirlSaviorCombatEncounter;
class AGirlSaviorCombatRoom;
struct FGirlSaviorExpeditionSpec;
struct FGirlSaviorFixedRescueRouteBindings;

struct FGirlSaviorResolvedFixedRescueRoute
{
    AGirlSaviorCombatRoom* EntryRoom = nullptr;
    AGirlSaviorCombatRoom* EarlyExitRoom = nullptr;
    AGirlSaviorCombatRoom* RescueRoom = nullptr;
    AGirlSaviorCombatRoom* FinalRoom = nullptr;
    AGirlSaviorCombatDoor* FinalGate = nullptr;
    AGirlSaviorCombatDoor* PuzzleGate = nullptr;
    AGirlSaviorCombatRoom* PuzzleRoom = nullptr;
    AGirlSaviorCombatRoom* SidePuzzleRoom = nullptr;
};

GIRLSAVIOR_API bool TryResolveFixedRescueRoute(const FGirlSaviorExpeditionSpec& Spec,
    const FGirlSaviorFixedRescueRouteBindings& Bindings, const AGirlSaviorCombatEncounter& Encounter,
    FGirlSaviorResolvedFixedRescueRoute& OutRoute, FText& OutError);
