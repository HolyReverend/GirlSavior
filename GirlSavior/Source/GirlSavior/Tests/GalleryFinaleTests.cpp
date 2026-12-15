#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Expeditions/Puzzles/Presentation/GalleryFinale.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGalleryFinaleTest, "GirlSavior.Expeditions.MagicShootingGallery.Finale",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGalleryFinaleTest::RunTest(const FString&)
{
    using namespace GirlSavior::Gallery;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Finale world"),World)) { return false; }
    auto* Owner = World->SpawnActor<AActor>();
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    Owner->SetActorLocationAndRotation(FVector(300,600,0),BoardRotation);
    FGalleryFinale Effect;
    for (int32 Tier=1; Tier<=3; ++Tier)
    {
        TArray<FVector> Previous;
        for (int32 Pass=0; Pass<3; ++Pass)
        {
            const double Start = FPlatformTime::Seconds();
            if (!TestTrue(TEXT("Mount finale"),Effect.Install(*Owner,Tier,Pass==2 ? 19 : 23))) { break; }
            const double Milliseconds = (FPlatformTime::Seconds()-Start)*1000.;
            TestFalse(TEXT("Reject invalid replacement"),Effect.Install(*Owner,4,0));
            TInlineComponentArray<UProceduralMeshComponent*> Components(Owner);
            if (!TestEqual(TEXT("One component per effect"),Components.Num(),2)) { break; }
            int32 SparkCount = 0;
            for (auto* Part : Components)
            {
                auto* MID = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
                if (!TestTrue(TEXT("Retained MID on saved instance"),MID && Cast<UMaterialInstanceConstant>(MID->Parent)))
                {
                    continue;
                }
                const bool bSparks = MID->Parent->GetName()==TEXT("MI_GallerySparks");
                SparkCount += bSparks ? 1 : 0;
                TestTrue(TEXT("Expected finish"),bSparks || MID->Parent->GetName()==TEXT("MI_GallerySmoke"));
                const auto* Section = Part->GetProcMeshSection(0);
                if (!TestTrue(TEXT("Registered local cosmetic section"),Section && Part->IsRegistered()
                    && Part->GetNumSections()==1 && Part->GetAttachParent()==Root && !Part->IsVisible()
                    && Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Section->bEnableCollision
                    && !Part->CanEverAffectNavigation())) { continue; }
                const auto& Box = Section->SectionLocalBox;
                TestTrue(TEXT("Bounded shoulders"),Box.IsValid && Box.Max.Z<500 && Box.Min.Z>200
                    && Box.Min.Y>-550 && Box.Max.Y<550 && Box.Min.X>=230 && Box.Max.X<=275);
                const auto& Indices = Section->ProcIndexBuffer;
                const auto& Vertices = Section->ProcVertexBuffer;
                TestEqual(TEXT("Fixed triangle budget"),Indices.Num()/3,bSparks ? 496 : 4);
                for (int32 I=0; I<Indices.Num(); I+=3)
                {
                    const FVector A = Vertices[Indices[I]].Position;
                    const FVector B = Vertices[Indices[I+1]].Position;
                    const FVector C = Vertices[Indices[I+2]].Position;
                    if (!TestTrue(TEXT("Nonzero outward triangle clear of dial"),
                        ((C-A)^(B-A)).X<0 && FMath::Abs(A.Y)>90 && A.Y*B.Y>0 && A.Y*C.Y>0)) { break; }
                }
                if (bSparks)
                {
                    TArray<FVector> Current;
                    for (const auto& Vertex : Vertices) { Current.Add(Vertex.Position); }
                    if (Pass>0) { TestEqual(TEXT("Seed controls trajectories"),Current==Previous,Pass==1); }
                    Previous = MoveTemp(Current);
                }
                if (Pass==1)
                {
                    AddInfo(FString::Printf(TEXT("Tier %d mount %.3f ms, %s %d triangles, bounds %s"),
                        Tier,Milliseconds,*MID->Parent->GetName(),Indices.Num()/3,*Box.ToString()));
                }
                FView View;
                View.Tier = Tier;
                View.Phase = bSparks ? EPhase::Solved : EPhase::Timeout;
                Effect.Apply(View);
                TestFalse(TEXT("Pending close"),Part->IsVisible());
                View.FinaleAge = .81;
                Effect.Apply(View);
                TestTrue(TEXT("Visible with game age"),Part->IsVisible()
                    && FMath::IsNearlyEqual(MID->K2_GetScalarParameterValue(TEXT("Age")),.81f));
                View.Phase = bSparks ? EPhase::Timeout : EPhase::Solved;
                Effect.Apply(View);
                TestFalse(TEXT("Other outcome"),Part->IsVisible());
                View.Phase = EPhase::Countdown;
                Effect.Apply(View);
                TestFalse(TEXT("Retry"),Part->IsVisible());
                View.Phase = bSparks ? EPhase::Solved : EPhase::Timeout;
                for (double Age : {FinaleSeconds,100.})
                {
                    View.FinaleAge = Age;
                    Effect.Apply(View);
                    TestFalse(TEXT("End and restore"),Part->IsVisible());
                }
                TestTrue(TEXT("Reused buffers and MID"),Section==Part->GetProcMeshSection(0)
                    && Part->GetMaterial(0)==MID);
            }
            TestEqual(TEXT("One fan assembly"),SparkCount,1);
        }
    }
    World->DestroyWorld(false);
    return true;
}
#endif
