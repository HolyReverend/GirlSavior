#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Puzzles/CapriciousDoorLap.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/Presentation/CapriciousDoorArt.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCapriciousDoorArtTest, "GirlSavior.Expeditions.PuzzleVisuals.CapriciousDoor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCapriciousDoorArtTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CapriciousDoor;
    auto* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Fixture world"),World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Actor = World->SpawnActor<AGirlSaviorExpeditionPuzzle>();
    if (!TestNotNull(TEXT("Puzzle actor"),Actor)) { return false; }
    Actor->SetActorLocationAndRotation({127,-450,31},FRotator(0,90,0));
    const FVector Centre(-180,420,0), Plaque(650,400,0);
    FArt Art;
    TMap<FName,TArray<FVector>> Original;
    const auto Find = [&](FName Tag)
    {
        const auto Matches = Actor->GetComponentsByTag(UProceduralMeshComponent::StaticClass(),Tag);
        return Matches.Num() == 1 ? Cast<UProceduralMeshComponent>(Matches[0]) : nullptr;
    };
    const auto Parts = [&] { return Actor->GetComponentsByTag(UProceduralMeshComponent::StaticClass(),
        TEXT("CapriciousDoorArt")); };
    for (uint32 Seed : {50u,50u,599u})
    {
        const double StartTime = FPlatformTime::Seconds();
        if (!TestTrue(TEXT("Installed"),Art.Install(*Actor,Centre,Plaque,Seed,1))) { return false; }
        const double ElapsedMs = (FPlatformTime::Seconds()-StartTime)*1000.;
        if (!TestEqual(TEXT("Only one kit registered"),Parts().Num(),10)) { return false; }
        int32 Total = 0, SectionCount = 0, CurvedCorners = 0;
        double MinAlignment = 1.;
        for (auto* Entry : Parts())
        {
            auto* Component = CastChecked<UProceduralMeshComponent>(Entry);
            TestTrue(TEXT("Cosmetic mesh"),Component->IsRegistered()
                && Component->GetAttachParent() == Actor->GetRootComponent()
                && Component->GetCollisionEnabled() == ECollisionEnabled::NoCollision
                && !Component->CanEverAffectNavigation() && !Component->GetGenerateOverlapEvents());
            if (Component->ComponentTags.Num() < 2) { AddError(TEXT("Missing part name")); return false; }
            const FName Tag = Component->ComponentTags[1];
            TArray<FVector> Positions;
            for (int32 I=0; I<Component->GetNumSections(); ++I)
            {
                ++SectionCount;
                const auto* Section = Component->GetProcMeshSection(I);
                const bool bInk = Tag == TEXT("StatueVisited") || Tag == TEXT("StatueStart")
                    || Tag == TEXT("StatueNext") || Tag == TEXT("StatueBroken") || Tag == TEXT("StatueClosedRing");
                auto* Material = Component->GetMaterial(I);
                auto* Ink = Cast<UMaterialInstanceDynamic>(Material);
                if (!Section || !Section->SectionLocalBox.IsValid || !IsValid(Material)
                    || (bInk ? !Ink || !Ink->HasAnyFlags(RF_Transient) || !IsValid(Ink->Parent)
                        || Ink->Parent->GetName() != TEXT("M_CapriciousFootprint")
                        : Material->GetName() != TEXT("M_AbyssPuzzleSurface")))
                {
                    AddError(TEXT("Invalid material or bounds")); return false;
                }
                const auto& V = Section->ProcVertexBuffer;
                const auto& Indices = Section->ProcIndexBuffer;
                Total += Indices.Num()/3;
                for (const auto& Vertex : V) { Positions.Add(Vertex.Position); }
                for (int32 J=0; J<Indices.Num(); J+=3)
                {
                    const auto& A = V[Indices[J]];
                    const auto& B = V[Indices[J+1]];
                    const auto& C = V[Indices[J+2]];
                    const FVector N = ((C.Position-A.Position)^(B.Position-A.Position)).GetSafeNormal();
                    for (const auto* Vertex : {&A,&B,&C})
                    {
                        const double Alignment = N|Vertex->Normal;
                        MinAlignment = FMath::Min(MinAlignment,Alignment);
                        if (!Vertex->Normal.IsNormalized() || Alignment <= .5)
                        {
                            AddError(FString::Printf(TEXT("Inverted face on %s"),*Tag.ToString())); return false;
                        }
                        if (Tag == TEXT("StatuePortrait") && Alignment < .999) { ++CurvedCorners; }
                    }
                }
                const auto& Bounds = Section->SectionLocalBox;
                if (Tag == TEXT("StatueRing"))
                {
                    TestTrue(TEXT("Only stone and brass bands persist during blackout"),Bounds.Max.Z < 2.4 && Indices.Num()==864);
                }
                if (Tag == TEXT("StatuePlinth"))
                {
                    TestTrue(TEXT("Grounded plinth inside blocker"),Bounds.Min.Z == 0.
                        && Bounds.GetSize().X <= 110. && Bounds.GetSize().Y <= 110.);
                }
                if (Tag == TEXT("StatueVisited"))
                {
                    TestTrue(TEXT("Sole centres on playable ring"),
                        FVector::Dist2D(Bounds.GetCenter(),PrintOffset(I)) < 6.);
                }
            }
            if (const auto* Prior = Original.Find(Tag))
            {
                if (Seed == 50u) { TestTrue(TEXT("Same seed geometry"),*Prior == Positions); }
                else if (Tag == TEXT("StatuePortrait") || Tag == TEXT("StatueVisited") || Tag == TEXT("StatuePlinth"))
                {
                    TestTrue(TEXT("Wear changes geometry"),*Prior != Positions);
                }
            }
            else { Original.Add(Tag,Positions); }
        }
        AddInfo(FString::Printf(TEXT("Statue seed %u: %.3f ms, %d triangles, %d sections, %d components, min dot %.3f, %d curved corners"),
            Seed,ElapsedMs,Total,SectionCount,Parts().Num(),MinAlignment,CurvedCorners));
        TestTrue(TEXT("Procedural kit budget and smooth normals"),Total <= 5000 && SectionCount == 21 && CurvedCorners > 1000);
    }
    const auto At = [&](int32 I) { return Actor->GetActorTransform().TransformPosition(Centre+PrintOffset(I)); };
    const auto Scalar = [](UProceduralMeshComponent* Part, int32 Section, FName Parameter)
    {
        auto* Ink = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(Section));
        return Ink ? Ink->K2_GetScalarParameterValue(Parameter) : -1.f;
    };
    for (int32 Direction : {1,-1})
    {
        if (!TestTrue(TEXT("Oriented kit"),Art.Install(*Actor,Centre,Plaque,50u,Direction))) { return false; }
        auto* Fills = Find(TEXT("StatueVisited"));
        auto* Next = Find(TEXT("StatueNext"));
        auto* Origin = Find(TEXT("StatueStart"));
        auto* Error = Find(TEXT("StatueBroken"));
        auto* Block = Find(TEXT("StatueBlocked"));
        auto* Guide = Find(TEXT("StatueGuide"));
        auto* Closed = Find(TEXT("StatueClosedRing"));
        if (!Fills || !Next || !Origin || !Error || !Block || !Guide || !Closed || Fills->GetNumSections()!=PrintCount)
        {
            AddError(TEXT("Missing feedback")); return false;
        }
        TSet<UMaterialInterface*> Inks;
        for (int32 I=0; I<PrintCount; ++I)
        {
            Inks.Add(Fills->GetMaterial(I));
            const FVector Along = (FVector::UpVector^PrintOffset(I)).GetSafeNormal()*Direction;
            const auto* Section = Fills->GetProcMeshSection(I);
            if (!Section) { AddError(TEXT("Missing sole section")); return false; }
            bool bToe = false, bHeel = false, bArrow = false;
            int32 HaloVertices = 0;
            bool bHaloValid = true;
            for (const auto& Vertex : Section->ProcVertexBuffer)
            {
                const double X = (Vertex.Position-PrintOffset(I))|Along;
                if (Vertex.Color.A == 255)
                {
                    const double Y = (Vertex.Position-PrintOffset(I))|(FVector::UpVector^Along);
                    bHaloValid &= &Vertex == &Section->ProcVertexBuffer[HaloVertices]
                        && FMath::IsNearlyEqual(FMath::Abs(X),55.,.01) && FMath::IsNearlyEqual(FMath::Abs(Y),44.,.01)
                        && FMath::IsNearlyEqual(Vertex.Position.Z,2.55,.01) && Vertex.Normal.Z > .99
                        && Vertex.Color.R == (X > 0. ? 255 : 0) && Vertex.Color.G == (Y > 0. ? 255 : 0);
                    ++HaloVertices;
                }
                bToe |= FMath::IsNearlyEqual(X,38.,.01) && Vertex.Color.A == 0;
                bHeel |= FMath::IsNearlyEqual(X,-36.,.01) && Vertex.Color.A == 0;
                bArrow |= FMath::IsNearlyEqual(X,27.,.01) && Vertex.Color.A > 180 && Vertex.Position.Z > 2.9;
            }
            TestTrue(TEXT("Toe, heel and arrow align with prescribed tangent"),bToe && bHeel && bArrow);
            TestTrue(TEXT("Two halo triangles precede sole and encode oriented corners"),bHaloValid && HaloVertices == 6);
        }
        TestEqual(TEXT("Independent material for each sole"),Inks.Num(),PrintCount);
        const int32 Second = (PrintCount+Direction)%PrintCount;
        const int32 Third = (PrintCount+2*Direction)%PrintCount;
        Art.Project(0,1,INDEX_NONE,false,false,1.f,0.f,.25f);
        TestTrue(TEXT("First step already identifies the next print"),Origin->IsVisible() && Next->IsVisible()
            && Next->GetComponentLocation().Equals(At(Second)) && Scalar(Fills,0,TEXT("Correct")) == .25f);
        Art.Project(0,2,INDEX_NONE,false,false,1.f,0.f,.5f);
        TestTrue(TEXT("Old progress stays green during the next blend"),Next->GetComponentLocation().Equals(At(Third))
            && Scalar(Fills,0,TEXT("Correct")) == 1.f && Scalar(Fills,Second,TEXT("Correct")) == .5f
            && Scalar(Fills,Third,TEXT("Correct")) == 0.f);
        Art.Project(2,PrintCount,INDEX_NONE,false,false,1.f,0.f,1.f);
        TestTrue(TEXT("Last step points back to start"),Next->GetComponentLocation().Equals(At(2)) && !Closed->IsVisible());
        Art.Project(0,2,6,false,false,.75f,.5f,1.f);
        TestTrue(TEXT("Broken step replaces guides, keeps prior progress during transition"),Error->IsVisible()
            && Error->GetComponentLocation().Equals(At(6)) && !Next->IsVisible() && !Origin->IsVisible()
            && Scalar(Fills,0,TEXT("Correct")) == 1.f && Scalar(Error,0,TEXT("Visibility")) == .375f
            && Scalar(Error,0,TEXT("Failure")) == 1.f && Scalar(Error,0,TEXT("Emphasis")) == 1.f);
        for (int32 I=0; I<PrintCount; ++I)
        {
            TestTrue(TEXT("Red pulse on all soles, only the broken one emphasized"),
                Scalar(Fills,I,TEXT("Emphasis")) == (I == 6 ? 1.f : 0.f)
                && Scalar(Fills,I,TEXT("Visibility")) == .75f && Scalar(Fills,I,TEXT("Failure")) == .5f);
        }
        Art.Project(INDEX_NONE,0,6,false,false,0.f,1.f,0.f);
        TestTrue(TEXT("Blackout leaves the platform"),!Fills->IsVisible() && !Error->IsVisible()
            && Scalar(Error,0,TEXT("Visibility")) == 0.f && Find(TEXT("StatueRing"))->IsVisible());
        for (int32 I=0; I<PrintCount; ++I)
        {
            TestEqual(TEXT("Every sole gone"),Scalar(Fills,I,TEXT("Visibility")),0.f);
        }
        Art.Project(INDEX_NONE,0,INDEX_NONE,false,false,.5f,0.f,0.f);
        TestTrue(TEXT("Return neutral"),Fills->IsVisible() && Scalar(Fills,6,TEXT("Visibility")) == .5f
            && Scalar(Fills,6,TEXT("Failure")) == 0.f && Scalar(Fills,6,TEXT("Emphasis")) == 0.f
            && Scalar(Fills,0,TEXT("Correct")) == 0.f);
        Art.Project(5,3,6,true,false,1.f,1.f,1.f);
        TestTrue(TEXT("Blocked"),Block->IsVisible() && !Error->IsVisible() && !Guide->IsVisible()
            && Scalar(Fills,5,TEXT("Correct")) == 0.f);
        Art.Project(INDEX_NONE,0,INDEX_NONE,false,true,1.f,0.f,0.f);
        TestTrue(TEXT("Restore skips the live celebration"),!Closed->IsVisible() && !Block->IsVisible()
            && !Guide->IsVisible() && !Fills->IsVisible());
        for (int32 Start = 0; Start < PrintCount; ++Start)
        {
            for (int32 Step = 0; Step < PrintCount; ++Step)
            {
                const double PeakTime = .08 + Step * .8 / (PrintCount - 1);
                TestTrue(TEXT("Wave active"), Art.UpdateSuccessWave(Start, PeakTime));
                const int32 Peak = (Start + Direction * Step + PrintCount) % PrintCount;
                for (int32 I = 0; I < PrintCount; ++I)
                {
                    const float Gold = Scalar(Fills,I,TEXT("Success"));
                    if ((I == Peak && Gold < 1.99f) || (I != Peak && Gold >= 1.99f))
                    {
                        AddError(TEXT("Success crest out of order"));
                        return false;
                    }
                }
            }
        }
        for (double Time : {1., 2.5})
        {
            TestTrue(TEXT("All prints glow together"), Art.UpdateSuccessWave(9, Time)
                && Fills->IsVisible() && Closed->IsVisible());
            for (int32 I = 0; I < PrintCount; ++I)
            {
                TestEqual(TEXT("Warm yellow hold"), Scalar(Fills,I,TEXT("Success")), 1.f);
                TestEqual(TEXT("Full opacity"), Scalar(Fills,I,TEXT("Visibility")), 1.f);
            }
        }
        Art.UpdateSuccessWave(9, 2.85);
        const float Fade = Scalar(Fills,0,TEXT("Visibility"));
        TestTrue(TEXT("Soft end"), Fade > 0.f && Fade < 1.f);
        TestTrue(TEXT("At three seconds only the platform remains"), !Art.UpdateSuccessWave(9, 3.)
            && !Fills->IsVisible() && !Closed->IsVisible() && Find(TEXT("StatueRing"))->IsVisible());
        Art.Project(INDEX_NONE,0,INDEX_NONE,false,false,1.f,0.f,1.f);
        TestTrue(TEXT("Rewind clears success"),Fills->IsVisible() && Scalar(Fills,0,TEXT("Success")) == 0.f);
        TestFalse(TEXT("Reject overlapping anchors"),Art.Install(*Actor,Centre,Centre,123u,Direction));
        TestFalse(TEXT("Reject unoriented request"),Art.Install(*Actor,Centre,Plaque,123u,0));
        TestTrue(TEXT("Preserve last valid kit"),Find(TEXT("StatueClosedRing")) == Closed);
    }
    Art.Reset();
    Art.Reset();
    TestTrue(TEXT("Retired all parts"),Parts().IsEmpty());
    return true;
}
#endif
