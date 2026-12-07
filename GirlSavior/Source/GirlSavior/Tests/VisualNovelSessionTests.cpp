#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Story/GirlSaviorVisualNovelCatalog.h"
#include "Story/GirlSaviorVisualNovelSession.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisualNovelReaderTest, "GirlSavior.Story.VisualNovelReader",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisualNovelReaderTest::RunTest(const FString& Parameters)
{
    using EAction = EGirlSaviorVisualNovelAction;
    const TStrongObjectPtr<UGirlSaviorVisualNovelCatalog> Catalog(LoadObject<UGirlSaviorVisualNovelCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Story/DA_VisualNovelCatalog.DA_VisualNovelCatalog")));
    if (!TestNotNull(TEXT("Saved visual novel catalog"), Catalog.Get()))
    {
        return false;
    }

    const FName SceneId(TEXT("C01_M01"));
    const FName FirstLine(TEXT("C01_M01_Liora_D01"));
    const FName SecondLine(TEXT("C01_M01_Hero_D02"));
    const FName Question(TEXT("C01_M01_Liora_D03"));
    const FName Reply(TEXT("C01_M01_Hero_D04"));
    const FName FinalLine(TEXT("C01_M01_Liora_D08"));
    const TStrongObjectPtr<UGirlSaviorVisualNovelSession> Session(NewObject<UGirlSaviorVisualNovelSession>());
    FString Error;
    if (!TestTrue(TEXT("Start with normal reveal"), Session->Initialize(*Catalog, SceneId, {}, nullptr, {}, Error)))
    {
        AddError(Error);
        return false;
    }
    Session->HandleReaderAction(EAction::Advance);
    TestEqual(TEXT("First Advance reveals the same line"), Session->GetView().LineId, FirstLine);
    TestEqual(TEXT("Fully shown line enters history"), Session->GetView().History.Num(), 1);
    TestTrue(TEXT("Fully shown line is marked read"), Session->GetReadLineIds().Contains(FirstLine));
    Session->HandleReaderAction(EAction::Advance);
    TestEqual(TEXT("Second Advance enters the next line"), Session->GetView().LineId, SecondLine);
    Session->HandleReaderAction(EAction::OpenHistory);
    Session->TickReader(5.f);
    TestFalse(TEXT("Open history pauses reveal"), Session->GetReadLineIds().Contains(SecondLine));

    FGirlSaviorCampaignStoryState Story;
    Story.MergeReadLines(SceneId, {FirstLine, Question});
    if (!TestTrue(TEXT("Start with committed marks"), Session->Initialize(*Catalog, SceneId, Story, nullptr, {}, Error)))
    {
        AddError(Error);
        return false;
    }
    Session->HandleReaderAction(EAction::ToggleSkip);
    Session->TickReader(0.1f);
    TestEqual(TEXT("Skip reaches the first unread line"), Session->GetView().LineId, SecondLine);
    TestFalse(TEXT("Skip stops before revealing unread text"), Session->GetView().bSkip);
    TestFalse(TEXT("Unread text has not been fully shown"), Session->GetReadLineIds().Contains(SecondLine));
    Session->UpdateReadingOptions({45, 0.1f, true, true});
    Session->HandleReaderAction(EAction::ToggleSkip);
    Session->TickReader(0.1f);
    TestEqual(TEXT("Skip reaches a read question"), Session->GetView().LineId, Question);
    TestFalse(TEXT("Skip stops at the read question"), Session->GetView().bSkip);
    TestFalse(TEXT("Advance cannot select an answer"), Session->HandleReaderAction(EAction::Advance));
    TestEqual(TEXT("Both explicit answers are offered"), Session->GetView().Choices.Num(), 2);

    const FGirlSaviorStoryCheckpoint SavedQuestion = Session->GetCheckpoint();
    if (!TestTrue(TEXT("Restore the question"), Session->Initialize(*Catalog, SceneId, Story, &SavedQuestion, {}, Error)))
    {
        AddError(Error);
        return false;
    }
    TestEqual(TEXT("Restore starts history at the current question"), Session->GetView().History.Num(), 1);
    TestEqual(TEXT("Restore immediately shows the available choices"), Session->GetView().Choices.Num(), 2);
    TestEqual(TEXT("Restore applies the settled speaker focus"), Session->GetView().LioraFocus, 1.f);

    const FGirlSaviorVisualNovelReadingOptions InstantOptions{45, 0.1f, true, true};
    if (!TestTrue(TEXT("Start with instant text"),
        Session->Initialize(*Catalog, SceneId, {}, nullptr, InstantOptions, Error)))
    {
        AddError(Error);
        return false;
    }
    Session->HandleReaderAction(EAction::ToggleAuto);
    Session->TickReader(2.f);
    Session->TickReader(2.f);
    TestEqual(TEXT("Auto reaches the question"), Session->GetView().LineId, Question);
    TestFalse(TEXT("Auto stops at the question"), Session->GetView().bAuto);
    TestEqual(TEXT("Auto leaves answers for explicit selection"), Session->GetView().Choices.Num(), 2);
    Session->HandleReaderAction(EAction::SelectChoice, Reply);
    TestEqual(TEXT("Selected reply and reaction enter visit history"), Session->GetView().History.Num(), 5);
    Session->HandleReaderAction(EAction::ToggleAuto);
    Session->TickReader(2.f);
    TestEqual(TEXT("Auto reaches the terminal line"), Session->GetView().LineId, FinalLine);
    TestFalse(TEXT("Auto stops at the terminal line"), Session->GetView().bAuto);
    TestTrue(TEXT("The terminal line presents explicit completion"), Session->GetView().bCanComplete);
    TestFalse(TEXT("Advance cannot complete the scene"), Session->HandleReaderAction(EAction::Advance));
    return true;
}

#endif
