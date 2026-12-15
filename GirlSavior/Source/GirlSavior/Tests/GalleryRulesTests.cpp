#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Expeditions/Puzzles/MagicShootingGallery.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGalleryRulesTest, "GirlSavior.Expeditions.MagicShootingGallery.Rounds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGalleryRulesTest::RunTest(const FString&)
{
    using namespace GirlSavior::Gallery;
    for (int32 Tier = 1; Tier <= 3; ++Tier)
    {
        FRound Game(Tier);
        TestTrue(TEXT("Start once"), Game.Start(5.) && !Game.Start(5.1));
        TestTrue(TEXT("No preparation shot"), Game.Contact(0, 5.9, 6.25) == EContact::Ignored);
        TestTrue(TEXT("No restored projectile"), Game.Contact(0, -1., 6.25) == EContact::Ignored);
        TestTrue(TEXT("First contact"), Game.Contact(0, 6.15, 6.25) == EContact::Credited);
        TestTrue(TEXT("One disc once"), Game.Contact(0, 6.15, 6.25) == EContact::Ignored && Game.View(6.25).Score == 1);
        const double End = 6. + SignalSeconds + (Tier == 1 ? 12 : Tier == 2 ? 18 : 8);
        TestTrue(TEXT("No late credit"), Game.Contact(1, End - .2, End) == EContact::Ignored && Game.Phase == EPhase::Timeout);
        TestTrue(TEXT("Restart immediately"), Game.Start(End) && Game.View(End).Score == 0);
        for (int32 Pair = 0; Pair < (Tier == 3 ? 3 : 1); ++Pair)
        {
            for (int32 Step = 0; Step <= 240; ++Step)
            {
                double Previous = -10.;
                const int32 Order[] = {0, 2, 3, 1};
                for (int32 I = 0; I < TargetCount(Tier); ++I)
                {
                    const FVector Delta = TargetCenter(Tier, Pair, Tier == 2 ? Order[I] : I, Step / 30.) - GirlSavior::Gallery::Mark;
                    TestTrue(TEXT("Six metre sightline"), Delta.Size() < 600.);
                    const double Angle = FMath::Atan2(Delta.Y, Delta.X);
                    if (Tier != 3) { TestTrue(TEXT("Neighbour cannot intercept centre"), Angle - Previous > .15); }
                    Previous = Angle;
                }
            }
        }
        if (Tier < 3)
        {
            for (int32 I = TargetCount(Tier)-1; I >= 0; --I) { Game.Contact(I, End+1.85, End+2.); }
            TestTrue(TEXT("Final score locks"), Game.Phase == EPhase::Solved && Game.View(End+3.).Score == Total(Tier) && !Game.Start(End+4.));
        }
    }
    for (double Time : {1.5, 1.999, 2., 3.999, 4., 4.5, 4.999, 5., 6.999, 7.})
    {
        FRound Game(3);
        Game.Start(0.);
        const double At = DrawSeconds + SignalSeconds + Time;
        Game.Advance(At);
        const bool bOpen = Time == 2. || Time == 3.999 || Time == 5. || Time == 6.999;
        const auto V = Game.View(At);
        TestEqual(TEXT("Visual opening"), V.bOpen, bOpen);
        TestEqual(TEXT("Anticipation"), V.bWarning, Time == 1.5 || Time == 1.999 || Time == 4.5 || Time == 4.999);
        TestTrue(TEXT("Impact controls window"), Game.Contact(1, At-.2, At) == (bOpen ? EContact::Credited : EContact::Closed));
    }
    FRound Game(3);
    Game.Start(0.);
    Game.Contact(1, 3., 3.3);
    TestTrue(TEXT("Pair one shutter first"), Game.Contact(0, 3.5, 4.) == EContact::NextPair);
    TestTrue(TEXT("Old shot in new pair"), Game.Contact(0, 3.8, 5.1) == EContact::Ignored);
    Game.Contact(0, 5.1, 5.4);
    TestTrue(TEXT("Second opening"), Game.Contact(1, 10., 10.1) == EContact::NextPair);
    Game.Contact(0, 12., 12.1);
    Game.Advance(19.2);
    TestTrue(TEXT("Failed third pair"), Game.View(19.2).Score == 5 && Game.Phase == EPhase::Timeout);
    TestTrue(TEXT("Retry only two"), Game.Start(19.2) && Game.View(19.2).Score == 4 && Game.Pair == 2);
    for (bool bThreat : {true,false})
    {
        auto Interrupted = Game;
        Interrupted.Interrupt(19.3, bThreat);
        TestTrue(TEXT("Interruption clears pairs"), Interrupted.Pair == 0 && Interrupted.View(19.4).Score == 0 && Interrupted.Start(19.4));
    }
    Game.Contact(0, 21.1, 21.3);
    TestTrue(TEXT("All six"), Game.Contact(1, 23., 23.2) == EContact::Solved && Game.View(23.3).Score == 6);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGalleryCurtainClockTest, "GirlSavior.Expeditions.MagicShootingGallery.CurtainClock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGalleryCurtainClockTest::RunTest(const FString&)
{
    using namespace GirlSavior::Gallery;
    FRound Game(3);
    TestEqual(TEXT("Closed before activation"), Game.View(9.).CurtainOpen, 0.);
    Game.Start(10.);
    TestEqual(TEXT("Halfway after half a second"), Game.View(10.5).CurtainOpen, .5);
    TestTrue(TEXT("Draw finishes before the starting signal"), Game.View(11.).SignalAge == 0.
        && Game.View(11.).CurtainOpen == 1. && Game.View(11.).Seconds == 8);
    TestTrue(TEXT("Signal is not live"), Game.Contact(0, 11., 11.1) == EContact::Ignored);
    TestTrue(TEXT("Earlier launch stays ineligible"), Game.Contact(0, 11.1, 11.3) == EContact::Ignored);
    TestEqual(TEXT("Full round after signal"), Game.View(11.3).Seconds, 8);
    Game.Contact(0, 11.15, 11.4);
    Game.Contact(1, 13., 13.25);
    TestTrue(TEXT("Pair banked at last hit"), Game.Pair == 1 && Game.View(13.25).Score == 2);
    TestTrue(TEXT("Covered switch"), Game.View(13.62).CurtainOpen == 0. && Game.View(13.62).FinaleAge < 0.);
    TestTrue(TEXT("No shots during fast draw"), Game.Contact(0, 13.95, 14.) == EContact::Ignored);
    auto Cancelled = Game;
    const double AtCancel = Cancelled.View(14.).CurtainOpen;
    Cancelled.Interrupt(14., true);
    TestTrue(TEXT("Threat closes continuously and removes pair"), Cancelled.View(14.).CurtainOpen == AtCancel
        && Cancelled.View(14.).Score == 0 && Cancelled.View(15.).CurtainOpen == 0. && Cancelled.View(15.).FinaleAge < 0.);
    Game.Advance(14.25);
    TestTrue(TEXT("Automatic restart on a full clock"), Game.Phase == EPhase::Live && Game.View(14.25).Seconds == 8);
    Game.Advance(22.3);
    TestTrue(TEXT("Spent pair closes before the puff"), Game.Phase == EPhase::Timeout && Game.View(22.3).FinaleAge < 0.);
    auto Retry = Game;
    const double Before = Retry.View(22.43).CurtainOpen;
    TestTrue(TEXT("One retry request during closure"), Retry.Start(22.43) && !Retry.Start(22.44));
    TestTrue(TEXT("No jump or new puff"), FMath::IsNearlyEqual(Retry.View(22.43).CurtainOpen, Before)
        && Retry.View(22.87).CurtainOpen < .03 && Retry.View(23.).FinaleAge < 0.);
    Retry.Advance(24.1);
    TestTrue(TEXT("Same pair and all eight seconds"), Retry.Pair == 1 && Retry.Phase == EPhase::Live && Retry.View(24.1).Seconds == 8);
    TestTrue(TEXT("Puff can be interrupted"), Game.View(23.55).FinaleAge > 0. && Game.Start(23.55)
        && Game.View(23.55).FinaleAge < 0. && Game.View(23.55).CurtainOpen == 0.);
    return true;
}
#endif
