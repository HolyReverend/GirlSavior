#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/Presentation/RunawayKeyArt.h"
#include "Expeditions/Puzzles/RunawayKeyLayout.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunawayKeyArtTest, "GirlSavior.Expeditions.PuzzleVisuals.RunawayKey",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRunawayKeyArtTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::RunawayKey;
    auto* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Fixture world"), World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Gate = World->SpawnActor<AGirlSaviorCombatDoor>();
    auto* Puzzle = World->SpawnActor<AGirlSaviorExpeditionPuzzle>();
    if (!Gate || !Puzzle) { AddError(TEXT("Missing puzzle fixture")); return false; }
    Puzzle->SetActorLocationAndRotation(FVector(130,-860,34),FRotator(0,90,0));
    Gate->SetActorLocation(Puzzle->GetActorTransform().TransformPosition({900,0,150}));
    FArt Art;
    const auto Parts = [&] { return Puzzle->GetComponentsByTag(UProceduralMeshComponent::StaticClass(),
        TEXT("RunawayKeyArt")); };
    const auto Find = [&](FName Tag)
    {
        const auto Matches = Puzzle->GetComponentsByTag(UProceduralMeshComponent::StaticClass(),Tag);
        return Matches.Num() == 1 ? Cast<UProceduralMeshComponent>(Matches[0]) : nullptr;
    };
    TMap<FName,TArray<FVector>> Original;
    bool bVariation = false;
    for (uint32 Seed : {49u,49u,151u})
    {
        const double Start = FPlatformTime::Seconds();
        if (!TestTrue(TEXT("Installed"),Art.Install(*Puzzle,*Gate,Seed))) { return false; }
        const double ElapsedMs = (FPlatformTime::Seconds()-Start)*1000.;
        if (!TestEqual(TEXT("One component per independently projected part"), Parts().Num(),9)) { return false; }
        int32 Total = 0;
        for (auto* Entry : Parts())
        {
            auto* Component = CastChecked<UProceduralMeshComponent>(Entry);
            TestTrue(TEXT("Registered and attached without collision or navigation"),Component->IsRegistered()
                && Component->GetAttachParent() == Puzzle->GetRootComponent()
                && Component->GetCollisionEnabled() == ECollisionEnabled::NoCollision
                && !Component->CanEverAffectNavigation() && !Component->GetGenerateOverlapEvents());
            TestTrue(TEXT("One cooked puzzle material"),Component->GetNumSections() == 1
                && IsValid(Component->GetMaterial(0)) && Component->GetMaterial(0)->GetName() == TEXT("M_AbyssPuzzleSurface"));
            const auto* Section = Component->GetProcMeshSection(0);
            if (!Section || Component->ComponentTags.Num() < 2) { AddError(TEXT("Missing tagged mesh")); return false; }
            const auto& Vertices = Section->ProcVertexBuffer;
            const auto& Indices = Section->ProcIndexBuffer;
            Total += Indices.Num()/3;
            TArray<FVector> Positions;
            for (const auto& Vertex : Vertices) { Positions.Add(Vertex.Position); }
            const FName Tag = Component->ComponentTags[1];
            if (const auto* Previous = Original.Find(Tag))
            {
                if (Seed == 49u) { TestTrue(TEXT("Same seed restores vertex positions"),Positions == *Previous); }
                else { bVariation |= Positions != *Previous; }
            }
            else { Original.Add(Tag,Positions); }
            bool bWinding = true;
            bool bHollow = true;
            bool bHitsRim = false;
            const bool bKey = Tag == TEXT("RunawayKeyBody");
            const bool bBoot = Tag == TEXT("RunawayKeyLeftBoot") || Tag == TEXT("RunawayKeyRightBoot");
            double MinAlignment = 1.;
            int32 BowCorners = 0, ShaftCorners = 0, BootCorners = 0;
            for (int32 I = 0; I < Indices.Num(); I += 3)
            {
                const auto& A = Vertices[Indices[I]];
                const auto& B = Vertices[Indices[I+1]];
                const auto& C = Vertices[Indices[I+2]];
                const FVector Normal = ((C.Position-A.Position) ^ (B.Position-A.Position)).GetSafeNormal();
                for (const auto* Vertex : {&A,&B,&C})
                {
                    const double Alignment = Normal | Vertex->Normal;
                    MinAlignment = FMath::Min(MinAlignment,Alignment);
                    bWinding &= Vertex->Normal.IsNormalized() && !Vertex->Normal.ContainsNaN()
                        && Alignment > (bKey || bBoot ? .8 : .999);
                    if (Alignment < .999)
                    {
                        BowCorners += int32(bKey && Vertex->Position.X < 7.);
                        ShaftCorners += int32(bKey && Vertex->Position.X > 12.);
                        BootCorners += int32(bBoot);
                    }
                }
                if (bKey)
                {
                    FVector Hit, HitNormal;
                    bHollow &= !FMath::SegmentTriangleIntersection(FVector(-20,-20,0),FVector(-20,20,0),
                        A.Position,B.Position,C.Position,Hit,HitNormal);
                    bHitsRim |= FMath::SegmentTriangleIntersection(FVector(-19,-20,27),FVector(-19,20,27),
                        A.Position,B.Position,C.Position,Hit,HitNormal);
                }
            }
            TestTrue(TEXT("Every triangle agrees with vertex normals"),bWinding);
            if (bBoot) { TestTrue(TEXT("Rounded boot cuff"),BootCorners > 200); }
            if (bKey)
            {
                AddInfo(FString::Printf(TEXT("Key triangles=%d smooth bow/shaft corners=%d/%d min dot=%.3f"),
                    Indices.Num()/3,BowCorners,ShaftCorners,MinAlignment));
                TestTrue(TEXT("Clear aperture with solid upper lobe"),bHollow && bHitsRim);
                TestTrue(TEXT("Tube and lathed profile both interpolate highlights"),
                    BowCorners > 1500 && ShaftCorners > 600);
                bool bContinuous = true;
                int32 MatchedSeams = 0;
                TMap<FVector,FVector> SharedNormals;
                for (const auto& Vertex : Vertices)
                {
                    // The cap and teeth have intentional hard edges. The bow closes smoothly in both axes.
                    if (Vertex.Position.X >= 7.) { continue; }
                    if (const FVector* Previous = SharedNormals.Find(Vertex.Position))
                    {
                        bContinuous &= Previous->Equals(Vertex.Normal,.0001);
                        ++MatchedSeams;
                    }
                    else { SharedNormals.Add(Vertex.Position,Vertex.Normal); }
                }
                TestTrue(TEXT("No split normals across tube UV seams"),bContinuous && MatchedSeams > 40);
            }
        }
        AddInfo(FString::Printf(TEXT("Seed=%u sections=9 triangles=%d install=%.3f ms"),Seed,Total,ElapsedMs));
        TestTrue(TEXT("Entire puzzle fits triangle ceiling"),Total > 0 && Total <= 5000);
    }
    TestTrue(TEXT("Changed seed varies physical wear"),bVariation);
    auto* Key = Find(TEXT("RunawayKeyBody"));
    auto* Left = Find(TEXT("RunawayKeyLeftBoot"));
    auto* Right = Find(TEXT("RunawayKeyRightBoot"));
    auto* Grille = Find(TEXT("RunawayKeyGrille"));
    auto* Socket = Find(TEXT("RunawayKeySocket"));
    auto* Hint = Find(TEXT("RunawayKeyIntercept"));
    auto* Tracks = Find(TEXT("RunawayKeyTracks"));
    auto* Line = Find(TEXT("RunawayKeyRewardLine"));
    if (!Key || !Left || !Right || !Grille || !Socket || !Hint || !Tracks || !Line)
    {
        AddError(TEXT("Missing moving part or duplicated tag"));
        return false;
    }
    const FTransform Perched = Key->GetRelativeTransform();
    const FVector Mount = Socket->GetComponentLocation();
    TestTrue(TEXT("Room transform applied once"),Mount.Equals(Puzzle->GetActorTransform().TransformPosition({845,214,110})));
    TestTrue(TEXT("Treads and guides never cast shadows"),!Hint->CastShadow && !Tracks->CastShadow && !Line->CastShadow);
    const auto LocalBounds = [](UProceduralMeshComponent* Part)
    {
        FBox Bounds(ForceInit);
        const FTransform Local = Part->GetRelativeTransform();
        for (const auto& Vertex : Part->GetProcMeshSection(0)->ProcVertexBuffer)
        {
            Bounds += Local.TransformPosition(Vertex.Position);
        }
        return Bounds;
    };
    const auto FeetTouch = [&](double SurfaceHeight)
    {
        return FMath::IsNearlyEqual(LocalBounds(Left).Min.Z,SurfaceHeight,.01)
            && FMath::IsNearlyEqual(LocalBounds(Right).Min.Z,SurfaceHeight,.01);
    };
    const FVector Toe(14,0,-37);
    const FVector Spacing = Right->GetRelativeTransform().TransformPosition(Toe)
        - Left->GetRelativeTransform().TransformPosition(Toe);
    TestTrue(TEXT("Both soles stand on inlay and separate across camera"),
        FeetTouch(PlinthHeight.Z+.3) && (Spacing | FVector(-1,1,0).GetSafeNormal()) > 36.);
    const FTransform ReadyBoot = Right->GetRelativeTransform();
    Art.Project(Plinth+PlinthHeight,0,true,false,false,false,0,0,135.,0.);
    TestTrue(TEXT("Launch starts in perched pose"),Key->GetRelativeTransform().Equals(Perched)
        && Right->GetRelativeTransform().Equals(ReadyBoot));
    Art.Project(Path[1],24.5,true,false,false,false,0,1,118.,.5);
    TestTrue(TEXT("Push off, turn and first exit"),Left->GetRelativeRotation().Pitch < 0
        && Right->GetRelativeRotation().Pitch > 0 && Hint->IsVisible() && Hint->GetRelativeLocation().Equals(FirstExit)
        && Key->GetRelativeRotation().Pitch < 0. && FMath::IsNearlyEqual(Key->GetRelativeRotation().Yaw,118.,.01));
    const FVector Intercept(-195,390,0);
    const FVector Stop(-375,510,0);
    Art.Project(Path[1],73.5,true,false,false,false,0,2,122.,1.,0.,0.,Intercept);
    TestTrue(TEXT("Reverse stride and moving intercept"),Left->GetRelativeRotation().Pitch > 0
        && Right->GetRelativeRotation().Pitch < 0 && Hint->GetRelativeLocation().Equals(Intercept));
    Art.Project(Stop,980.,true,false,false,false,0,2,168.,.5,0.,0.,Stop);
    const double FreshLift = LocalBounds(Right).Min.Z;
    const double FreshPitch = Key->GetRelativeRotation().Pitch;
    Art.Project(Stop,980.,true,false,false,false,0,2,168.,.5,1.,0.,Stop);
    TestTrue(TEXT("Tired key dips and drags one toe while its other boot bears weight"),
        Key->GetRelativeRotation().Pitch < FreshPitch-8. && LocalBounds(Right).Min.Z < FreshLift*.25
        && FMath::Abs(LocalBounds(Left).Min.Z) < .01 && Hint->GetRelativeLocation().Equals(Stop));
    const FTransform LastStride = Key->GetRelativeTransform();
    const FTransform LastLeft = Left->GetRelativeTransform();
    const FTransform LastRight = Right->GetRelativeTransform();
    Art.Project(Stop,980.,false,true,false,false,0,3,168.,.5,1.,0.);
    TestTrue(TEXT("No jump from last stride to stumble"),Key->GetRelativeTransform().Equals(LastStride)
        && Left->GetRelativeTransform().Equals(LastLeft) && Right->GetRelativeTransform().Equals(LastRight));
    bool bClear = true;
    double ImpactHeight = 0., BounceHeight = 0.;
    for (int32 Frame = 0; Frame <= 40; ++Frame)
    {
        Art.Project(Stop,980.,false,true,false,false,0,3,168.,.5,1.,Frame/40.);
        const double Height = LocalBounds(Key).Min.Z;
        bClear &= Height >= -.01 && LocalBounds(Left).Min.Z >= -.01 && LocalBounds(Right).Min.Z >= -.01;
        if (Frame == 28) { ImpactHeight = Height; }
        if (Frame == 34) { BounceHeight = Height; }
    }
    TestTrue(TEXT("Whole fall stays above floor, rocks up after contact and settles"),bClear
        && ImpactHeight < 2. && BounceHeight > ImpactHeight+3. && LocalBounds(Key).Min.Z < 2.);
    TestTrue(TEXT("Tucked boots rest on floor without penetration"),FeetTouch(0.));
    TestTrue(TEXT("Seated key remains marked without temporary hint"),Hint->IsVisible()
        && Hint->GetRelativeLocation().Equals(Stop) && Key->GetRelativeRotation().Pitch < -50.);
    Art.Project(Stop,0,false,false,true,false,0,0);
    TestTrue(TEXT("Held, locked and clear of guidance"),!Key->IsVisible() && !Left->IsVisible()
        && !Right->IsVisible() && !Hint->IsVisible() && !Tracks->IsVisible() && Grille->IsVisible() && !Line->IsVisible());
    Art.Project(Stop,0,false,false,true,true,.5f,0);
    TestTrue(TEXT("Mid travel turns bow at stationary socket"),Key->IsVisible() && !Left->IsVisible()
        && FMath::IsNearlyEqual(Key->GetRelativeRotation().Roll,45.,.01)
        && FMath::IsNearlyEqual(Grille->GetRelativeLocation().Z,152.5) && Socket->GetComponentLocation().Equals(Mount));
    Art.SetGateHiddenByCamera(true);
    TestTrue(TEXT("Gate fade includes hardware"),!Grille->IsVisible() && !Key->IsVisible() && !Socket->IsVisible());
    Art.Project(Stop,0,false,false,true,true,1,0);
    Art.SetGateHiddenByCamera(false);
    const FBox Inserted = LocalBounds(Key);
    TestTrue(TEXT("Turned key enters the socket and stays clear of the 340 cm lane"),
        Inserted.Min.Y > 170. && Inserted.Max.X > LocalBounds(Socket).Min.X
        && LocalBounds(Socket).IsInside(Key->GetRelativeTransform().TransformPosition({40,0,0})));
    TestTrue(TEXT("Parked grille stays clear with inserted key and separate reward"),!Grille->IsVisible()
        && Grille->GetRelativeLocation().Z >= 300. && Key->IsVisible() && Socket->IsVisible() && Line->IsVisible());
    Art.SetRewardClaimed(true);
    Art.Project(Stop,0,false,false,true,true,1,0);
    TestFalse(TEXT("Claimed chest never regains its guide during projection"), Line->IsVisible());
    Art.SetRewardClaimed(false);
    TestTrue(TEXT("A closed reward restores the guide"), Line->IsVisible());
    Art.Project(Plinth+PlinthHeight,0,false,false,false,false,0,0);
    TestTrue(TEXT("Reverse restore"),Key->GetRelativeTransform().Equals(Perched) && Grille->IsVisible()
        && !Line->IsVisible() && Left->IsVisible() && Right->IsVisible());
    Art.Reset();
    Art.Reset();
    TestEqual(TEXT("Double cleanup leaves no owned parts"),Parts().Num(),0);
    return true;
}
#endif
