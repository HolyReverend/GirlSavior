#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Expeditions/Traps/DuckVisualRecipe.h"
#include "Expeditions/Traps/GirlSaviorDuckCurse.h"
#include "Expeditions/Traps/GirlSaviorDuckVisuals.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDuckVisualTest,"GirlSavior.Expeditions.Traps.DuckCurseVisuals",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDuckVisualTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::DuckArt;
    using namespace GirlSavior::PuzzleArt;
    TArray<FVector> Previous;
    for (int32 Seed : {41,41,95})
    {
        TArray<FMesh> Meshes;
        Make(Meshes,Seed,true);
        FBox Outline(ForceInit);
        for (const FVector& P : Meshes[Footprint].Positions) Outline+=P;
        TestTrue(TEXT("Outline keeps the capsule radius"),FMath::IsNearlyEqual(Outline.Max.X,1.,.001));
        for (int32 Part : {int32(Seal),int32(ReadyRim),int32(Routes),int32(StartMark),int32(SealMark),int32(EndMark),int32(Retry)})
        {
            double Peak=0;
            for (const FVector& P : Meshes[Part].Positions) Peak=FMath::Max(Peak,P.Z);
            TestTrue(TEXT("Outline clears animated floor relief"),Outline.Min.Z>Peak+(Part>=StartMark ? 6. : 0.));
        }
        int32 Total=0;
        for (const FMesh& M : Meshes)
        {
            if (!TestTrue(TEXT("Recipe is finite and bounded"),M.IsValid())) return false;
            Total+=M.Indices.Num()/3;
            for (int32 I=0; I<M.Indices.Num(); I+=3)
            {
                int32 A=M.Indices[I], B=M.Indices[I+1], C=M.Indices[I+2];
                FVector N=FVector::CrossProduct(M.Positions[C]-M.Positions[A],M.Positions[B]-M.Positions[A]);
                if ((N|M.Normals[A])<=0 || (N|M.Normals[B])<=0 || (N|M.Normals[C])<=0)
                {
                    AddError(TEXT("Non-outward corner normal"));
                    return false;
                }
            }
        }
        const int32 BodyTriangles=Meshes[Body].Indices.Num()/3;
        const int32 Wings=(Meshes[LeftWing].Indices.Num()+Meshes[RightWing].Indices.Num())/3;
        const int32 Legs=(Meshes[LeftLeg].Indices.Num()+Meshes[RightLeg].Indices.Num())/3;
        AddInfo(FString::Printf(TEXT("Duck model triangles %d body %d wings %d legs %d"),
            BodyTriangles+Wings+Legs,BodyTriangles,Wings,Legs));
        AddInfo(FString::Printf(TEXT("Duck trial seed %d: %d triangles"),Seed,Total));
        if (Previous.Num()) TestEqual(TEXT("Seed changes carved relief"),Previous==Meshes[Seal].Positions,Seed==41);
        Previous=Meshes[Seal].Positions;
    }
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Visual world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AActor* Owner=World->SpawnActor<AGirlSaviorDuckCurse>();
    auto* Art=Owner ? Owner->FindComponentByClass<UGirlSaviorDuckVisuals>() : nullptr;
    auto* Hero=World->SpawnActor<AGirlSaviorCharacter>();
    if (!TestNotNull(TEXT("Native visuals"),Art) || !TestNotNull(TEXT("Hero"),Hero)) return false;
    auto* BodyMesh=NewObject<UStaticMeshComponent>(Hero);
    BodyMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    BodyMesh->SetupAttachment(Hero->GetRootComponent());
    BodyMesh->RegisterComponent();
    for (bool bMarked : {false,true,false})
    {
        if (!TestTrue(TEXT("Installs the complete recipe"),Art->Build(41,bMarked))) return false;
        TInlineComponentArray<UProceduralMeshComponent*> Pieces(Owner);
        if (!TestEqual(TEXT("Only current recipe is retained"),Pieces.Num(),bMarked ? Retry+1 : int32(StartMark))) return false;
        for (auto* Piece : Pieces)
        {
            TestTrue(TEXT("An editable surface owns each slot"),Cast<UMaterialInstanceConstant>(Piece->GetMaterial(0))!=nullptr);
            TestTrue(TEXT("Cosmetic mesh"),Piece->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation());
        }
        Art->Update(Hero,1.25f,false,0,0,true);
        TestFalse(TEXT("Silent restore skips the cloud"),Art->IsPoofActive());
        TestTrue(TEXT("Restore immediately replaces the visible body"),BodyMesh->bHiddenInGame);
        auto* Movement=Hero->GetCharacterMovement();
        Movement->Velocity=FVector(0,500,0);
        Art->Update(Hero,1.2f,false,0,.15f,false);
        TestTrue(TEXT("Duck follows velocity"),Art->Parts[Body]->GetForwardVector().Equals(FVector::RightVector,.001));
        Movement->Velocity=FVector::ZeroVector;
        Hero->SetActorRotation(FRotator(0,180,0));
        Art->Update(Hero,1.1f,false,0,.15f,false);
        TestTrue(TEXT("Idle duck ignores aim"),Art->Parts[Body]->GetForwardVector().Equals(FVector::RightVector,.001));
        Hero->SetActorRotation(FRotator::ZeroRotator);
        Art->Denied();
        Art->Update(Hero,1.f,false,0,.1f,false);
        Art->Recovered();
        Art->Update(Hero,0,true,0,.1f,false);
        TestTrue(TEXT("Recovery clouds immediately cover the swap"),Art->Parts[FirstPuff]->IsVisible());
        Art->Update(Hero,0,true,0,.5f,false);
        TestFalse(TEXT("Cloud and recovery finish"),Art->IsPoofActive() || Art->Parts[LastPuff]->IsVisible());
        TestFalse(TEXT("Timer restores the original body"),BodyMesh->bHiddenInGame);
        Art->Update(Hero,2.5f,false,0,.1f,false);
        TestTrue(TEXT("Entry cloud appears"),Art->Parts[LastPuff]->IsVisible());
        Art->ResetHero();
        TestFalse(TEXT("Teardown clears the cloud"),Art->IsPoofActive() || Art->Parts[FirstPuff]->IsVisible());
        TestFalse(TEXT("Exit restores the original body"),BodyMesh->bHiddenInGame);
        BodyMesh->SetHiddenInGame(true);
        Art->Update(Hero,1.f,false,0,0,true);
        Art->Update(Hero,0,true,0,.1f,false);
        TestTrue(TEXT("Recovery preserves a pre-hidden body"),BodyMesh->bHiddenInGame);
        BodyMesh->SetHiddenInGame(false);
        Art->Update(Hero,1.f,false,0,0,true);
        if (!TestTrue(TEXT("Replaces an active recipe"),Art->Build(95,bMarked))) return false;
        TestFalse(TEXT("Rebuild restores the original body"),BodyMesh->bHiddenInGame);
    }
    return true;
}
#endif
