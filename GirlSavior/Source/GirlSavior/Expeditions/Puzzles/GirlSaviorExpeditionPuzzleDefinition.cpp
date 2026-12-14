#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzleDefinition.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionPuzzleDefinition"

UGirlSaviorExpeditionPuzzleDefinition::UGirlSaviorExpeditionPuzzleDefinition()
{
    RequestText = LOCTEXT("CrackedVaseRequest", "«Разбей вазу с одной трещиной. Её всё равно пора выбросить».");
    StatueRequest = LOCTEXT("StatueRequest", "«Обойди статую по кругу. Она любит внимание».");
    StatueHint = LOCTEXT("StatueHint", "Идите по отметкам к статуе. Встаньте на любой след и идите туда, куда смотрят носки, пока не вернётесь к первому следу.");
    DirectHint = LOCTEXT("CrackedVaseHint", "Идите по отметкам на полу к вазе с крупной трещиной и опрокиньте её.");
}

bool UGirlSaviorExpeditionPuzzleDefinition::IsValidDefinition(FText& OutError) const
{
    if (bRunawayKey)
    {
        if (!FMath::IsWithinInclusive(StartRadiusCm, 160.f, 400.f)
            || !FMath::IsWithinInclusive(StopRadiusCm, 65.f, 135.f) || !RestSound || !SolveSound)
        {
            OutError = LOCTEXT("InvalidChase", "Проверьте параметры погони и звуки ключа.");
            return false;
        }
        OutError = FText::GetEmpty();
        return true;
    }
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
