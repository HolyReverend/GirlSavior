#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Story/GirlSaviorDialogueTableRows.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorDialogueDataTableImportTest, "GirlSavior.Story.DialogueDataTableImport",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorDialogueDataTableImportTest::RunTest(const FString& Parameters)
{
    const FString SourceDirectory = FPaths::ProjectDir() / TEXT("../Docs/Narrative/Dialogues");
    const auto ImportTable = [this, &SourceDirectory](const FString& File, UScriptStruct* RowStruct) -> UDataTable*
    {
        FString Csv;
        if (!TestTrue(*FString::Printf(TEXT("Read %s"), *File),
            FFileHelper::LoadFileToString(Csv, *(SourceDirectory / File))))
        {
            return nullptr;
        }

        UDataTable* Table = NewObject<UDataTable>();
        Table->RowStruct = RowStruct;
        const TArray<FString> Problems = Table->CreateTableFromCSVString(Csv);
        for (const FString& Problem : Problems)
        {
            AddError(FString::Printf(TEXT("%s: %s"), *File, *Problem));
        }
        return Problems.IsEmpty() ? Table : nullptr;
    };

    const UDataTable* Scenes = ImportTable(TEXT("Scenes.csv"), FGirlSaviorDialogueSceneRow::StaticStruct());
    const UDataTable* Speakers = ImportTable(TEXT("Speakers.csv"), FGirlSaviorDialogueSpeakerRow::StaticStruct());
    const UDataTable* Emotions = ImportTable(TEXT("Emotions.csv"), FGirlSaviorDialogueEmotionRow::StaticStruct());
    if (!Scenes || !Speakers || !Emotions || !TestFalse(TEXT("Scene index has entries"), Scenes->GetRowMap().IsEmpty()))
    {
        return false;
    }

    const FString LookupContext(TEXT("Dialogue CSV import"));
    for (const FName SceneId : Scenes->GetRowNames())
    {
        const auto* Scene = Scenes->FindRow<FGirlSaviorDialogueSceneRow>(SceneId, LookupContext);
        const UDataTable* Dialogue = ImportTable(Scene->SourceFile, FGirlSaviorDialogueRow::StaticStruct());
        if (!Dialogue)
        {
            continue;
        }

        const auto* Entry = Dialogue->FindRow<FGirlSaviorDialogueRow>(Scene->EntryRowName, LookupContext, false);
        if (TestNotNull(TEXT("Scene entry points into its own table"), Entry))
        {
            TestEqual(TEXT("Entry is a dialogue line"), Entry->RowType, EGirlSaviorDialogueRowType::Line);
        }

        TSet<int32> DialogueNumbers;
        for (const FName RowName : Dialogue->GetRowNames())
        {
            const auto* Row = Dialogue->FindRow<FGirlSaviorDialogueRow>(RowName, LookupContext);
            TestEqual(TEXT("Row scene ID"), Row->SceneId, SceneId);
            TestEqual(TEXT("Row location matches scene"), Row->LocationId, Scene->LocationId);
            TestEqual(TEXT("Row dialogue type matches scene"), Row->DialogueType, Scene->DialogueType);
            TestTrue(TEXT("Dialogue number is positive and unique in the scene"),
                Row->DialogueNumber > 0 && !DialogueNumbers.Contains(Row->DialogueNumber));
            DialogueNumbers.Add(Row->DialogueNumber);

            const FName ExpectedName(*FString::Printf(TEXT("%s_%s_D%02d"),
                *SceneId.ToString(), *Row->SpeakerId.ToString(), Row->DialogueNumber));
            TestEqual(TEXT("DataTable key matches scene, speaker and number"), RowName, ExpectedName);
            TestFalse(TEXT("Player text imports into FText"), Row->Text.IsEmpty());
            TestTrue(TEXT("Speaker ID resolves"), Speakers->GetRowMap().Contains(Row->SpeakerId));

            for (const FName TargetName : {Row->FromRowName, Row->NextRowName})
            {
                if (!TargetName.IsNone())
                {
                    const auto* Target = Dialogue->FindRow<FGirlSaviorDialogueRow>(TargetName, LookupContext, false);
                    TestTrue(*FString::Printf(TEXT("%s references a local line %s"),
                        *RowName.ToString(), *TargetName.ToString()),
                        Target && Target->RowType == EGirlSaviorDialogueRowType::Line);
                }
            }

            if (!Row->EmotionId.IsNone())
            {
                const FName EmotionName(*FString::Printf(TEXT("%s_%s"),
                    *Row->SpeakerId.ToString(), *Row->EmotionId.ToString()));
                const auto* Emotion =
                    Emotions->FindRow<FGirlSaviorDialogueEmotionRow>(EmotionName, LookupContext, false);
                if (TestNotNull(TEXT("Speaker and emotion pair resolves"), Emotion))
                {
                    TestEqual(TEXT("Emotion speaker matches row"), Emotion->SpeakerId, Row->SpeakerId);
                    TestEqual(TEXT("Emotion ID matches row"), Emotion->EmotionId, Row->EmotionId);
                }
            }
        }
    }

    UDataTable* TextFixture = NewObject<UDataTable>();
    TextFixture->RowStruct = FGirlSaviorDialogueRow::StaticStruct();
    const FString FixtureCsv =
        TEXT("Name,SceneId,LocationId,DialogueType,SpeakerId,DialogueNumber,Text,EmotionId,RowType,")
        TEXT("FromRowName,NextRowName,Exit,ConditionId,DraftOutcomeId,Direction\n")
        TEXT("C01_M01_Hero_D02,C01_M01,Campfire,Meet,Hero,2,\"Да, это \"\"Костёр\"\".\",,Choice,")
        TEXT("C01_M01_Liora_D01,,Defer,,,\n");
    const TArray<FString> FixtureProblems = TextFixture->CreateTableFromCSVString(FixtureCsv);
    for (const FString& Problem : FixtureProblems)
    {
        AddError(Problem);
    }
    const auto* Choice = TextFixture->FindRow<FGirlSaviorDialogueRow>(
        TEXT("C01_M01_Hero_D02"), LookupContext, false);
    if (TestNotNull(TEXT("Choice imported by Name"), Choice))
    {
        TestEqual(TEXT("Cyrillic, comma and quotes survive import"), Choice->Text.ToString(),
            FString(TEXT("Да, это \"Костёр\".")));
        TestEqual(TEXT("Choice enum"), Choice->RowType, EGirlSaviorDialogueRowType::Choice);
        TestEqual(TEXT("Named parent row"), Choice->FromRowName, FName(TEXT("C01_M01_Liora_D01")));
        TestEqual(TEXT("Deferred exit enum"), Choice->Exit, EGirlSaviorDialogueExit::Defer);
        TestTrue(TEXT("Optional name fields import as None"), Choice->EmotionId.IsNone() && Choice->NextRowName.IsNone()
            && Choice->ConditionId.IsNone() && Choice->DraftOutcomeId.IsNone());
        TestTrue(TEXT("Empty direction imports as an empty string"), Choice->Direction.IsEmpty());
    }
    return !HasAnyErrors();
}

#endif
