#include "Combat/GirlSaviorFireSchedule.h"
#if defined(GIRLSAVIOR_SCHEDULE_STANDALONE)
#include <cstdio>
int main()
{
 int Failures = 0;
 auto Check = [&](bool Pass, const char* Label) { std::printf("%s %s\n", Pass ? "PASS" : "FAIL", Label); Failures += !Pass; };
#else
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorDuckCurseHeroTest, "GirlSavior.Expeditions.DuckCurse.Hero",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorDuckCurseHeroTest::RunTest(const FString& Parameters)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!World) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>();
    if (!TestNotNull(TEXT("Hero"), Hero)) { return false; }
    auto* Fire = Hero->GetFireComponent();
    auto* Movement = Hero->GetCharacterMovement();
    Movement->SetMovementMode(MOVE_Walking);
    const float WalkSpeed = Movement->GetMaxSpeed();
    const double Now = World->GetTimeSeconds();
    Fire->Schedule.Launched(Now, 4.);
    Fire->SetFireButtonDown(true);

    Hero->SetDuckCurseActive(true);
    TestEqual(TEXT("Normal walking increases"), Movement->GetMaxSpeed(), WalkSpeed * 1.25f);
    Movement->SetMovementMode(MOVE_Falling);
    TestEqual(TEXT("Air control uses the base cap"), Movement->GetMaxSpeed(), Movement->MaxWalkSpeed);
    Movement->SetMovementMode(MOVE_Walking);
    TestEqual(TEXT("The shot interval stays in effect"), Fire->GetNextShotGameTime(), Now + .25);
    TestFalse(TEXT("Activation cancels held fire"), Fire->Schedule.ConsumeDue(Now + .25));

    int32 Denials = 0;
    const FDelegateHandle Handle = Hero->OnDuckFireDenied.AddLambda([&Denials] { ++Denials; });
    Fire->SetFireButtonDown(false);
    Fire->SetFireButtonDown(true);
    TestEqual(TEXT("Attempt broadcasts denial"), Denials, 1);
    Hero->OnDuckFireDenied.Remove(Handle);

    Hero->SetDuckCurseActive(false);
    TestEqual(TEXT("Recovery restores normal walking"), Movement->GetMaxSpeed(), WalkSpeed);
    TestFalse(TEXT("Denied press stays cancelled after recovery"), Fire->Schedule.ConsumeDue(Now + .25));
    Fire->SetFireButtonDown(false);
    Fire->SetFireButtonDown(true);
    TestFalse(TEXT("Fresh press still respects cooldown"), Fire->Schedule.ConsumeDue(Now + .249));
    TestTrue(TEXT("Fresh held press resumes after cooldown"), Fire->Schedule.ConsumeDue(Now + .25));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFireScheduleTest, "GirlSavior.Combat.FireSchedule",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGirlSaviorFireScheduleTest::RunTest(const FString& Parameters)
{
 auto Check = [&](bool Pass, const char* Label) { TestTrue(UTF8_TO_TCHAR(Label), Pass); };
#endif
#endif
#if defined(GIRLSAVIOR_SCHEDULE_STANDALONE) || WITH_DEV_AUTOMATION_TESTS
 FGirlSaviorFireSchedule S;
 S.Press(0.); S.Release();
 Check(S.ConsumeDue(0.), "ready short tap survives release");
 S.Launched(0., 4.);
 Check(!S.ConsumeDue(.25), "released tap never repeats");
 S.Press(.1); S.Release();
 Check(!S.ConsumeDue(.1), "cooldown tap discarded");
 Check(!S.ConsumeDue(.25), "cooldown tap is not buffered");
 S.Press(.2);
 Check(!S.ConsumeDue(.249), "held input cannot bypass deadline");
 Check(S.ConsumeDue(.25), "held input fires at deadline");
 S.Launched(.25, 4.);
 S.Release(); S.Press(.3); S.Release(); S.Press(.31);
 Check(!S.ConsumeDue(.49), "ordered release press retains cooldown");
 Check(S.ConsumeDue(.5), "new held press crosses cooldown");
 S.Launched(.5, 8.);
 Check(!S.ConsumeDue(.624), "new rate applies after launch");
 Check(S.ConsumeDue(.625), "eight per second sets .125 interval");
 S.Launched(.625, 4.); S.Cancel();
 Check(!S.ConsumeDue(1.), "cancel requires new press");
 S.Press(.7); S.Release();
 Check(!S.ConsumeDue(.875), "cancel preserves deadline and discards early tap");
 S.Press(1.); S.Cancel();
 Check(!S.ConsumeDue(1.), "cancel clears ready press as well as held");
 S.Press(1.);
 Check(S.ConsumeDue(1.), "fresh press rearms");
 S.Launched(1.,4.);
 Check(S.ConsumeDue(3.), "hitch resumes held fire");
 S.Launched(3.,4.);
 Check(!S.ConsumeDue(3.) && !S.ConsumeDue(3.249), "hitch never produces catch-up burst");
 Check(S.ConsumeDue(3.25), "next interval starts at actual resumed shot");
 S.Launched(3.25,4.); S.Release(); S.Press(3.3); S.Release();
 Check(!S.ConsumeDue(3.5), "short press readiness measured at edge rather than tick");
#if defined(GIRLSAVIOR_SCHEDULE_STANDALONE)
 return Failures ? 1 : 0;
#else
 return true;
#endif
}
#endif
