#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlate.h"
#include "GirlSaviorMusicalPlatesDefinition.generated.h"

class USoundBase;

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorMusicalPlatesDefinition : public UDataAsset
{
    GENERATED_BODY()

public:
    // Ступень загадки. I задаёт два шага, II — три, III — две фразы по три шага.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Musical Plates", meta = (ClampMin = "1", ClampMax = "3"))
    int32 Tier = 1;

    // Знаки плит в порядке показа и ввода. Соседние знаки должны различаться.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Musical Plates")
    TArray<EGirlSaviorMusicalPlateSymbol> Sequence =
    {
        EGirlSaviorMusicalPlateSymbol::Circle,
        EGirlSaviorMusicalPlateSymbol::Star
    };

    // Число шагов в первой фразе. Для I и II вся мелодия состоит из одной фразы.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Musical Plates", meta = (ClampMin = "2", ClampMax = "3"))
    int32 FirstPhraseLength = 2;

    // Сколько секунд светится знак одной плиты во время показа.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Musical Plates|Timing", meta = (ClampMin = "0.01", Units = "s"))
    float SignalSeconds = 0.65f;

    // Сколько секунд проходит между соседними сигналами внутри одной фразы.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Musical Plates|Timing", meta = (ClampMin = "0.01", Units = "s"))
    float BetweenSignalsSeconds = 0.25f;

    // Сколько секунд проходит после первой фразы на ступени III.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Musical Plates|Timing", meta = (ClampMin = "0.01", Units = "s"))
    float BetweenPhrasesSeconds = 0.50f;

    // Ноты круга, треугольника, квадрата и звезды по порядку. Пустая ячейка оставляет знак без звука.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Musical Plates|Sound")
    TArray<TObjectPtr<USoundBase>> NoteSounds;

    // Необязательный вздох резонатора при первом промахе в этой вылазке.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Musical Plates|Sound")
    TObjectPtr<USoundBase> FirstErrorSound;

    // Необязательный глухой стук ошибочной плиты после первого промаха.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Musical Plates|Sound")
    TObjectPtr<USoundBase> ErrorSound;

    // Необязательный аккорд у сундука после решения.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Musical Plates|Sound")
    TObjectPtr<USoundBase> SolveSound;

    bool IsValidDefinition(FText& OutError) const;
    USoundBase* GetNoteSound(EGirlSaviorMusicalPlateSymbol Symbol) const;

    static constexpr int32 SymbolCount = 4;
    static bool IsKnownSymbol(EGirlSaviorMusicalPlateSymbol Symbol);
};
