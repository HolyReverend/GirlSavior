#include "Story/GirlSaviorVisualNovelCatalog.h"

#include "Story/GirlSaviorDialogueTableRows.h"

const FGirlSaviorDialogueSceneRow* UGirlSaviorVisualNovelCatalog::FindBoundVisualNovelScene(
    FName SceneId, const UDataTable*& OutLines) const
{
    OutLines = nullptr;
    if (!Scenes || Scenes->GetRowStruct() != FGirlSaviorDialogueSceneRow::StaticStruct()
        || !Speakers || Speakers->GetRowStruct() != FGirlSaviorDialogueSpeakerRow::StaticStruct()
        || !Emotions || Emotions->GetRowStruct() != FGirlSaviorDialogueEmotionRow::StaticStruct())
    {
        return nullptr;
    }

    const auto* Scene = Scenes->FindRow<FGirlSaviorDialogueSceneRow>(SceneId, TEXT("Visual novel catalog"), false);
    if (!Scene || Scene->Presentation != TEXT("VisualNovel")
        || (Scene->Status != TEXT("Draft") && Scene->Status != TEXT("Approved")))
    {
        return nullptr;
    }

    const auto* LineTable = LinesBySceneId.Find(SceneId);
    if (!LineTable || !*LineTable || (*LineTable)->GetRowStruct() != FGirlSaviorDialogueRow::StaticStruct())
    {
        return nullptr;
    }

    for (const auto& Pair : (*LineTable)->GetRowMap())
    {
        const auto* Line = reinterpret_cast<const FGirlSaviorDialogueRow*>(Pair.Value);
        if (!Speakers->GetRowMap().Contains(Line->SpeakerId))
        {
            return nullptr;
        }
        if (!Line->EmotionId.IsNone())
        {
            const FName EmotionKey(*FString::Printf(TEXT("%s_%s"), *Line->SpeakerId.ToString(),
                *Line->EmotionId.ToString()));
            const auto* Emotion = Emotions->FindRow<FGirlSaviorDialogueEmotionRow>(EmotionKey,
                TEXT("Visual novel catalog"), false);
            if (!Emotion || Emotion->SpeakerId != Line->SpeakerId || Emotion->EmotionId != Line->EmotionId
                || Emotion->Portrait.IsNull())
            {
                return nullptr;
            }
        }
    }

    OutLines = LineTable->Get();
    return Scene;
}
