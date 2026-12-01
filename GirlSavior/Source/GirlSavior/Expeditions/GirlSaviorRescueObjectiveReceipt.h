#pragma once

#include "CoreMinimal.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootTypes.h"
#include "GirlSaviorRescueObjectiveReceipt.generated.h"

namespace GirlSavior::Rescue
{
inline bool AreCanonicalAwards(TConstArrayView<FGirlSaviorMaterialAward> Awards)
{
    FName PreviousMaterialId;
    for (const auto& Award : Awards)
    {
        if (Award.MaterialId.IsNone() || Award.Count <= 0
            || (!PreviousMaterialId.IsNone() && !PreviousMaterialId.LexicalLess(Award.MaterialId)))
        {
            return false;
        }
        PreviousMaterialId = Award.MaterialId;
    }
    return !Awards.IsEmpty();
}
}

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorRescueObjectiveReceipt
{
    GENERATED_BODY()

    UPROPERTY()
    FGuid RunId;

    UPROPERTY()
    FName MissionId;

    UPROPERTY()
    FName HeroineId;

    UPROPERTY()
    TArray<FGirlSaviorMaterialAward> Awards;

    bool HasCanonicalAwards() const { return GirlSavior::Rescue::AreCanonicalAwards(Awards); }
    bool operator==(const FGirlSaviorRescueObjectiveReceipt&) const = default;
};
