#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampPlatform.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampPlatformTest, "GirlSavior.Camp.Platform.Regenerate",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampPlatformTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Camp test world"), World)) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Platform = World->SpawnActor<AGirlSaviorCampPlatform>();
    if (!TestNotNull(TEXT("Camp platform"),Platform)) { return false; }

    TMap<FName,TArray<FVector>> Positions;
    for (int32 Pass=0; Pass<3; ++Pass)
    {
        if (Pass) { Platform->OnConstruction(Platform->GetActorTransform()); }
        TInlineComponentArray<UProceduralMeshComponent*> Parts(Platform);
        TestEqual(TEXT("One deck, courtyard and hall batch"), Parts.Num(), 3);
        int32 Triangles = 0;
        for (auto* Part : Parts)
        {
            TestTrue(TEXT("Map retains all collision and navigation"),Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision
                && !Part->CanEverAffectNavigation() && !Part->GetGenerateOverlapEvents());
            TestTrue(TEXT("No local offset"),Part->GetRelativeTransform().Equals(FTransform::Identity));
            const bool bDeck = Part->GetFName()==TEXT("Deck");
            TestEqual(TEXT("One base and independently cut away wall crowns"),Part->GetNumSections(),
                bDeck ? 1 : (Part->GetFName()==TEXT("Ruins") ? 3 : 9));
            TArray<FVector> Current;
            for (int32 Index=0; Index<Part->GetNumSections(); ++Index)
            {
                const auto* Section = Part->GetProcMeshSection(Index);
                if (!TestNotNull(TEXT("Generated section"),Section)) { return false; }
                TestTrue(TEXT("Visual geometry only"),!Section->bEnableCollision && !Section->ProcIndexBuffer.IsEmpty());
                const auto* Material = Part->GetMaterial(Index);
                const bool bCrown = Index>0 && Index<=(Part->GetFName()==TEXT("Ruins") ? 2 : 4);
                TestTrue(TEXT("Surface binding"),Material && Material->GetName()==
                    (bDeck ? TEXT("MI_AbyssFloor") : bCrown ? TEXT("M_CampMasonry") : TEXT("M_AbyssPuzzleSurface")));
                Triangles += Section->ProcIndexBuffer.Num()/3;
                for (const auto& Vertex : Section->ProcVertexBuffer)
                {
                    Current.Add(Vertex.Position);
                }
            }
            if (bDeck)
            {
                TestTrue(TEXT("Deck coincides with solid walking plane"), Current.Num()==18 &&
                    !Current.ContainsByPredicate([](const FVector& P){ return P.Z!=0; }));
                TestTrue(TEXT("Floor seed transported in two words"),Part->GetCustomPrimitiveData().Data.Num()>=7);
            }
            if (!Pass) { Positions.Add(Part->GetFName(),MoveTemp(Current)); }
            else
            {
                const auto* Original = Positions.Find(Part->GetFName());
                TestTrue(TEXT("Stable component and geometry"),Original && Current==*Original);
            }
        }
        TestTrue(TEXT("Camp node triangle ceiling"),Triangles<=12000);
        if (!Pass) { AddInfo(FString::Printf(TEXT("Camp platform triangles: %d"),Triangles)); }
    }
    TInlineComponentArray<UProceduralMeshComponent*> Parts(Platform);
    for (auto* Part : Parts)
    {
        if (Part->GetFName()!=TEXT("Halls") || Part->GetNumSections()!=9) continue;
        Platform->SetSelectedThreshold({900,2100,140});
        for (int32 I=5; I<=8; ++I)
            TestEqual(TEXT("Only the selected gate uses moving leaves"),Part->IsMeshSectionVisible(I),I!=7);
        Platform->SetSelectedThreshold({3000,0,0});
        TestTrue(TEXT("Prior gate becomes closed on reselection"),Part->IsMeshSectionVisible(7));
        TestFalse(TEXT("New gate delegates to passage"),Part->IsMeshSectionVisible(5));
        const int32 WeaponIndices=Part->GetProcMeshSection(3)->ProcIndexBuffer.Num();
        Platform->UpdateCutaway({855,2100,90},1.f);
        TestEqual(TEXT("Closed gate retains its frame"),Platform->CrownFade[4],0.f);
        Platform->UpdateCutaway({920,2100,90},.5f);
        TestEqual(TEXT("Halfway through foreground cut"),Platform->CrownFade[4],.5f);
        Platform->UpdateCutaway({980,2100,90},.5f);
        TestEqual(TEXT("Cutaway at shared weapon threshold"),Platform->CrownFade[4],1.f);
        const auto* CutMaterial = Part->GetMaterial(3);
        Platform->SetResourceGatheringMarker(true);
        TestTrue(TEXT("Marker update preserves cutaway"),Part->GetMaterial(3)==CutMaterial);
        TestTrue(TEXT("Crate replaces gun"),WeaponIndices!=Part->GetProcMeshSection(3)->ProcIndexBuffer.Num());
        Platform->UpdateCutaway({0,2100,90},.25f);
        TestEqual(TEXT("Wall restores gradually"),Platform->CrownFade[4],.75f);
        Platform->UpdateCutaway({0,2100,90},1.f);
        TestEqual(TEXT("Wall fully restored"),Platform->CrownFade[4],0.f);
        TestTrue(TEXT("Arch restored inside room"),Part->IsMeshSectionVisible(3));
        Platform->SetResourceGatheringMarker(false);
        TestEqual(TEXT("Weapon marker restored"),Part->GetProcMeshSection(3)->ProcIndexBuffer.Num(),WeaponIndices);
    }
    return true;
}
#endif
