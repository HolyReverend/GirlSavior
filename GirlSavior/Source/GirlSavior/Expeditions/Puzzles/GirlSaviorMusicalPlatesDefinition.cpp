#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDefinition.h"

#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "GirlSaviorMusicalPlatesDefinition"

bool UGirlSaviorMusicalPlatesDefinition::IsValidDefinition(FText& OutError) const
{
    if (!((Tier == 1 && Sequence.Num() == 2 && FirstPhraseLength == 2)
        || (Tier == 2 && Sequence.Num() == 3 && FirstPhraseLength == 3)
        || (Tier == 3 && Sequence.Num() == 6 && FirstPhraseLength == 3)))
    {
        OutError = LOCTEXT("BadPhraseLengths", "Проверьте длину мелодии и деление на фразы для выбранной ступени музыкальных плит.");
        return false;
    }

    for (int32 Step = 0; Step < Sequence.Num(); ++Step)
    {
        if (!IsKnownSymbol(Sequence[Step]) || (Step > 0 && Sequence[Step] == Sequence[Step - 1]))
        {
            OutError = LOCTEXT("BadSequence", "Мелодия должна состоять из известных знаков без соседних повторов.");
            return false;
        }
    }

    if (!FMath::IsFinite(SignalSeconds) || SignalSeconds <= 0.f
        || !FMath::IsFinite(BetweenSignalsSeconds) || BetweenSignalsSeconds <= 0.f
        || !FMath::IsFinite(BetweenPhrasesSeconds) || BetweenPhrasesSeconds <= 0.f)
    {
        OutError = LOCTEXT("BadTiming", "Сигналы и паузы музыкальных плит должны иметь положительную длительность.");
        return false;
    }
    if (!NoteSounds.IsEmpty() && NoteSounds.Num() != SymbolCount)
    {
        OutError = LOCTEXT("BadNoteSounds", "Для звуков музыкальных плит нужны четыре ячейки по порядку знаков.");
        return false;
    }

    OutError = FText::GetEmpty();
    return true;
}

USoundBase* UGirlSaviorMusicalPlatesDefinition::GetNoteSound(EGirlSaviorMusicalPlateSymbol Symbol) const
{
    const int32 NoteIndex = static_cast<int32>(Symbol);
    return NoteSounds.IsValidIndex(NoteIndex) ? NoteSounds[NoteIndex].Get() : nullptr;
}

bool UGirlSaviorMusicalPlatesDefinition::IsKnownSymbol(EGirlSaviorMusicalPlateSymbol Symbol)
{
    return static_cast<int32>(Symbol) < SymbolCount;
}

#undef LOCTEXT_NAMESPACE
