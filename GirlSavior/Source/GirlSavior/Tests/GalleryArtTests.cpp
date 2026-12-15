#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Expeditions/Puzzles/Presentation/GalleryArt.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGalleryArtTest, "GirlSavior.Expeditions.MagicShootingGallery.Art",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGalleryArtTest::RunTest(const FString&)
{
    using namespace GirlSavior::Gallery;
    TestTrue(TEXT("Invalid tiers have no geometry"),BuildGallery(0,0).IsEmpty() && BuildGallery(4,1).IsEmpty());
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Art test world"),World)) { return false; }
    auto* Owner = World->SpawnActor<AActor>();
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    Owner->SetActorLocationAndRotation(FVector(300,600,0),BoardRotation);
    FArt Art;
    for (int32 Tier=1; Tier<=3; ++Tier)
    {
        const double Start=FPlatformTime::Seconds();
        const auto Recipe=BuildGallery(Tier,87);
        const double Milliseconds=(FPlatformTime::Seconds()-Start)*1000.;
        const auto Same=BuildGallery(Tier,87);
        const auto Different=BuildGallery(Tier,234);
        if (!TestTrue(TEXT("Stable piece count"),Recipe.Num()>0 && Recipe.Num()==Same.Num()
            && Recipe.Num()==Different.Num())) { break; }
        int32 TotalTriangles=0, Peak=0;
        for (int32 I=0; I<Recipe.Num(); ++I)
        {
            const auto& Piece=Recipe[I];
            const auto& Mesh=Piece.Mesh;
            const auto& Other=Same[I].Mesh;
            const FString Label=FString::Printf(TEXT("Tier %d part %d index %d"),Tier,int32(Piece.Part),Piece.Index);
            if (!TestTrue(Label+TEXT(" valid buffers"),Mesh.IsValid())) { continue; }
            TestTrue(Label+TEXT(" deterministic"),Mesh.Positions==Other.Positions && Mesh.Normals==Other.Normals
                && Mesh.Indices==Other.Indices && Mesh.Colors==Other.Colors && Mesh.UVs==Other.UVs);
            if (Piece.Part==EPart::Stonework)
            {
                TestTrue(TEXT("Chips and stone tones vary"),Mesh.Positions!=Different[I].Mesh.Positions
                    && Mesh.Colors!=Different[I].Mesh.Colors);
            }
            if (Tier>1 && (Piece.Part==EPart::Canopy || Piece.Part==EPart::Clock))
            {
                TestTrue(Label+TEXT(" seeded relief"),Mesh.Positions!=Different[I].Mesh.Positions);
            }
            if (Piece.Part==EPart::Disc)
            {
                TestTrue(TEXT("Scoring face protected from wear"),Mesh.Positions==Different[I].Mesh.Positions);
                for (int32 J=0; J<40; ++J)
                {
                    const FVector Radial=(Mesh.Positions[J]-FVector(6,0,42)).GetSafeNormal();
                    if (!TestTrue(TEXT("Continuous turned outer wall"),Radial.Equals(Mesh.Normals[J],1.e-5)
                        && Radial.Equals(Mesh.Normals[J+40],1.e-5))) { break; }
                }
            }
            TotalTriangles+=Mesh.Indices.Num()/3;
            Peak=FMath::Max(Peak,Mesh.Indices.Num()/3);
            for (int32 J=0; J<Mesh.Indices.Num(); J+=3)
            {
                const int32 A=Mesh.Indices[J], B=Mesh.Indices[J+1], C=Mesh.Indices[J+2];
                const FVector Normal=((Mesh.Positions[C]-Mesh.Positions[A])^(Mesh.Positions[B]-Mesh.Positions[A])).GetSafeNormal();
                if ((Normal|Mesh.Normals[A])<=0 || (Normal|Mesh.Normals[B])<=0 || (Normal|Mesh.Normals[C])<=0)
                {
                    AddError(Label+FString::Printf(TEXT(" invalid triangle %d"),J/3));
                    break;
                }
            }
        }
        AddInfo(FString::Printf(TEXT("Tier %d geometry %.3f ms, %d triangles, peak %d, %d pieces"),
            Tier,Milliseconds,TotalTriangles,Peak,Recipe.Num()));
        if (!TestTrue(TEXT("Install and replace"),Art.Install(*Owner,Tier,87) && Art.Install(*Owner,Tier,234))) { break; }
        TInlineComponentArray<UProceduralMeshComponent*> Components(Owner);
        TestEqual(TEXT("No duplicate components"),Components.Num(),Recipe.Num());
        for (auto* Component : Components)
        {
            TestTrue(TEXT("Registered single MI section without gameplay collision"),Component->IsRegistered()
                && Component->GetNumSections()==1 && Component->GetMaterial(0)==GirlSavior::PuzzleArt::MusicalSurfaceMaterial()
                && Cast<UMaterialInstanceConstant>(Component->GetMaterial(0)) && !Component->CanEverAffectNavigation()
                && Component->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        }
        FView View=FRound(Tier).View(0.);
        if (Tier==2)
        {
            double BackstopX=DBL_MAX;
            double SweptTipX=-DBL_MAX;
            FView Fold=View;
            Fold.Hit[2]=true;
            for (const auto& Piece : Recipe)
            {
                if (Piece.Part==EPart::Arches)
                {
                    for (const FVector& Point : Piece.Mesh.Positions) { BackstopX=FMath::Min(BackstopX,Point.X); }
                }
                if (Piece.Part==EPart::Disc && Piece.Index==2)
                {
                    for (int32 Step=0; Step<=30; ++Step)
                    {
                        Fold.HitAge[2]=Step*.01;
                        const FPose Disc=Pose(EPart::Disc,2,Fold);
                        const FTransform Local(Disc.Rotation,Disc.Location);
                        for (const FVector& Point : Piece.Mesh.Positions)
                        {
                            SweptTipX=FMath::Max(SweptTipX,Local.TransformPosition(Point).X);
                        }
                    }
                }
            }
            TestTrue(TEXT("Rear disc clears arch through fold and rebound"),SweptTipX>300. && BackstopX<400.
                && SweptTipX+3.<BackstopX);
            AddInfo(FString::Printf(TEXT("Rear disc tip %.2f cm, arch front %.2f cm"),SweptTipX,BackstopX));
        }
        const FVector ExpectedAxle=Owner->GetActorTransform().TransformPosition(View.Centers[0]-FVector(0,0,42));
        TestTrue(TEXT("World axle follows rotated parent"),Components.ContainsByPredicate([&](const auto* Component)
        {
            return Component->GetComponentLocation().Equals(ExpectedAxle,.001);
        }));
        for (int32 I=0; I<TargetCount(Tier); ++I)
        {
            const FPose Initial=Pose(EPart::Disc,I,View);
            TestTrue(TEXT("Axle below aim point"),(Initial.Location+FVector(0,0,42)).Equals(View.Centers[I]));
            View.Hit[I]=true;
            View.HitAge[I]=.095;
            const FPose Halfway=Pose(EPart::Disc,I,View);
            View.HitAge[I]=1.;
            const FPose End=Pose(EPart::Disc,I,View);
            TestTrue(TEXT("Fold about fixed hinge"),Initial.Location.Equals(End.Location)
                && Halfway.Rotation.Pitch<0 && Halfway.Rotation.Pitch>End.Rotation.Pitch
                && End.Rotation.Pitch< -80. && Pose(EPart::Check,I,View).bVisible);
        }
        Art.Apply(View);
        TestFalse(TEXT("Reject empty replacement"),Art.Install(*Owner,0,87));
        TInlineComponentArray<UProceduralMeshComponent*> Preserved(Owner);
        TestEqual(TEXT("Retains valid presentation"),Preserved.Num(),Components.Num());
    }
    FRound Round(3);
    Round.Start(0.);
    constexpr double Live=DrawSeconds+SignalSeconds;
    Round.Advance(Live);
    Round.Contact(1,Live,Live+.1);
    TestTrue(TEXT("Knock marks the closed shutter locally"),Pose(EPart::Miss,1,Round.View(Live+.2)).bVisible);
    for (double Time : {1.96,4.03,4.96,7.03})
    {
        const auto Moving=Round.View(Time+Live);
        const FPose Closed=Pose(EPart::Shutter,0,Moving);
        TestTrue(TEXT("Shutter lift and return stay outside live openings"),Closed.bVisible
            && Closed.Location.Z>Moving.Centers[1].Z+5. && !Pose(EPart::Disc,1,Moving).bVisible);
    }
    for (double Time : {1.5,2.,4.,4.5,5.,7.,8.})
    {
        Round.Advance(Time+Live);
        const auto View=Round.View(Time+Live);
        Art.Apply(View);
        const bool bOpen=Time==2. || Time==5.;
        TestTrue(TEXT("Stage agrees with opening interval"),Pose(EPart::Disc,1,View).bVisible==bOpen
            && Pose(EPart::Shutter,0,View).bVisible!=bOpen);
        TestTrue(TEXT("Warning at both windows"),Pose(EPart::Warning,0,View).bVisible==(Time==1.5 || Time==4.5));
        TestTrue(TEXT("Only first miss shows face"),Pose(EPart::Jester,0,View).bVisible==(Time==4.));
        TestTrue(TEXT("Timeout marks unresolved lane"),Pose(EPart::Miss,1,View).bVisible==(Time==8.));
    }
    FView Solved;
    Solved.Phase=EPhase::Solved;
    Solved.PhaseSeconds=.18;
    TestTrue(TEXT("Success crosses the stage"),Pose(EPart::Crest,0,Solved).bVisible
        && !Pose(EPart::Crest,8,Solved).bVisible && Pose(EPart::Path,0,Solved).bVisible);
    Solved.PhaseSeconds=100.;
    Solved.bClaimed=true;
    TestFalse(TEXT("Claimed restore is quiet"),Pose(EPart::Crest,8,Solved).bVisible || Pose(EPart::Path,0,Solved).bVisible);
    World->DestroyWorld(false);
    return true;
}
#endif
