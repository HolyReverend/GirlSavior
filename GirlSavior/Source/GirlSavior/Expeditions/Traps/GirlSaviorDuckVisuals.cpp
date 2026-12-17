#include "Expeditions/Traps/GirlSaviorDuckVisuals.h"

#include "Camera/PlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Expeditions/Traps/DuckVisualRecipe.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceConstant.h"
#include "ProceduralMeshComponent.h"

bool UGirlSaviorDuckVisuals::Build(int32 Seed,bool bTrial)
{
    using namespace GirlSavior::DuckArt;
    using namespace GirlSavior::PuzzleArt;
    auto* DuckFinish=LoadObject<UMaterialInstanceConstant>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/MI_DuckCurse.MI_DuckCurse"));
    if (!DuckFinish) return false;
    TArray<FMesh> Meshes;
    Make(Meshes,Seed,bTrial);
    TArray<TObjectPtr<UProceduralMeshComponent>> Pending;
    for (int32 I=0; I<Meshes.Num(); ++I)
    {
        auto* Part=NewObject<UProceduralMeshComponent>(GetOwner(),NAME_None,RF_Transient);
        Pending.Add(Part);
        Configure(*Part);
        Part->SetupAttachment(this);
        Part->SetCastShadow(I==Plinth || I==Column);
        Part->SetVisibility(I<Body);
        if (!InstallSection(*Part,Meshes[I],DuckFinish,float((uint32(Seed)+I)%65521u))
            || Part->GetMaterial(0)!=DuckFinish)
        {
            UE_LOG(LogTemp,Error,TEXT("Duck Curse part %d rejected (%d triangles)"),I,Meshes[I].Indices.Num()/3);
            for (auto& Failed : Pending) Failed->DestroyComponent();
            return false;
        }
    }
    ResetHero();
    for (auto& Part : Parts) Part->DestroyComponent();
    Parts=MoveTemp(Pending);
    TimerVertices=MoveTemp(Meshes[Timer].Positions);
    for (auto& Part : Parts) Part->RegisterComponent();
    ReadyBlend=1;
    ColumnCut=0;
    LastStage=0;
    MarkTime=RetryTime=0;
    return true;
}

void UGirlSaviorDuckVisuals::ResetHero()
{
    using namespace GirlSavior::DuckArt;
    // Only undo the visibility change we made, including on silent replacement and teardown.
    if (HiddenBody.IsValid() && HiddenBody->bHiddenInGame) HiddenBody->SetHiddenInGame(false);
    HiddenBody.Reset();
    Transformed.Reset();
    if (Parts.IsValidIndex(LastPuff))
    {
        for (int32 I=Body; I<=LastPuff; ++I) Parts[I]->SetVisibility(false);
    }
    PoofTime=DenialTime=RecoveryTime=Stride=BobTime=0;
}

void UGirlSaviorDuckVisuals::EndPlay(const EEndPlayReason::Type Reason)
{
    ResetHero();
    Super::EndPlay(Reason);
}

void UGirlSaviorDuckVisuals::Update(ACharacter* Hero,float RemainingSeconds,bool bReady,int32 Stage,float DeltaSeconds,bool bSilent)
{
    using namespace GirlSavior::DuckArt;
    if (Parts.IsEmpty()) return;
    if (bSilent)
    {
        ResetHero();
        RetryTime=MarkTime=0;
    }
    const float Target=bReady ? 1.f : 0.f;
    if (bSilent || ReadyBlend!=Target)
    {
        ReadyBlend=bSilent ? Target : FMath::FInterpConstantTo(ReadyBlend,Target,DeltaSeconds,6.f);
        Parts[ReadyRim]->SetRelativeLocation(FVector(0,0,-2.4*(1-FMath::SmoothStep(0.f,1.f,ReadyBlend))));
        Parts[ReadyRim]->SetVisibility(ReadyBlend>0);
    }
    const auto Decay=[DeltaSeconds](float& Time) { Time=FMath::Max(0.f,Time-DeltaSeconds); };
    if (Parts.IsValidIndex(Retry))
    {
        if (LastStage!=Stage && !bSilent) MarkTime=.32f;
        LastStage=Stage;
        Decay(MarkTime);
        Decay(RetryTime);
        for (int32 I=0; I<3; ++I)
        {
            auto* Mark=Parts[StartMark+I].Get();
            Mark->SetVisibility(Stage>I);
            const float Pulse=Stage==I+1 ? FMath::Sin(UE_PI*MarkTime/.32f) : 0.f;
            Mark->SetRelativeLocation(FVector(0,0,6*Pulse));
        }
        Parts[Retry]->SetVisibility(RetryTime>0 && !bSilent);
        if (RetryTime>0)
        {
            float T=1-RetryTime/.65f;
            Parts[Retry]->SetRelativeLocation(FVector(-180*FMath::SmoothStep(0.f,1.f,T),0,6*FMath::Sin(T*UE_PI)));
        }
    }

    if (!IsValid(Hero))
    {
        ResetHero();
        return;
    }
    const FVector Origin=Hero->GetActorLocation();
    const auto* Player=GetWorld()->GetFirstPlayerController();
    const auto* Camera=Player ? Player->PlayerCameraManager.Get() : nullptr;
    if (Camera)
    {
        // Keep the walkable side of cover readable without touching its collision.
        const FTransform Local=GetComponentTransform();
        const FVector View=Local.InverseTransformPosition(Camera->GetCameraLocation());
        const FVector Pawn=Local.InverseTransformPosition(Origin);
        const FBox Probe=FBox(FVector(280,60,48),FVector(470,250,250)).ExpandBy(FVector(25,25,0));
        const auto Blocked=[&](FVector Point) { return FMath::LineBoxIntersection(Probe,View,Point,Point-View); };
        const float Cut=Blocked(Pawn) || Blocked(Pawn-FVector(0,0,74)) ? 1.f : 0.f;
        if (bSilent || ColumnCut!=Cut)
        {
            ColumnCut=bSilent ? Cut : FMath::FInterpConstantTo(ColumnCut,Cut,DeltaSeconds,Cut>0 ? 10.f : 5.f);
            Parts[Column]->SetRelativeLocation(FVector(0,0,-204*FMath::SmoothStep(0.f,1.f,ColumnCut)));
            Parts[Column]->SetVisibility(ColumnCut<1);
        }
    }
    const bool bDuck=RemainingSeconds>0;
    const bool bWasPuffing=PoofTime>0;
    Decay(PoofTime);
    if (Transformed.IsStale() || (Transformed.IsValid() && (Transformed.Get()!=Hero || !bDuck)))
    {
        const float Show=RecoveryTime;
        ResetHero();
        RecoveryTime=Show;
        if (!bSilent) PoofTime=PoofSeconds;
    }
    if (bDuck && !Transformed.IsValid())
    {
        Transformed=Hero;
        const FVector Motion=Hero->GetVelocity();
        DuckYaw=Motion.SizeSquared2D()>25. ? Motion.Rotation().Yaw : GetComponentRotation().Yaw;
        auto* Character=Cast<AGirlSaviorCharacter>(Hero);
        UMeshComponent* Model=Character ? Character->FindBodyMesh() : nullptr;
        if (Model && Model->GetVisibleFlag() && !Model->bHiddenInGame)
        {
            HiddenBody=Model;
            Model->SetHiddenInGame(true);
        }
        PoofTime=bSilent ? 0.f : PoofSeconds;
        RecoveryTime=0;
        for (int32 I=Body; I<=Timer; ++I) Parts[I]->SetVisibility(true);
    }
    Decay(RecoveryTime);
    Decay(DenialTime);
    if (bWasPuffing!=(PoofTime>0) || PoofTime==PoofSeconds)
    {
        for (int32 I=Feathers; I<=LastPuff; ++I) Parts[I]->SetVisibility(PoofTime>0);
    }
    Parts[Badge]->SetVisibility(bDuck || RecoveryTime>0);
    if (!bDuck && !IsPoofActive()) return;
    auto* Capsule=Hero->GetCapsuleComponent();
    const FVector Feet=Origin-FVector(0,0,Capsule->GetScaledCapsuleHalfHeight());
    FRotationMatrix View(Camera ? Camera->GetCameraRotation() : FRotator(-45,0,0));
    const FQuat Facing=FRotationMatrix::MakeFromXY(View.GetUnitAxis(EAxis::Y),-View.GetUnitAxis(EAxis::Z)).ToQuat();
    if (PoofTime>0)
    {
        const double T=1.-PoofTime/PoofSeconds;
        const double Bloom=FMath::SmoothStep(0.,.19,T);
        const double Drift=FMath::SmoothStep(.13,1.,T);
        const FTransform Cloud(Facing,Feet+FVector(0,0,68));
        for (int32 I=FirstPuff; I<=LastPuff; ++I)
        {
            const double Angle=(I-FirstPuff)*UE_TWO_PI/6.+(bDuck ? .16 : -.17)+Drift*.24;
            const double X=FMath::Cos(Angle),Y=FMath::Sin(Angle);
            const double Radius=16+14*Bloom+61*Drift;
            const double Size=(.84+.23*Bloom)*(1-FMath::SmoothStep(.22+.03*(I%3),1.,T));
            const FVector Offset(X*Radius,Y*Radius*.68-13*Drift,74+9*(I%3));
            Parts[I]->SetWorldTransform(FTransform(FRotator(0,FMath::RadiansToDegrees(Angle),0),
                Offset,FVector(FMath::Max(.001,Size)))*Cloud);
        }
        Parts[Feathers]->SetWorldTransform(FTransform(FRotator(0,52*T,0),
            Feet+FVector(0,0,62+45*T),FVector(.01+1.35*FMath::Sin(UE_DOUBLE_PI*T))));
    }
    const float Scale=bDuck ? 1.f+.21f*FMath::Sin(UE_PI*DenialTime/.25f)
        : FMath::SmoothStep(0.f,.21f,RecoveryTime);
    const FTransform Symbol(Facing,Feet+FVector(0,0,bDuck ? 178 : 235),FVector(Scale));
    Parts[Badge]->SetWorldTransform(Symbol);
    if (!bDuck) return;
    Parts[Slash]->SetWorldTransform(Symbol);
    Parts[Timer]->SetWorldTransform(Symbol);
    // Keep the same section topology. Only the small inlaid timer arc flexes.
    const double Sweep=UE_TWO_PI*FMath::Clamp(RemainingSeconds/2.5f,.001f,1.f);
    FVector A(0,-1,0);
    for (int32 I=0; I<TimerSteps; ++I)
    {
        const double Angle=Sweep*(I+1)/TimerSteps;
        const FVector B(FMath::Sin(Angle),-FMath::Cos(Angle),0);
        const FVector Center(0,0,2);
        TimerVertices[6*I]=Center+A*TimerRadius;
        TimerVertices[6*I+1]=Center+A*(TimerRadius-6);
        TimerVertices[6*I+2]=Center+B*TimerRadius;
        TimerVertices[6*I+3]=Center+B*TimerRadius;
        TimerVertices[6*I+4]=Center+A*(TimerRadius-6);
        TimerVertices[6*I+5]=Center+B*(TimerRadius-6);
        A=B;
    }
    Parts[Timer]->UpdateMeshSection_LinearColor(0,TimerVertices,{},{},{},{},false);
    const FVector Velocity=Hero->GetVelocity();
    const double Speed=Velocity.Size2D();
    // Only the cosmetic form turns. The pawn keeps aiming independently.
    if (Speed>5.)
    {
        DuckYaw=FMath::FixedTurn(DuckYaw,Velocity.Rotation().Yaw,1440. * DeltaSeconds);
    }
    const double Moving=FMath::Clamp(Speed/300.,0.,1.);
    Stride=FMath::Fmod(Stride+float(FMath::Min(Speed,650.)*DeltaSeconds*.038),UE_TWO_PI);
    BobTime=FMath::Fmod(BobTime+DeltaSeconds*4.f,UE_TWO_PI);
    const double Step=FMath::Sin(Stride)*Moving;
    const double Rise=FMath::Abs(Step)*4+FMath::Sin(BobTime)*1.3;
    const FQuat Heading=FRotator(0,DuckYaw,0).Quaternion();
    const FTransform Duck(Heading,Feet+FVector(0,0,Rise));
    Parts[Body]->SetWorldTransform(Duck);
    const double Radius=Capsule->GetScaledCapsuleRadius();
    Parts[Footprint]->SetWorldTransform(FTransform(Heading,Feet,FVector(Radius,Radius,1)));
    for (int32 I=0; I<2; ++I)
    {
        double Side=I ? 1. : -1.;
        Parts[LeftWing+I]->SetWorldTransform(FTransform(FRotator(-Moving*14+Step*8,0,-Side*Moving*24),
            FVector(5,Side*20,47))*Duck);
        Parts[LeftLeg+I]->SetWorldTransform(FTransform(FRotator(Side*Step*56,0,0),FVector(0,Side*13,26))*Duck);
    }
}
