#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Traps/GirlSaviorSlimeVisuals.h"
#include "Expeditions/Traps/GirlSaviorStickySlime.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSlimeVisualTest,"GirlSavior.Expeditions.Traps.StickySlimeVisuals",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSlimeVisualTest::RunTest(const FString& Parameters)
{
    using GirlSavior::SlimeArt::FLiquidSurface;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Visual world"),World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AActor* Owner=World->SpawnActor<AGirlSaviorStickySlime>();
    auto* Art=Owner ? Owner->FindComponentByClass<UGirlSaviorSlimeVisuals>() : nullptr;
    auto* Character=World->SpawnActor<ACharacter>();
    if (!TestNotNull(TEXT("Native visuals"),Art) || !TestNotNull(TEXT("Contact pawn"),Character)) { return false; }
    const auto CountVisible=[&]()
    {
        int32 Visible=0;
        for (auto* Part : TInlineComponentArray<UProceduralMeshComponent*>(Owner))
        {
            if (Part->IsVisible()) { ++Visible; }
        }
        return Visible;
    };
    TArray<FVector> Previous;
    for (int32 Tier=1; Tier<=3; ++Tier)
    {
        const auto Geometry=FGirlSaviorSlimeGeometry::Make(Tier);
        for (int32 Pass=0; Pass<3; ++Pass)
        {
            const bool bTrial=Tier<3;
            if (!TestTrue(TEXT("Recipe installation"),Art->Build(Geometry,Pass==2 ? 99 : 41,bTrial))) { return false; }
            TInlineComponentArray<UProceduralMeshComponent*> Parts(Owner);
            TestEqual(TEXT("No duplicate parts after rebuild"),Parts.Num(),(bTrial ? 20 : 15)+(Tier>1 ? 2 : 0));
            int32 Total=0;
            bool bFoundContour=false;
            for (auto* Part : Parts)
            {
                auto* Finish=Cast<UMaterialInstanceConstant>(Part->GetMaterial(0));
                TestTrue(TEXT("Editable instance on each slot"),Finish && Finish->GetFName()==FName(TEXT("MI_StickySlime")));
                TestTrue(TEXT("Cosmetic mesh"),Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    !Part->CanEverAffectNavigation() && Part->GetNumSections()==1);
                const auto* Section=Part->GetProcMeshSection(0);
                if (!TestNotNull(TEXT("Generated section"),Section)) { return false; }
                Total+=Section->ProcIndexBuffer.Num()/3;
                const auto& Vertices=Section->ProcVertexBuffer;
                if (Vertices.Num()!=FLiquidSurface::RimStart+96 || !FVector2D(Vertices[FLiquidSurface::RimStart].Position).Equals(Geometry.Boundary[0],.001)) { continue; }
                bFoundContour=true;
                TArray<FVector> Current;
                for (const auto& Vertex : Vertices) { Current.Add(Vertex.Position); }
                if (Pass>0) { TestEqual(TEXT("Cosmetic repeat and variation"),Current==Previous,Pass==1); }
                Previous=MoveTemp(Current);
                bool bRim=true;
                for (int32 I=0; I<96; ++I)
                {
                    bRim &= FVector2D(Vertices[FLiquidSurface::RimStart+I].Position).Equals(Geometry.Boundary[I],.001);
                }
                TestTrue(TEXT("Exact movement lip"),bRim);
                bool bOutward=true;
                for (int32 I=0; I<Section->ProcIndexBuffer.Num(); I+=3)
                {
                    const auto& A=Vertices[Section->ProcIndexBuffer[I]];
                    const auto& B=Vertices[Section->ProcIndexBuffer[I+1]];
                    const auto& C=Vertices[Section->ProcIndexBuffer[I+2]];
                    const FVector N=(C.Position-A.Position)^(B.Position-A.Position);
                    bOutward &= N.Z>0 && (N|(A.Normal+B.Normal+C.Normal))>0;
                }
                TestTrue(TEXT("Wet triangles face upward"),bOutward);
            }
            TestTrue(TEXT("Lip found and geometry within budget"),bFoundContour && Total<30000);
            if (Pass==0)
            {
                auto& Liquid=Art->Liquid;
                const auto Topology=Liquid.Body.Indices;
                const auto DomeTopology=Liquid.Foam.Indices;
                const auto Rim=Liquid.Body.Positions[FLiquidSurface::RimStart];
                TestTrue(TEXT("Raised meniscus"),Liquid.Body.Positions[FLiquidSurface::RimStart-192].Z>18.);
                const double StartZ=Liquid.Body.Positions[0].Z;
                int32 Pops=0;
                const FDelegateHandle Handle=Art->OnBubbleBurst.AddLambda([&](FVector Point)
                {
                    TestTrue(TEXT("Burst on wet side"),Geometry.Contains(FVector2D(Point)));
                    ++Pops;
                });
                Liquid.Bubbles[0].Age=Liquid.Bubbles[0].Period*.74f-.02f;
                const double BeforePop=Liquid.Foam.Positions[0].Z;
                Art->SetFootContact(Character,FVector::ZeroVector,true,false);
                Art->TickComponent(.18f,LEVELTICK_All,nullptr);
                TestTrue(TEXT("Pressure drives wet highlight"),Art->HasSurfacePressure(Character) &&
                    Liquid.SurfaceColors[0].A==227 && Liquid.SurfaceColors[FLiquidSurface::RimStart].A==204);
                TestTrue(TEXT("Contact depresses surface"),Liquid.Body.Positions[0].Z<StartZ-4.);
                TestTrue(TEXT("Burst retires dome and cues sound"),Pops>0 && Liquid.Foam.Positions[0].Z<BeforePop-5.);
                Art->OnBubbleBurst.Remove(Handle);
                Art->SetFootContact(Character,FVector::ZeroVector,false,false);
                TArray<FVector,TInlineAllocator<FLiquidSurface::BubbleCount>> Bursts;
                Liquid.Advance(.12f,Bursts);
                TestTrue(TEXT("Wake outlasts sign"),Liquid.Feet[0].Weight>0.f && !Art->HasSurfacePressure(Character));
                Liquid.Advance(.95f,Bursts);
                TestTrue(TEXT("Surface recovers"),Liquid.Feet[0].Weight==0 && Liquid.SurfaceColors[0].A==204 &&
                    Liquid.Body.Positions[0].Z>StartZ-3.1);
                TestTrue(TEXT("Fixed contour and topology"),Rim==Liquid.Body.Positions[FLiquidSurface::RimStart] &&
                    Topology==Liquid.Body.Indices && DomeTopology==Liquid.Foam.Indices);
                TestTrue(TEXT("Finite updated surfaces"),Liquid.Body.IsValid() && Liquid.Foam.IsValid());
            }
            const int32 Ready=CountVisible();
            if (Tier>1)
            {
                const FVector Hero=FVector(Geometry.ColumnCenter,90)-FVector(130,40,0);
                const FVector Behind=Hero+FVector(1100,0,840);
                const FVector Clear=Hero-FVector(1100,0,-840);
                Art->UpdateColumnView(Behind,Hero,.05f);
                TestTrue(TEXT("Column eases into base"),Art->ColumnRetraction>0 && Art->ColumnRetraction<1);
                Art->UpdateColumnView(Behind,Hero,.11f);
                TestEqual(TEXT("Only upper courses yield"),CountVisible(),Ready-1);
                Art->UpdateColumnView(Behind,Hero,.2f);
                TestEqual(TEXT("Retracted bounds stay stable"),CountVisible(),Ready-1);
                Art->UpdateColumnView(Clear,Hero,.3f);
                TestEqual(TEXT("Column restores after passing"),CountVisible(),Ready);
                TestEqual(TEXT("Column returns to exact height"),Art->ColumnRetraction,0.f);
            }
            Art->SetFootContact(Character,FVector::ZeroVector,true,false);
            TestEqual(TEXT("Speed sign and filaments"),CountVisible(),Ready+2);
            Art->SetFootContact(Character,FVector::ZeroVector,false,true);
            TestEqual(TEXT("Immediate sign release"),CountVisible(),Ready+1);
            Art->TickComponent(.25f,LEVELTICK_All,nullptr);
            TestEqual(TEXT("Peel settles"),CountVisible(),Ready);
            if (bTrial)
            {
                Art->SetTrialStage(1,false);
                Art->CueCorrection({105,0,0});
                TestEqual(TEXT("Fill and correction"),CountVisible(),Ready+2);
                Art->TickComponent(1.f,LEVELTICK_All,nullptr);
                TestEqual(TEXT("Next marker remains"),CountVisible(),Ready+1);
                Art->SetTrialStage(4,true);
                TestEqual(TEXT("Silent claimed state"),CountVisible(),Ready+2);
            }
            TestFalse(TEXT("Invalid rebuild rejected"),Art->Build({},0,false));
            TestEqual(TEXT("Fallback retained"),CountVisible(),Ready+(bTrial ? 2 : 0));
        }
    }
    return true;
}
#endif
