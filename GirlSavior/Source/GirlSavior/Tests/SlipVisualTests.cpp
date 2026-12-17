#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/Engine.h"
#include "Expeditions/Traps/GirlSaviorSlipDimensions.h"
#include "Engine/World.h"
#include "Expeditions/Traps/GirlSaviorSlipVisuals.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSlipVisualTest,"GirlSavior.Expeditions.Traps.SlipperyFloorVisuals",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSlipVisualTest::RunTest(const FString& Parameters)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Visual world"),World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AActor* Owner=World->SpawnActor<AGirlSaviorSlipperyFloor>();
    auto* Art=Owner ? Owner->FindComponentByClass<UGirlSaviorSlipVisuals>() : nullptr;
    auto* Character=World->SpawnActor<ACharacter>();
    if (!TestNotNull(TEXT("Native visuals"),Art) || !TestNotNull(TEXT("Contact pawn"),Character)) { return false; }
    TArray<FVector> Previous;
    for (int32 Tier=1; Tier<=3; ++Tier)
    {
        const FVector2D Half=GirlSavior::Slip::HalfSize(Tier);
        for (int32 Pass=0; Pass<3; ++Pass)
        {
            const bool bTrial=Tier<3 && Pass>0;
            if (!TestTrue(TEXT("Recipe installation"),Art->Build(Tier,Pass==2 ? 99 : 41,bTrial))) { return false; }
            TInlineComponentArray<UProceduralMeshComponent*> Parts(Owner);
            TestEqual(TEXT("No duplicate parts after rebuild"),Parts.Num(),14+int32(Tier==2)+5*int32(bTrial));
            int32 Total=0;
            bool bValid=true;
            for (auto* Part : Parts)
            {
                auto* Finish=Cast<UMaterialInstanceConstant>(Part->GetMaterial(0));
                TestTrue(TEXT("Editable instance on each slot"),Finish && Finish->GetFName()==FName(TEXT("MI_SlipperyFloor")));
                TestTrue(TEXT("Cosmetic mesh"),Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    !Part->CanEverAffectNavigation() && Part->GetNumSections()==1);
                const auto* Section=Part->GetProcMeshSection(0);
                if (!TestNotNull(TEXT("Generated section"),Section)) { return false; }
                Total+=Section->ProcIndexBuffer.Num()/3;
                const auto& Vertices=Section->ProcVertexBuffer;
                const auto& Indices=Section->ProcIndexBuffer;
                for (const auto& Vertex : Vertices)
                {
                    if (Tier==2) { bValid &= FMath::Abs(Vertex.Position.X)+FMath::Abs(Vertex.Position.Y)<1290.; }
                    if (Tier==3) { bValid &= Vertex.Position.X<1120.; }
                }
                for (int32 I=0; I<Indices.Num(); I+=3)
                {
                    const auto& A=Vertices[Indices[I]];
                    const auto& B=Vertices[Indices[I+1]];
                    const auto& C=Vertices[Indices[I+2]];
                    const FVector N=FVector::CrossProduct(C.Position-A.Position,B.Position-A.Position).GetSafeNormal();
                    bValid &= (N|A.Normal)>.999 && (N|B.Normal)>.999 && (N|C.Normal)>.999;
                }
            }
            TestTrue(TEXT("Room fit and all exterior triangle normals"),bValid);
            TestEqual(TEXT("Trial follows resized lane"),Art->Marks[2].X,Half.X+70.);
            TestEqual(TEXT("Trial entry"),Art->Marks[0].X,-Art->Marks[2].X);
            TestTrue(TEXT("Per-room budget"),Total<20000 && Parts.Num()<24);
            TArray<FVector> Current;
            FBox Bounds(ForceInit);
            bool bUv=true;
            for (const auto& Vertex : Art->Parts[0]->GetProcMeshSection(0)->ProcVertexBuffer)
            {
                Current.Add(Vertex.Position);
                Bounds+=Vertex.Position;
                if (Vertex.Normal.Z>.999) { bUv &= Vertex.UV0.Equals(FVector2D(Vertex.Position),.001); }
            }
            TestTrue(TEXT("Patch extents and planar UV centimetres"),bUv && FVector2D(Bounds.Max).Equals(Half) &&
                FVector2D(Bounds.Min).Equals(-Half));
            if (Pass>0) { TestEqual(TEXT("Repeat and variation"),Current==Previous,Pass==1); }
            Previous=MoveTemp(Current);
            if (bTrial)
            {
                Art->SetTrialStage(1,false);
                TestTrue(TEXT("Crossing response"),Art->FillSeconds>0);
                Art->SetTrialStage(0,false);
                Art->CueCorrection({200,0,0});
                TestTrue(TEXT("Retry response"),Art->CorrectionSeconds>0);
                Art->SetTrialStage(3,true);
                TestTrue(TEXT("Silent restore"),Art->FillSeconds==0 && Art->CorrectionSeconds==0);
            }
            if (Tier==2)
            {
                const FVector Column(GirlSavior::Slip::ColumnCenter(),0);
                Art->UpdateColumnView(Column+FVector(0,200,410),Column-FVector(0,180,-85),.2f);
                TestEqual(TEXT("Clear sight line"),Art->ColumnRetraction,1.f);
                Art->UpdateColumnView({0,600,410},{0,280,85},.3f);
                TestEqual(TEXT("Restore column"),Art->ColumnRetraction,0.f);
            }
            auto* Lines=Art->Parts[Art->Parts.Num()-10].Get();
            Art->SetFootContact(Character,FVector::ZeroVector,{0,500,0},true,true);
            TestTrue(TEXT("Brake along real velocity"),Lines->IsVisible() &&
                Art->Parts[Art->Parts.Num()-9]->IsVisible() && Lines->GetRelativeScale3D().Y>1 &&
                Lines->GetRelativeRotation().Vector().Equals(FVector::RightVector,.001));
            auto* Spray=Art->Parts[Art->Parts.Num()-9].Get();
            const FVector Origin=Spray->GetRelativeLocation();
            Art->TickComponent(.07f,LEVELTICK_All,nullptr);
            Art->SetFootContact(Character,{0,36,0},{25,500,0},false,true);
            TestTrue(TEXT("Spray rises at the strike point while the wake follows drift"),
                Spray->GetRelativeLocation().Equals(Origin) && Spray->GetRelativeScale3D().Z>.4 &&
                Lines->GetRelativeLocation().Y==36 && Lines->GetRelativeRotation().Vector().X>.04);
            Art->SetFootContact(Character,FVector::ZeroVector,FVector::ZeroVector,false,false);
            Art->CueDashDenied({34,12,0});
            TestTrue(TEXT("Denied dash has its own splash"),Art->Parts[4]->IsVisible() && Art->DeniedSeconds>0);
            Art->TickComponent(.2f,LEVELTICK_All,nullptr);
            TestTrue(TEXT("Trail recedes on exit"),Lines->IsVisible() && Lines->GetRelativeScale3D().X<.8);
            Art->TickComponent(.3f,LEVELTICK_All,nullptr);
            TestFalse(TEXT("Fade on exit"),Lines->IsVisible() || Spray->IsVisible() || Art->Parts[4]->IsVisible());
        }
    }
    TestFalse(TEXT("Reject invalid tier"),Art->Build(0,0,false));
    TestFalse(TEXT("Preserve last good build"),Art->Parts.IsEmpty());
    return true;
}
#endif
