#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "DataTableUtils.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Csv/CsvParser.h"
#include "Story/GirlSaviorDialogueTableRows.h"
#include "Story/GirlSaviorDialogueRunner.h"
#include "Story/GirlSaviorRelationshipProgression.h"
#include "Story/GirlSaviorStorySave.h"
#include "Story/GirlSaviorVisualNovelCatalog.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSavedDialogueContentTest, "GirlSavior.Story.SavedDialogueContent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSavedDialogueContentTest::RunTest(const FString& Parameters)
{
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Saved Camp definition"), Camp)
        || !TestNotNull(TEXT("Saved visual novel catalog reference"), Camp->VisualNovelCatalog.Get()))
    {
        return false;
    }

    const auto* Catalog = Camp->VisualNovelCatalog.Get();
    const FName SceneId(TEXT("C01_M01"));
    const UDataTable* Lines = nullptr;
    const auto* Scene = Catalog->FindBoundVisualNovelScene(SceneId, Lines);
    if (!TestNotNull(TEXT("Saved introduction binding"), Scene))
    {
        return false;
    }

    const auto CompareToSource = [this](const UDataTable* Saved, UScriptStruct* RowType, const FString& RelativePath)
    {
        if (!TestNotNull(RelativePath + TEXT(" has a saved table"), Saved)
            || !TestTrue(RelativePath + TEXT(" has the expected row type"), Saved->GetRowStruct() == RowType))
        {
            return;
        }
        FString Csv;
        if (!TestTrue(RelativePath + TEXT(" is readable"),
            FFileHelper::LoadFileToString(Csv, *(FPaths::ProjectDir() / TEXT("../Docs/Narrative/Dialogues") / RelativePath))))
        {
            return;
        }
        UDataTable* Source = NewObject<UDataTable>();
        Source->RowStruct = RowType;
        for (const FString& Problem : Source->CreateTableFromCSVString(Csv))
        {
            AddError(RelativePath + TEXT(": ") + Problem);
        }
        TestEqual(RelativePath + TEXT(" row count"), Saved->GetRowMap().Num(), Source->GetRowMap().Num());
        for (const auto& Pair : Source->GetRowMap())
        {
            const uint8* SavedRow = Saved->FindRowUnchecked(Pair.Key);
            if (!TestNotNull(Pair.Key.ToString() + TEXT(" exists in the saved table"), SavedRow))
            {
                continue;
            }
            for (TFieldIterator<FProperty> Property(RowType); Property; ++Property)
            {
                TestEqual(Pair.Key.ToString() + TEXT(".") + Property->GetName(),
                    DataTableUtils::GetPropertyValueAsString(*Property, SavedRow, EDataTableExportFlags::UseSimpleText),
                    DataTableUtils::GetPropertyValueAsString(*Property, Pair.Value, EDataTableExportFlags::UseSimpleText));
            }
        }
    };

    CompareToSource(Catalog->Scenes, FGirlSaviorDialogueSceneRow::StaticStruct(), TEXT("Scenes.csv"));
    CompareToSource(Catalog->Speakers, FGirlSaviorDialogueSpeakerRow::StaticStruct(), TEXT("Speakers.csv"));
    CompareToSource(Catalog->Emotions, FGirlSaviorDialogueEmotionRow::StaticStruct(), TEXT("Emotions.csv"));
    CompareToSource(Lines, FGirlSaviorDialogueRow::StaticStruct(), Scene->SourceFile);
    TestNotNull(TEXT("Saved Campfire background"), Catalog->CampfireBackground.Get());
    TestNotNull(TEXT("Saved Expedition Table background"), Catalog->ExpeditionTableBackground.Get());
    using namespace GirlSavior::Story;
    for (const FName PersonalSceneId : {LioraRouteTalkSceneId, LioraTrustSceneId, LioraClosenessSceneId,
        LioraFriendshipSceneId, LioraRomanceSceneId})
    {
        const UDataTable* PersonalLines = nullptr;
        const auto* PersonalScene = Catalog->FindBoundVisualNovelScene(PersonalSceneId, PersonalLines);
        const FString Name = PersonalSceneId.ToString();
        if (!TestNotNull(Name + TEXT(" has a saved Camp binding"), PersonalScene))
        {
            continue;
        }
        CompareToSource(PersonalLines, FGirlSaviorDialogueRow::StaticStruct(), PersonalScene->SourceFile);
        TestEqual(Name + TEXT(" uses the Table location"), PersonalScene->LocationId, FName(TEXT("ExpeditionTable")));
        const FText* Title = Catalog->SceneTitles.Find(PersonalSceneId);
        TestTrue(Name + TEXT(" has a journal and topic title"), Title && !Title->IsEmpty());
        FGirlSaviorDialogueRunner Runner;
        FString Error;
        if (!TestTrue(Name + TEXT(" starts with rescue visit facts"),
            Runner.StartScene(PersonalSceneId, *PersonalScene, *PersonalLines, {true}, Error)))
        {
            AddError(Error);
            continue;
        }
        if (PersonalSceneId != LioraClosenessSceneId)
        {
            continue;
        }
        const FName ChoiceIds[] = {TEXT("C02_S02_Hero_D05"), TEXT("C02_S02_Hero_D06"), TEXT("C02_S02_Hero_D07")};
        const EGirlSaviorLioraRelationship ExpectedDrafts[] = {
            EGirlSaviorLioraRelationship::Friendship, EGirlSaviorLioraRelationship::Romance,
            EGirlSaviorLioraRelationship::Undecided};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(ChoiceIds); ++Index)
        {
            FGirlSaviorDialogueRunner Branch = Runner;
            while (Branch.AdvanceLine())
            {
            }
            if (!TestTrue(TEXT("Imported reply is selectable"), Branch.SelectChoice(ChoiceIds[Index])))
            {
                continue;
            }
            while (Branch.AdvanceLine())
            {
            }
            const auto ExpectedExit = Index == 2 ? EGirlSaviorDialogueExit::Defer : EGirlSaviorDialogueExit::Complete;
            TestEqual(TEXT("Authored route reaches the expected exit"), Branch.GetCurrentExit(), ExpectedExit);
            TestEqual(TEXT("Authored route carries the expected draft"), Branch.GetLioraRelationshipDraft(),
                ExpectedDrafts[Index]);
            FGirlSaviorDialogueRunner Restored;
            if (TestEqual(TEXT("Saved row and choice history restore the route"),
                Restored.RestoreScene(PersonalSceneId, *PersonalScene, *PersonalLines, {true},
                    Branch.GetCurrentLineId(), Branch.GetSelectedChoiceIds(), Error), EGirlSaviorDialogueRestoreResult::Restored))
            {
                TestEqual(TEXT("Restored route preserves its terminal kind"), Restored.GetCurrentExit(), ExpectedExit);
                TestEqual(TEXT("Restored route preserves its draft"), Restored.GetLioraRelationshipDraft(), ExpectedDrafts[Index]);
            }
        }
    }
    if (Catalog->Emotions && Catalog->Emotions->GetRowStruct() == FGirlSaviorDialogueEmotionRow::StaticStruct())
    {
        for (const FName Key : {FName(TEXT("Hero_Default")), FName(TEXT("Liora_Default"))})
        {
            const auto* Emotion = Catalog->Emotions->FindRow<FGirlSaviorDialogueEmotionRow>(Key, TEXT("Portrait"));
            if (TestNotNull(Key.ToString() + TEXT(" is authored"), Emotion))
            {
                TestNotNull(Key.ToString() + TEXT(" resolves its portrait"), Emotion->Portrait.LoadSynchronous());
            }
        }
    }
    const auto* Entry = Lines->FindRow<FGirlSaviorDialogueRow>(Scene->EntryRowName, TEXT("Introduction entry"));
    if (TestNotNull(TEXT("Stable intro entry"), Entry))
    {
        TestEqual(TEXT("Authored Cyrillic survives saved import"), Entry->Text.ToString(),
            FString(TEXT("Костёр я увидела сразу. А тебя пришлось подождать.")));
    }

    const FName Replies[] = {TEXT("C01_M01_Hero_D04"), TEXT("C01_M01_Hero_D05")};
    const FName Reactions[] = {TEXT("C01_M01_Liora_D06"), TEXT("C01_M01_Liora_D07")};
    const FName Question(TEXT("C01_M01_Liora_D03"));
    const FName Terminal(TEXT("C01_M01_Liora_D08"));
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Replies); ++Index)
    {
        FGirlSaviorDialogueRunner Runner;
        FString Error;
        if (!TestTrue(TEXT("Runner accepts the saved introduction"),
            Runner.StartScene(SceneId, *Scene, *Lines, {true}, Error)))
        {
            AddError(Error);
            return false;
        }
        while (Runner.AdvanceLine())
        {
        }
        if (!TestEqual(TEXT("Imported opening stops at the choice"), Runner.GetCurrentLineId(), Question)
            || !TestTrue(TEXT("Select the imported reply"), Runner.SelectChoice(Replies[Index]))
            || !TestEqual(TEXT("Imported branch shows its own reaction"), Runner.GetCurrentLineId(), Reactions[Index]))
        {
            return false;
        }
        while (Runner.AdvanceLine())
        {
        }
        TestEqual(TEXT("Imported branches share the terminal"), Runner.GetCurrentLineId(), Terminal);
        TestTrue(TEXT("Confirm completion on the imported terminal"), Runner.RequestCompletion());
    }
    return !HasAnyErrors();
}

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

        const FCsvParser Parser(Csv);
        const auto& RawRows = Parser.GetRows();
        TSet<FString> RawKeys;
        for (int32 RowIndex = 1; RowIndex < RawRows.Num(); ++RowIndex)
        {
            if (!TestFalse(File + TEXT(" has a row without cells"), RawRows[RowIndex].IsEmpty()))
            {
                return nullptr;
            }
            const FString Key = FString(RawRows[RowIndex][0]).ToLower();
            if (!TestTrue(File + TEXT(" has a unique key: ") + Key, !Key.IsEmpty() && !RawKeys.Contains(Key)))
            {
                return nullptr;
            }
            RawKeys.Add(Key);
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
