#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzlePropRecipes.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCapriciousReactionTest, "GirlSavior.Expeditions.PuzzleVisuals.CapriciousReactions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCapriciousReactionTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::PuzzleArt;
    FMesh Mark, Plaque;
    BuildVaseMark(Mark);
    BuildRequestPlaque(Plaque, 50);
    const int32 MarkOffset = Plaque.Positions.Num() - Mark.Positions.Num();
    bool bMatches = Mark.IsValid() && Plaque.IsValid() && MarkOffset > 0;
    for (int32 Index = 0; bMatches && Index < Mark.Positions.Num(); ++Index)
    {
        bMatches = Plaque.Positions[MarkOffset + Index] == Mark.Positions[Index];
    }
    TestTrue(TEXT("Floating mark repeats the plaque geometry"), bMatches);
    FMesh Vase, Again, Other;
    BuildVase(Vase, false, 50);
    BuildVase(Again, false, 50);
    BuildVase(Other, false, 51);
    TestTrue(TEXT("Slip varies between runs and repeats on restore"),
        Vase.Colors == Again.Colors && Vase.Colors != Other.Colors);
    AddInfo(FString::Printf(TEXT("Vase %d triangles, sign %d triangles"), Vase.Indices.Num()/3, Mark.Indices.Num()/3));

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Fixture world"), World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Door = World->SpawnActor<AGirlSaviorCombatDoor>();
    auto* Point = World->SpawnActor<AGirlSaviorPuzzleInteractionPoint>();
    if (!TestNotNull(TEXT("Door"), Door) || !TestNotNull(TEXT("Vase point"), Point)) { return false; }
    auto* Guide = NewObject<UProceduralMeshComponent>(Point);
    Guide->SetupAttachment(Point->GetRootComponent());
    Configure(*Guide);
    TestFalse(TEXT("Reject empty guide"), InstallDoorGuide(*Guide, {}, 50));
    const TArray<FVector> Path = {{0, 0, 0}, {400, 0, 0}, {400, 250, 0}};
    TestTrue(TEXT("Brass guide with a turn"), InstallDoorGuide(*Guide, Path, 50));
    Guide->RegisterComponent();
    TestTrue(TEXT("Rebinding has one shadowless, cosmetic section"), InstallDoorGuide(*Guide, Path, 50)
        && Guide->GetNumSections() == 1 && !Guide->CastShadow
        && Guide->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Guide->CanEverAffectNavigation());
    Door->RestoreOpenState(false);
    Door->InstallCapriciousDoorFace(TEXT("Test.Brow"));
    Door->InstallCapriciousDoorFace(TEXT("Test.Brow"));
    const auto Brows = Door->GetComponentsByTag(UProceduralMeshComponent::StaticClass(), TEXT("CapriciousDoorBrow"));
    if (!TestEqual(TEXT("One movable brow per side"), Brows.Num(), 2)) { return false; }
    for (int32 Cycle = 0; Cycle < 2; ++Cycle)
    {
        Door->SetCapriciousBrowRaised(true);
        Door->Tick(.09f);
        Door->SetCapriciousBrowRaised(true);
        for (auto* Entry : Brows)
        {
            const auto* Brow = CastChecked<UProceduralMeshComponent>(Entry);
            TestTrue(TEXT("Half lift on each face"), FMath::IsNearlyEqual(Brow->GetRelativeLocation().Z, 8., .01));
            TestTrue(TEXT("Movable trim is cosmetic"), Brow->GetCollisionEnabled() == ECollisionEnabled::NoCollision
                && !Brow->CanEverAffectNavigation() && Brow->GetNumSections() == 1);
        }
        Door->Tick(.2f);
        TestFalse(TEXT("Holding a raised brow costs no tick"), Door->IsActorTickEnabled());
        Door->SetCapriciousBrowRaised(false);
        Door->Tick(.2f);
        TestTrue(TEXT("Brow returns to rest"), CastChecked<USceneComponent>(Brows[0])->GetRelativeLocation().IsNearlyZero());
    }
    Door->SetCapriciousBrowRaised(true);
    Door->Tick(.1f);
    Door->SetFaceHiddenByCamera(true);
    Door->SetOpen(true);
    Door->Tick(.175f);
    for (auto* Entry : Brows)
    {
        const auto* Brow = CastChecked<USceneComponent>(Entry);
        TestTrue(TEXT("Hidden brow rides the leaf"), Brow->bHiddenInGame
            && FMath::IsNearlyEqual(FMath::Abs(Brow->GetComponentLocation().Y), 130.5, .01));
    }
    Door->Tick(.2f);
    Door->SetFaceHiddenByCamera(false);
    for (auto* Entry : Brows)
    {
        const auto* Brow = CastChecked<USceneComponent>(Entry);
        TestTrue(TEXT("Parked brow stays hidden"), !Brow->bHiddenInGame && !Brow->IsVisible());
    }
    Door->RestoreOpenState(false);
    TestTrue(TEXT("Closed restore starts at rest"), CastChecked<USceneComponent>(Brows[0])->IsVisible()
        && CastChecked<USceneComponent>(Brows[0])->GetRelativeLocation().IsNearlyZero());

    Point->bMarkedVase = true;
    Point->SetActorLocationAndRotation(FVector(325, 210, 90), FRotator(0, 90, 0));
    Point->InstallPuzzleArt(FGuid(50, 1, 2, 3));
    Point->InstallPuzzleArt(FGuid(50, 1, 2, 3));
    const auto FindPart = [&](FName Tag)
    {
        const auto Parts = Point->GetComponentsByTag(UProceduralMeshComponent::StaticClass(), Tag);
        return Parts.Num() == 1 ? Cast<UProceduralMeshComponent>(Parts[0]) : nullptr;
    };
    auto* Intact = FindPart(TEXT("PuzzleVaseIntact"));
    auto* Shards = FindPart(TEXT("PuzzleVaseBroken"));
    auto* Symbol = FindPart(TEXT("PuzzleVaseMark"));
    if (!TestTrue(TEXT("Repeated binding retains one kit"), Intact && Shards && Symbol)) { return false; }
    Point->ApplyPuzzleVisual(false);
    const FTransform Standing = Intact->GetComponentTransform();
    TestTrue(TEXT("Mark floats above the intact pot without a shadow"), Symbol->IsVisible() && !Symbol->CastShadow
        && Symbol->Bounds.GetBox().Min.Z > Intact->Bounds.GetBox().Max.Z
        && Symbol->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Symbol->CanEverAffectNavigation());
    for (bool bInterrupted : {true, false})
    {
        Point->ApplyPuzzleVisual(true);
        TestTrue(TEXT("Instant solved restore"), !Intact->IsVisible() && !Symbol->IsVisible()
            && Shards->IsVisible() && !Point->IsActorTickEnabled());
        Point->PlayVaseTip();
        Point->Tick(.16f);
        const FVector FootEdge(18, 0, 0);
        TestTrue(TEXT("Tilt around a stable foot edge on a rotated anchor"),
            Intact->IsVisible() && !Shards->IsVisible() && !Symbol->IsVisible()
            && Intact->GetUpVector().X > .2
            && Intact->GetComponentTransform().TransformPosition(FootEdge).Equals(Standing.TransformPosition(FootEdge), .01));
        if (bInterrupted) { Point->ApplyPuzzleVisual(false); }
        Point->Tick(.5f);
        TestTrue(TEXT("Settle or interrupt without late work"), !Point->IsActorTickEnabled()
            && Intact->GetComponentTransform().Equals(Standing, .01)
            && Intact->IsVisible() == bInterrupted && Symbol->IsVisible() == bInterrupted
            && Shards->IsVisible() != bInterrupted);
    }
    return true;
}
#endif
