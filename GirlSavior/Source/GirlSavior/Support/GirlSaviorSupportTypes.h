#pragma once

#include "CoreMinimal.h"
#include "GirlSaviorSupportTypes.generated.h"

class UGirlSaviorHeroineDefinition;
class UGirlSaviorSupportAbilityDefinition;

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorSupportLoadout
{
    GENERATED_BODY()

    static constexpr int32 SlotCount = 2;

    UPROPERTY()
    FName Slot1HeroineId;

    UPROPERTY()
    FName Slot2HeroineId;

    FName GetHeroineId(int32 Index) const
    {
        return Index == 0 ? Slot1HeroineId : Index == 1 ? Slot2HeroineId : NAME_None;
    }
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorResolvedSupportSlot
{
    GENERATED_BODY()

    UPROPERTY(Transient)
    int32 SlotIndex = INDEX_NONE;

    UPROPERTY(Transient)
    FName HeroineId;

    UPROPERTY(Transient)
    FName ActiveAbilityId;

    UPROPERTY(Transient)
    FName PassiveAbilityId;

    UPROPERTY(Transient)
    int32 ActiveRank = 0;

    UPROPERTY(Transient)
    int32 PassiveRank = 0;

    UPROPERTY(Transient)
    TObjectPtr<const UGirlSaviorHeroineDefinition> Heroine;

    UPROPERTY(Transient)
    TObjectPtr<const UGirlSaviorSupportAbilityDefinition> ActiveAbility;

    UPROPERTY(Transient)
    TObjectPtr<const UGirlSaviorSupportAbilityDefinition> PassiveAbility;
};
