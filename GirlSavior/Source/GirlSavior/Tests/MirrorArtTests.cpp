#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Puzzles/Presentation/MirrorArt.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorMirrorArtTest, "GirlSavior.Expeditions.MagicMirrors.Art",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorMirrorArtTest::RunTest(const FString&)
{
    using namespace GirlSavior::PuzzleArt;
    const float Angles[] = {-45.f,0.f,45.f};
    const auto CheckMesh = [this](const TCHAR* Name, const FMesh& Mesh)
    {
        if (!TestTrue(FString::Printf(TEXT("%s finite streams and section budget"), Name),Mesh.IsValid())) { return; }
        for (int32 I=0; I<Mesh.Indices.Num(); I+=3)
        {
            const int32 A=Mesh.Indices[I], B=Mesh.Indices[I+1], C=Mesh.Indices[I+2];
            const FVector Normal = ((Mesh.Positions[C]-Mesh.Positions[A]) ^ (Mesh.Positions[B]-Mesh.Positions[A])).GetSafeNormal();
            for (int32 V : {A,B,C})
            {
                if ((Normal | Mesh.Normals[V]) <= 0. || Mesh.Colors[A].A != Mesh.Colors[V].A)
                {
                    AddError(FString::Printf(TEXT("%s triangle %d has inward normals, no area or a mixed finish"),Name,I/3));
                    return;
                }
            }
        }
    };
    const auto CheckProp = [&](const TCHAR* Name, const auto& Build)
    {
        const double Start = FPlatformTime::Seconds();
        const FMesh First = Build(41u);
        const double ElapsedMs = (FPlatformTime::Seconds()-Start)*1000.;
        const FMesh Again = Build(41u), Other = Build(85u);
        CheckMesh(Name,First);
        CheckMesh(Name,Other);
        TestTrue(FString::Printf(TEXT("%s identical on replay"),Name), First.Positions==Again.Positions
            && First.Indices==Again.Indices && First.Normals==Again.Normals
            && First.UVs==Again.UVs && First.Colors==Again.Colors);
        TestTrue(FString::Printf(TEXT("%s seeded relief"),Name),First.Positions!=Other.Positions);
        AddInfo(FString::Printf(TEXT("GS53_ART %s triangles=%d vertices=%d sample_ms=%.4f"),
            Name,First.Indices.Num()/3,First.Positions.Num(),ElapsedMs));
    };
    CheckProp(TEXT("Base"),[&](uint32 Seed) { return BuildMirrorBase(Seed,Angles); });
    CheckProp(TEXT("Frame"),BuildMirrorFrame);
    CheckProp(TEXT("Sun"),BuildMirrorReceiver);
    CheckProp(TEXT("Lamp"),[](uint32 Seed) { return BuildMirrorLamp(Seed,false); });
    CheckProp(TEXT("SignedLamp"),[](uint32 Seed) { return BuildMirrorLamp(Seed,true); });
    CheckProp(TEXT("Dummy"),BuildMirrorDummy);
    CheckProp(TEXT("Vase"),BuildMirrorVase);
    CheckProp(TEXT("Dust"),BuildMirrorDust);
    CheckProp(TEXT("Plate"),BuildMirrorPlate);
    CheckProp(TEXT("Reset"),BuildMirrorReset);
    CheckMesh(TEXT("Pivot"),BuildMirrorDummyBase(8));
    CheckMesh(TEXT("Rewind"),BuildMirrorRewind());
    CheckMesh(TEXT("Pointer"),BuildMirrorPointer());
    CheckMesh(TEXT("Mismatch"),BuildMirrorMismatch());
    CheckMesh(TEXT("Rim"),BuildMirrorRim());
    CheckMesh(TEXT("Gem"),BuildMirrorLampCore(false,false));
    const FMesh Latch = BuildMirrorLatch();
    CheckMesh(TEXT("Latched sun"),Latch);
    int32 InnerRing=0, DiamondTips=0, RayTips=0;
    bool bClearOfFoot = true;
    for (const FVector& Point : Latch.Positions)
    {
        const double Radius = Point.Size2D();
        bClearOfFoot &= Radius>=56.999 && Radius<=76.001 && Point.Z==5.;
        InnerRing += int32(FMath::IsNearlyEqual(Radius,57.,.0001));
        DiamondTips += int32(FMath::IsNearlyEqual(Radius,76.,.0001));
        RayTips += int32(FMath::IsNearlyEqual(Radius,69.,.0001) || FMath::IsNearlyEqual(Radius,72.,.0001));
    }
    TestTrue(TEXT("Sun clears foot and floor guides"),bClearOfFoot);
    TestTrue(TEXT("Closed ring, four two-facet diamonds and eight rays"),
        InnerRing==48 && DiamondTips==8 && RayTips==8 && Latch.Indices.Num()==112*3);
    const FVector DialNormal = FRotator(35,0,0).Vector();
    for (EMirrorSignBacking Kind : {EMirrorSignBacking::Lamp,EMirrorSignBacking::Receiver,EMirrorSignBacking::Reset})
    {
        const FMesh Backing = BuildMirrorSignBacking(Kind);
        CheckMesh(TEXT("Sign backing"),Backing);
        const bool bReset = Kind==EMirrorSignBacking::Reset;
        const FVector Centre(0,0,bReset ? 80. : 100.);
        int32 PocketVertices=0;
        bool bBelowCue = true;
        for (const FVector& Point : Backing.Positions)
        {
            const double Depth = (Point-Centre) | DialNormal;
            const bool bPocket = Point.Y < -40.;
            PocketVertices += int32(bPocket);
            const double Recess = bReset ? 8. : bPocket ? 6. : 5.;
            const double Cue = Kind==EMirrorSignBacking::Receiver && !bPocket ? 5.6 : Recess+1.;
            bBelowCue &= Depth>Recess && Depth<Cue;
        }
        TestTrue(TEXT("Backing sits between lit recess and cue"),bBelowCue);
        TestEqual(TEXT("Only receiver has a second shaded pocket"),PocketVertices,Kind==EMirrorSignBacking::Receiver ? 21 : 0);
    }
    for (bool bTriangle : {false,true})
    {
        CheckMesh(TEXT("Lamp sign"),BuildMirrorLampCore(true,bTriangle));
        CheckMesh(TEXT("Beam sign"),BuildMirrorBead(bTriangle));
        CheckMesh(TEXT("Arrival"),BuildMirrorIncomingSign(bTriangle));
        CheckMesh(TEXT("Socket"),BuildMirrorRequiredSign(bTriangle));
        CheckMesh(TEXT("Match"),BuildMirrorFill(bTriangle));
    }
    for (double Length : {1.,425.,4000.})
    {
        CheckMesh(TEXT("Floor guide"),BuildMirrorGuide(Length,false));
        CheckMesh(TEXT("Reward guide"),BuildMirrorGuide(Length,true));
        CheckMesh(TEXT("Focus"),BuildMirrorBeam(Length,4.,2.));
    }
    TestFalse(TEXT("Reject empty detents"),BuildMirrorBase(1,{}).IsValid());
    TestFalse(TEXT("Reject collapsed beam"),BuildMirrorBeam(0.,1.,1.).IsValid());
    TestFalse(TEXT("Reject negative radius"),BuildMirrorBeam(100.,1.,-1.).IsValid());
    TestFalse(TEXT("Reject unbounded guide"),BuildMirrorGuide(4001.,true).IsValid());

    const FMesh Beam = BuildMirrorBeam(425.,3.,15.);
    CheckMesh(TEXT("Miss"),Beam);
    bool bTaper = Beam.Positions.Num()==34;
    for (int32 I=0; I<Beam.Positions.Num(); ++I)
    {
        const FVector Point = Beam.Positions[I], Radial(0,Point.Y,Point.Z);
        const double T = Beam.UVs[I].X;
        bTaper &= FMath::IsNearlyEqual(Point.X,T*425.,.0001)
            && FMath::IsNearlyEqual(Radial.Size(),3.+12.*T,.0001)
            && Beam.Normals[I].Equals(Radial.GetSafeNormal(),.0001);
    }
    TestTrue(TEXT("Miss widens along +X and keeps radial shader normals at the seam"),bTaper);
    const FMesh GlassMesh = BuildMirrorGlass();
    CheckMesh(TEXT("Glass"),GlassMesh);
    int32 Front=0, Back=0;
    for (int32 I=0; I<GlassMesh.Positions.Num(); ++I)
    {
        const FVector P = GlassMesh.Positions[I];
        const FVector2D UV = GlassMesh.UVs[I];
        if (GlassMesh.Normals[I].X*P.X>0 && UV.X>=0. && UV.X<=1. && UV.Y>=0. && UV.Y<=1.)
        {
            if (P.X>0) { ++Front; } else { ++Back; }
        }
    }
    TestTrue(TEXT("Two outward polished ovals with shared cap centres"),Front==37 && Back==37);
    const FMesh Frame = BuildMirrorFrame(41);
    int32 WallVertices=0;
    for (int32 I=0; I<Frame.Positions.Num(); ++I)
    {
        const FVector P = Frame.Positions[I]-FVector(0,0,100);
        const FVector Radial(0,P.Y/.695,P.Z);
        if (FMath::IsNearlyEqual(Radial.Size(),55.,.0001) && FMath::IsNearlyZero(Frame.Normals[I].X,.0001))
        {
            ++WallVertices;
            const FVector Expected(0,Radial.Y/.695,Radial.Z);
            TestTrue(TEXT("Oval uses the ellipse gradient"),Frame.Normals[I].Equals(Expected.GetSafeNormal(),.0001));
        }
    }
    TestEqual(TEXT("Two smooth shared outer loops"),WallVertices,72);
    const int32 AssemblyTriangles = (BuildMirrorBase(41,Angles).Indices.Num()+Frame.Indices.Num()
        + GlassMesh.Indices.Num()+BuildMirrorRim().Indices.Num()+BuildMirrorPointer().Indices.Num()+Latch.Indices.Num())/3;
    AddInfo(FString::Printf(TEXT("GS53_ART complete mirror triangles=%d sections=6"),AssemblyTriangles));
    TestTrue(TEXT("Densest mirror fits node budget"),AssemblyTriangles<=3000);

    auto* Piece = NewObject<UProceduralMeshComponent>();
    auto* Silver = LoadObject<UMaterialInstanceConstant>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/MI_MirrorSilver.MI_MirrorSilver"));
    if (!TestNotNull(TEXT("Saved mirror silver"), Silver)) { return false; }
    TestTrue(TEXT("Install static instance"),InstallMirrorArt(*Piece,GlassMesh,Silver));
    TestFalse(TEXT("Reject direct master"),InstallMirrorArt(*Piece,GlassMesh,Silver->Parent.Get()));
    TestTrue(TEXT("Previous visual retained"),Piece->GetMaterial(0)==Silver);
    auto* Dynamic = UMaterialInstanceDynamic::Create(Silver,Piece);
    TestTrue(TEXT("Repeat mount accepts MID from saved instance"),InstallMirrorArt(*Piece,GlassMesh,Dynamic));
    TestTrue(TEXT("Only one cosmetic section"),Piece->GetMaterial(0)==Dynamic && Piece->GetNumSections()==1
        && Piece->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Piece->GetGenerateOverlapEvents()
        && !Piece->CanEverAffectNavigation() && !Piece->GetProcMeshSection(0)->bEnableCollision);
    return true;
}
#endif
