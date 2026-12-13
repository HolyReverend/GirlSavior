#pragma once

#include "CoreMinimal.h"

class AGirlSaviorCombatDoor;
class AGirlSaviorCombatEncounter;
class AGirlSaviorCombatRoom;
class AGirlSaviorExpeditionRoute;
class AGirlSaviorLootCache;
struct FGirlSaviorExpeditionSpec;
struct FGirlSaviorRuntimeExpeditionPlan;

struct FGirlSaviorResolvedFixedResourceGatheringRoute
{
    AGirlSaviorCombatRoom* EntryRoom = nullptr;
    AGirlSaviorCombatRoom* EarlyHub = nullptr;
    AGirlSaviorCombatRoom* SharedCacheRoom = nullptr;
    AGirlSaviorCombatRoom* FinalRoom = nullptr;
    AGirlSaviorLootCache* EarlyCache = nullptr;
    AGirlSaviorLootCache* SharedCache = nullptr;
    AGirlSaviorLootCache* FinalCache = nullptr;
    AGirlSaviorCombatDoor* FinalGate = nullptr;
};

GIRLSAVIOR_API bool TryResolveFixedResourceGatheringRoute(const FGirlSaviorExpeditionSpec& Spec,
    const AGirlSaviorExpeditionRoute& Route, const AGirlSaviorCombatEncounter& Encounter,
    FGirlSaviorResolvedFixedResourceGatheringRoute& OutRoute, FText& OutError,
    const FGirlSaviorRuntimeExpeditionPlan* Itinerary = nullptr);
