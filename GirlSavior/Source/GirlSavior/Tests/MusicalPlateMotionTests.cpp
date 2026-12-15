#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlate.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorMusicalPlateMotionTest,
    "GirlSavior.Expeditions.Puzzles.Runtime.MusicalPlates.PlateMotion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorMusicalPlateMotionTest::RunTest(const FString&)
{
    using EVisual = EGirlSaviorMusicalPlateVisual;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Transient plate world"), World))
    {
        return false;
    }
    auto* Plate = World->SpawnActor<AGirlSaviorMusicalPlate>(FVector(100, 40, 90), FRotator(0, 90, 0));
    if (!TestNotNull(TEXT("Plate actor"), Plate))
    {
        World->DestroyWorld(false);
        return false;
    }

    auto* Glyph = Cast<UInstancedStaticMeshComponent>(Plate->GetDefaultSubobjectByName(TEXT("PlateGlyph")));
    auto* Light = Plate->FindComponentByClass<UPointLightComponent>();
    if (!TestNotNull(TEXT("Glyph strokes"), Glyph) || !TestNotNull(TEXT("Local spill"), Light))
    {
        World->DestroyWorld(false);
        return false;
    }

    const FGuid RunId(12, 4, 9, 7);
    using namespace GirlSavior::PuzzleArt;
    Plate->ConfigurePlateArt(1, RunId);
    TInlineComponentArray<UMeshComponent*> Pieces(Plate);
    TestEqual(TEXT("Six cue meshes and two surfaces"), Pieces.Num(), 8);
    for (UMeshComponent* Piece : Pieces)
    {
        Piece->SetMaterial(0, Cast<UProceduralMeshComponent>(Piece) ? MusicalCueMaterial() : MusicalSurfaceMaterial());
    }
    Plate->ConfigurePlateArt(1, RunId);
    for (UMeshComponent* Piece : Pieces)
    {
        TestEqual(TEXT("One material per plate piece"), Piece->GetNumMaterials(), 1);
        TestFalse(TEXT("Cosmetic mesh cannot affect navigation"), Piece->CanEverAffectNavigation());
        if (Cast<UProceduralMeshComponent>(Piece))
        {
            TestTrue(TEXT("Reconciled stone surface"), Piece->GetMaterial(0) == MusicalSurfaceMaterial()
                && IsValid(Cast<UMaterialInstance>(Piece->GetMaterial(0))));
        }
        else
        {
            const auto* Cue = Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0));
            TestTrue(TEXT("Reconciled cue including fallback"), Cue && Cue->Parent == MusicalCueMaterial()
                && IsValid(Cast<UMaterialInstance>(MusicalCueMaterial())));
        }
    }

    auto* GlyphMaterial = Cast<UMaterialInstanceDynamic>(Glyph->GetMaterial(0));
    if (!TestNotNull(TEXT("Glyph material"), GlyphMaterial))
    {
        World->DestroyWorld(false);
        return false;
    }
    constexpr int32 StrokeCounts[] = {16, 3, 4, 10};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(StrokeCounts); ++Index)
    {
        Plate->Symbol = static_cast<EGirlSaviorMusicalPlateSymbol>(Index);
        Plate->ConfigurePlateArt(Index % 3 + 1, RunId);
        Plate->ConfigurePlateArt(Index % 3 + 1, RunId);
        TestEqual(TEXT("Repeated setup keeps one glyph"), Glyph->GetInstanceCount(), StrokeCounts[Index]);
        TestFalse(TEXT("Cosmetic motion cannot block feet"), Plate->GetActorEnableCollision());
        for (const EVisual Active : {EVisual::Showing, EVisual::Correct})
        {
            Plate->SetPlateVisual(Active);
            Plate->Tick(.125f);
            TestEqual(TEXT("Half lift"), Plate->GetPlateLiftCm(), 3.);
            Plate->SetPlateVisual(Active);
            Plate->Tick(.125f);
            TestEqual(TEXT("Full lift after repeated state"), Plate->GetPlateLiftCm(), 6.);
            TestEqual(TEXT("Gold at peak"), Plate->GetGoldStrength(), 1.f);
            TestTrue(TEXT("Spill at peak"), Light->IsVisible() && Light->Intensity > 0.f);
            TestFalse(TEXT("No steady motion tick"), Plate->IsActorTickEnabled());
            TestEqual(TEXT("No extra mark"), Glyph->GetInstanceCount(), StrokeCounts[Index]);
            Plate->SetPlateVisual(EVisual::Idle);
            Plate->Tick(.125f);
            TestEqual(TEXT("Half return"), Plate->GetPlateLiftCm(), 3.);
            Plate->SetPlateVisual(EVisual::Idle, true);
            TestEqual(TEXT("Instant same-state reset"), Plate->GetPlateLiftCm(), 0.);
            TestFalse(TEXT("Silent reset stops updates"), Plate->IsActorTickEnabled());
        }
        Plate->SetPlateVisual(EVisual::Correct, true);
        Plate->SetPlateVisual(EVisual::Correct);
        TestFalse(TEXT("Held correct note stays settled"), Plate->IsActorTickEnabled());
        Plate->SetPlateVisual(EVisual::Solved);
        TestEqual(TEXT("No jump from gold"), Plate->GetGoldStrength(), 1.f);
        Plate->Tick(.125f);
        TestEqual(TEXT("Gold halfway out"), Plate->GetGoldStrength(), .5f);
        TestEqual(TEXT("Jade halfway in"), Plate->GetSolvedStrength(), .5f);
        TestEqual(TEXT("No second lift"), Plate->GetPlateLiftCm(), 6.);
        Plate->SetPlateVisual(EVisual::Solved);
        Plate->Tick(.125f);
        TestEqual(TEXT("Green settled"), Plate->GetSolvedStrength(), 1.f);
        TestEqual(TEXT("Gold replaced"), Plate->GetGoldStrength(), 0.f);
        const FLinearColor Jade = GlyphMaterial->K2_GetVectorParameterValue(TEXT("Tint"));
        TestTrue(TEXT("Actual glyph tint is jade"), Jade.G > Jade.B && Jade.B > Jade.R && Jade.G > 1.f);
        TestTrue(TEXT("Same MID through reconfiguration and solution"), Glyph->GetMaterial(0) == GlyphMaterial);
        Plate->SetPlateVisual(EVisual::Solved);
        TestFalse(TEXT("Settled solution stays asleep"), Plate->IsActorTickEnabled());
        TestFalse(TEXT("Solved spill disabled"), Light->IsVisible() || Light->Intensity > 0.f);
        Plate->SetPlateVisual(EVisual::Idle);
        Plate->Tick(.125f);
        TestEqual(TEXT("Half lowered jade"), Plate->GetSolvedStrength(), .5f);
        Plate->SetPlateVisual(EVisual::Solved);
        Plate->Tick(.125f);
        TestEqual(TEXT("Interrupted return resumes from current height"), Plate->GetPlateLiftCm(), 4.5);
        TestEqual(TEXT("Interrupted jade transition"), Plate->GetSolvedStrength(), .75f);
        TestEqual(TEXT("No stray gold"), Plate->GetGoldStrength(), 0.f);
        Plate->SetPlateVisual(EVisual::Solved, true);
        TestEqual(TEXT("Instant same-state solve"), Plate->GetSolvedStrength(), 1.f);
        TestFalse(TEXT("Instant solve stops tick"), Plate->IsActorTickEnabled());
        Plate->SetPlateVisual(EVisual::Idle, true);
        Plate->SetPlateVisual(EVisual::Solved);
        Plate->Tick(.125f);
        TestEqual(TEXT("Half lift directly from idle"), Plate->GetPlateLiftCm(), 3.);
        TestFalse(TEXT("No gold spill while lifting jade"), Light->IsVisible());
        Plate->SetPlateVisual(EVisual::Correct, true);
        Plate->SetPlateVisual(EVisual::Wrong);
        TestEqual(TEXT("Error starts at the current tint"), Plate->GetErrorStrength(), 0.f);
        TestEqual(TEXT("Glyph preserved on error"), Glyph->GetInstanceCount(), StrokeCounts[Index]);
        Plate->Tick(.125f);
        TestEqual(TEXT("Red rises smoothly"), Plate->GetErrorStrength(), .5f);
        Plate->Tick(.125f);
        TestEqual(TEXT("Red at peak"), Plate->GetErrorStrength(), 1.f);
        TestEqual(TEXT("Rest before red ends"), Plate->GetPlateLiftCm(), 0.);
        Plate->Tick(.125f);
        TestEqual(TEXT("The pulse releases smoothly"), Plate->GetErrorStrength(), .5f);
        Plate->Tick(.125f);
        TestEqual(TEXT("No red after half a second"), Plate->GetErrorStrength(), 0.f);
        TestFalse(TEXT("Spill off at the start of the pause"), Light->IsVisible());
        const FLinearColor DimTint = GlyphMaterial->K2_GetVectorParameterValue(TEXT("Tint"));
        TestTrue(TEXT("Dark pause starts with a dim glyph"), DimTint.R < .2f);
        Plate->Tick(.375f);
        TestFalse(TEXT("No red during the wait"), Light->IsVisible());
        Plate->Tick(.875f);
        TestFalse(TEXT("Dark pause before ordinary glyphs return"), Light->IsVisible());
        TestTrue(TEXT("Dim until the final quarter second"),
            GlyphMaterial->K2_GetVectorParameterValue(TEXT("Tint")).Equals(DimTint));
        Plate->Tick(.125f);
        const float WakeRed = GlyphMaterial->K2_GetVectorParameterValue(TEXT("Tint")).R;
        TestTrue(TEXT("Gradual return to ivory"), WakeRed > DimTint.R && WakeRed < .9f);
        Plate->Tick(.125f);
        TestTrue(TEXT("Restored ivory after two seconds"), GlyphMaterial->K2_GetVectorParameterValue(TEXT("Tint")).R > .9f);
        TestFalse(TEXT("Recovery switches off spill"), Light->IsVisible());
        TestFalse(TEXT("Recovery stops updates"), Plate->IsActorTickEnabled());
        Plate->SetPlateVisual(EVisual::Idle);
        Plate->SetPlateVisual(EVisual::Wrong);
        Plate->Tick(.25f);
        Plate->SetPlateVisual(EVisual::Solved);
        TestEqual(TEXT("Preserve interrupted red"), Plate->GetErrorStrength(), 1.f);
        Plate->Tick(.125f);
        TestEqual(TEXT("Partial red release"), Plate->GetErrorStrength(), .5f);
        TestEqual(TEXT("Partial jade lift"), Plate->GetSolvedStrength(), .5f);
        Plate->SetPlateVisual(EVisual::Solved, true);
        TestEqual(TEXT("Silent restore cancels red"), Plate->GetErrorStrength(), 0.f);
        TestFalse(TEXT("Silent restore cancels light"), Light->IsVisible());
        Plate->SetPlateVisual(EVisual::Idle, true);
    }
    World->DestroyWorld(false);
    return true;
}

#endif
