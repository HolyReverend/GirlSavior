#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzleDefinition.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionPuzzleDefinition"

UGirlSaviorExpeditionPuzzleDefinition::UGirlSaviorExpeditionPuzzleDefinition()
{
    RequestText = LOCTEXT("CrackedVaseRequest", "«Разбей вазу с одной трещиной. Её всё равно пора выбросить».");
    DirectHint = LOCTEXT("CrackedVaseHint", "Идите по отметкам на полу к вазе с крупной трещиной и опрокиньте её.");
}

bool UGirlSaviorExpeditionPuzzleDefinition::IsValidDefinition(FText& OutError) const
{
    if (RequestSourceId.IsNone() || VaseSourceId.IsNone() || RequestSourceId == VaseSourceId
        || RequestText.IsEmptyOrWhitespace() || DirectHint.IsEmptyOrWhitespace())
    {
        OutError = LOCTEXT("InvalidDefinition", "У загадки должны быть разные точки просьбы и вазы, текст просьбы и подсказка.");
        return false;
    }

    OutError = FText::GetEmpty();
    return true;
}

#undef LOCTEXT_NAMESPACE
