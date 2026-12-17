#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Expeditions/Passages/GirlSaviorPassagePath.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPassageBendTest, "GirlSavior.Seamless.CampOrientation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPassageBendTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::Passage;
    for (const int32 Turn : {0, 1, -1, 2})
    {
        for (const FVector RearPosition : {FVector(10700.,-2755.,0.), FVector(-4000.,12000.,0.)})
        {
            const FQuat Rotation = FRotator(0., Turn*90., 0.).Quaternion();
            const FTransform Gateway(Rotation, RearPosition - Rotation.RotateVector(FVector(7100.,245.,0.)));
            const FPath Path = FPath::AtGateway(Gateway);
            TestEqual(TEXT("Socket quarter turn"), Path.Turn, Turn);
            TestTrue(TEXT("Camp rotation remains authored"), Path.Camp.GetRotation().IsIdentity());
            TestTrue(TEXT("Fire and table keep direction"), (Path.Camp.TransformPosition({20,60,0})
                - Path.Camp.TransformPosition({-390,-410,0})).Equals({410,470,0},.001));
            TestTrue(TEXT("Approach and departure face +X"),
                (Path.FloorAt(3500) - Path.FloorAt(1100)).Equals({2400,0,0},.001));
            TestTrue(TEXT("Saved opening preserved"), Path.FloorAt(7100).Equals(RearPosition,.001));
            TestTrue(TEXT("No new segment before gateway"), Path.FloorAt(5900).Equals(
                Gateway.TransformPosition({5900,245,0}), .001));
            for (double X : {-1100., 1100.})
            {
                for (double Y : {-800., 800.})
                    TestTrue(TEXT("Entire Camp stays on the first axis"), FMath::IsNearlyEqual(
                        Path.Station(Path.Camp.TransformPosition({X, Y, 90.})), X, .001));
            }
            for (double X : {6000., 6500., 7100., 7700., 8250.})
            {
                for (double Side : {-520., 0., 520.})
                {
                    const FVector Position = Gateway.TransformPosition({X, FPath::LaneY + Side, 90.});
                    TestTrue(TEXT("Both edges of occupied gateway stay on far arm"),
                        FMath::IsNearlyEqual(Path.Station(Position), X, .001));
                }
            }
            double Travel = 0.;
            for (int32 X = 1100; X <= 7100; X += 10)
            {
                const FVector Floor = Path.FloorAt(X);
                if (X > 1100 && X <= 5900) Travel += (Floor - Path.FloorAt(X-10)).Size();
                if (!FMath::IsNearlyEqual(Path.Station(Floor), double(X), .001))
                {
                    AddError(FString::Printf(TEXT("Inconsistent distance turn=%d x=%d"), Turn, X));
                    return false;
                }
                if (!Turn || X < 3500 || X > 5900) continue;
                const FVector Local = Floor - Path.FloorAt(3500);
                bool bSupported = false;
                bool bClear = true;
                Path.ForEachBendBox([&](FVector Center, FVector Extent)
                {
                    const FBox Bounds(Center-Extent,Center+Extent);
                    if (Center.Z < 0.) bSupported |= Bounds.ExpandBy(.01).IsInsideOrOn(Local);
                    else bClear &= !Bounds.ExpandBy(42.).IsInsideOrOn(Local + FVector(0,0,90));
                });
                if (!bSupported || !bClear)
                {
                    AddError(FString::Printf(TEXT("Unsafe turn=%d x=%d"), Turn, X));
                    return false;
                }
            }
            TestTrue(TEXT("Two 24 m galleries"), FMath::IsNearlyEqual(Travel,4800.,.001));
        }
    }
    return true;
}
#endif
