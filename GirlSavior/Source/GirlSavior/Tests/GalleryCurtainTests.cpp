#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Expeditions/Puzzles/Presentation/GalleryCurtain.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGalleryCurtainTest, "GirlSavior.Expeditions.MagicShootingGallery.Curtain",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGalleryCurtainTest::RunTest(const FString&)
{
    using namespace GirlSavior::Gallery;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Curtain test world"),World)) { return false; }
    auto* Owner=World->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    Owner->SetActorLocationAndRotation(FVector(300,600,0),BoardRotation);
    FGalleryCurtain Curtain;
    for (int32 Tier=1; Tier<=3; ++Tier)
    {
        if (!TestTrue(TEXT("Mount and replace panels"),Curtain.Install(*Owner,Tier,87)
            && Curtain.Install(*Owner,Tier,234))) { break; }
        TestFalse(TEXT("Reject invalid tier"),Curtain.Install(*Owner,0,234));
        TInlineComponentArray<UProceduralMeshComponent*> Components(Owner);
        if (!TestEqual(TEXT("One component after reinstall"),Components.Num(),1)) { break; }
        auto* Panels=Components[0];
        TestTrue(TEXT("Visual only, parent relative"),Panels->IsRegistered() && !Panels->CanEverAffectNavigation()
            && Panels->GetCollisionEnabled()==ECollisionEnabled::NoCollision
            && Panels->GetComponentTransform().Equals(Owner->GetActorTransform()));
        if (!TestTrue(TEXT("Velvet and trim instances"),Panels->GetNumSections()==2
            && Cast<UMaterialInstanceConstant>(Panels->GetMaterial(0))
            && Panels->GetMaterial(0)->GetName()==TEXT("MI_GalleryVelvet")
            && Panels->GetMaterial(1)==GirlSavior::PuzzleArt::MusicalSurfaceMaterial())) { break; }
        const auto* Cloth=Panels->GetProcMeshSection(0);
        const auto* Trim=Panels->GetProcMeshSection(1);
        const auto Closed=Cloth->ProcVertexBuffer;
        const auto Topology=Cloth->ProcIndexBuffer;
        const int32 Half=Closed.Num()/2;
        if (!TestTrue(TEXT("Two overlapping panels"),Half>0 && Closed[0].Position.Y>0.
            && Closed[Half].Position.Y<0. && Closed[0].Position.X<Closed[Half].Position.X)) { break; }
        FView View;
        View.Tier=Tier;
        const double Start=FPlatformTime::Seconds();
        for (int32 Step=0; Step<=20; ++Step)
        {
            View.CurtainOpen=Step/20.;
            Curtain.Apply(View);
            const auto& Vertices=Cloth->ProcVertexBuffer;
            if (!TestTrue(TEXT("Fixed topology"),Vertices.Num()==Closed.Num() && Cloth->ProcIndexBuffer==Topology)) { break; }
            bool bValid=true;
            double Upper=0.,Lower=0.;
            for (int32 I=0; I<Vertices.Num(); ++I)
            {
                const auto& Vertex=Vertices[I];
                const FVector P=Vertex.Position;
                bValid &= !P.ContainsNaN() && Vertex.Normal.IsNormalized() && Vertex.UV0==Closed[I].UV0
                    && P.Z>=25. && P.Z<=216.;
                if (Vertex.UV0.Y==1. && (Step==0 || Step==20))
                {
                    bValid &= P.Z<27. && P.X>146.5 && P.X<161.;
                }
                if (Step==20 && P.Z>=48. && P.Z<=145.)
                {
                    bValid &= FMath::Abs(P.Y)>(Tier==1 ? 248. : 302.);
                }
                if (Vertex.UV0.X==0. && Vertex.UV0.Y==0.) { Upper=FMath::Abs(P.Y); }
                if (Vertex.UV0.X==0. && Vertex.UV0.Y==1.) { Lower=FMath::Abs(P.Y); }
            }
            TestTrue(TEXT("Finite pleats, stable UVs, clear outer discs"),bValid);
            if (Step==10) { TestTrue(TEXT("Upper seam leads hem"),Upper>Lower); }
        }
        AddInfo(FString::Printf(TEXT("Tier %d, %d velvet and %d trim triangles, 20 updates %.3f ms incl. assertions"),
            Tier,Topology.Num()/3,Trim->ProcIndexBuffer.Num()/3,(FPlatformTime::Seconds()-Start)*1000.));
        View.CurtainOpen=0.;
        Curtain.Apply(View);
        bool bRepeatable=true;
        for (int32 I=0; I<Closed.Num(); ++I)
        {
            bRepeatable &= Closed[I].Position==Cloth->ProcVertexBuffer[I].Position;
        }
        TestTrue(TEXT("Exact closure after travel"),bRepeatable);
    }
    World->DestroyWorld(false);
    return true;
}
#endif
