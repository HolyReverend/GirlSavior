#include "Expeditions/Puzzles/Presentation/GalleryArt.h"

#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceConstant.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::Gallery
{
FPose Pose(EPart Part, int32 Index, const FView& View)
{
    FPose Result;
    const bool bSolved = View.Phase==EPhase::Solved;
    const bool bShutter = View.Tier==3 && Index==1;
    const auto Ease = [](double Time) { return FMath::SmoothStep(0.,1.,Time); };
    switch (Part)
    {
    case EPart::Foot:
        Result.Location = View.Centers[Index]-FVector::UpVector*AimHeightCm;
        break;
    case EPart::Track:
        Result.Location = TargetCenter(View.Tier,View.Pair,Index,0.)-FVector::UpVector*AimHeightCm;
        break;
    case EPart::Disc:
        Result.Location = View.Centers[Index]-FVector::UpVector*42;
        Result.bVisible = !bShutter || View.bOpen || View.Hit[Index];
        if (View.Hit[Index])
        {
            const double T = View.HitAge[Index];
            Result.Rotation.Pitch = -87.*Ease(T/.19)+6.*Ease((T-.19)/.1);
        }
        else if (bShutter && View.bOpen)
        {
            const double T = View.Elapsed-(View.Elapsed<4.?2.:5.);
            Result.Rotation.Pitch = -12.*(1.-Ease(T/.095))+3.*(Ease(T/.095)-Ease((T-.095)/.11));
        }
        break;
    case EPart::Check:
    {
        const double T = View.HitAge[Index];
        Result.bVisible = View.Hit[Index];
        Result.Location = View.Centers[Index]+FVector(-19,0,-12+13*Ease(T/.15)-4*Ease((T-.15)/.12));
        Result.Scale = FVector(.63+.37*Ease(T/.11));
        break;
    }
    case EPart::Miss:
        Result.bVisible = !View.Hit[Index] && (View.Phase==EPhase::Timeout ||
            (bShutter && View.Phase==EPhase::Live && View.KnockAge<.42 && !View.bOpen && !View.bWarning));
        Result.Location = View.Centers[Index]+FVector(-23,0,65);
        break;
    case EPart::Shutter:
    {
        Result.bVisible = !View.Hit[1] && !View.bOpen;
        const double Knock = FMath::Sin(View.KnockAge*36.)*(1.-Ease(View.KnockAge/.23));
        // Move only on the closed side of each gameplay boundary.
        const double UntilOpen=(View.Elapsed<2.?2.:5.)-View.Elapsed;
        const double SinceClose=View.Elapsed-(View.Elapsed>=7.?7.:4.);
        const double Lift=View.bWarning ? 1.-Ease(UntilOpen/.18) : 0.;
        const double Drop=SinceClose>=0. ? 1.-Ease(SinceClose/.12) : 0.;
        const double Settle=SinceClose>=0. ? Ease(SinceClose/.12)-Ease((SinceClose-.12)/.12) : 0.;
        const double Motion=Lift+Drop-.23*Settle;
        Result.Location = View.Centers[1]+FVector(3*Knock+4*Motion,0,12*Motion);
        Result.Rotation.Pitch = -7.*Motion;
        Result.Rotation.Roll = 4.*Knock;
        break;
    }
    case EPart::Warning:
        Result.bVisible = View.bWarning;
        Result.Location = View.Centers[1]+FVector(-8,0,44+29*Ease((View.Elapsed-(View.Elapsed<3.?1.5:4.5))/.19));
        break;
    case EPart::Jester:
    {
        const double Peek = Ease((View.Elapsed-4.)/.12)*(1.-Ease((View.Elapsed-4.36)/.14));
        Result.bVisible = View.bPeek;
        Result.Location = View.Centers[1]+FVector(9,24+49*Peek,8);
        Result.Rotation.Roll = 12.*Peek;
        break;
    }
    case EPart::Crest:
    {
        const double Time = View.PhaseSeconds-.057*Index;
        const double Amount = Ease(Time/.18)*(1.-Ease((Time-.18)/.42));
        Result.bVisible = bSolved && Amount>0.;
        Result.Location = FVector(186,(Index-4)*64.,193+18*Amount);
        Result.Scale = FVector(FMath::Max(.01,Amount));
        break;
    }
    case EPart::Path:
        Result.bVisible = bSolved && !View.bClaimed;
        break;
    default:
        break;
    }
    return Result;
}

bool FArt::Install(AActor& Owner, int32 Tier, uint32 Seed)
{
    if (!IsValid(Owner.GetRootComponent()) || !Owner.GetWorld()) { return false; }
    UMaterialInstanceConstant* Finish = Cast<UMaterialInstanceConstant>(PuzzleArt::MusicalSurfaceMaterial());
    if (!IsValid(Finish)) { return false; }
    const TArray<FPiece> Recipe = BuildGallery(Tier,Seed);
    if (Recipe.IsEmpty()) { return false; }
    const auto Remove = [](TArray<FBinding>& Bindings)
    {
        for (const FBinding& Binding : Bindings)
        {
            if (auto* Component=Binding.Component.Get()) { Component->DestroyComponent(); }
        }
        Bindings.Reset();
    };

    TArray<FBinding> Pending;
    for (const FPiece& Piece : Recipe)
    {
        auto* Component = NewObject<UProceduralMeshComponent>(&Owner);
        Pending.Add(FBinding{Piece.Part,Piece.Index,Component});
        PuzzleArt::Configure(*Component);
        Component->SetupAttachment(Owner.GetRootComponent());
        Component->SetVisibility(false);
        Component->SetCastShadow(false);
        const uint32 PartSeed = HashCombineFast(Seed,uint32(Piece.Part)*31u+Piece.Index);
        if (!PuzzleArt::InstallMusicalSurface(*Component,Piece.Mesh,PartSeed) || Component->GetMaterial(0)!=Finish)
        {
            Remove(Pending);
            return false;
        }
        Component->RegisterComponent();
        if (!Component->IsRegistered())
        {
            Remove(Pending);
            return false;
        }
    }
    Remove(Pieces);
    Pieces = MoveTemp(Pending);
    Apply(FRound(Tier).View(0.));
    return true;
}

void FArt::Apply(const FView& View)
{
    for (const FBinding& Piece : Pieces)
    {
        auto* Component = Piece.Component.Get();
        if (!Component) { continue; }
        const FPose Next = Pose(Piece.Part,Piece.Index,View);
        const bool bBehindCurtain = Piece.Part==EPart::Arches || Piece.Part==EPart::Foot || Piece.Part==EPart::Disc
            || Piece.Part==EPart::Track || Piece.Part==EPart::Check || Piece.Part==EPart::Miss
            || Piece.Part==EPart::Shutter || Piece.Part==EPart::Warning || Piece.Part==EPart::Jester;
        const bool bVisible=Next.bVisible && (!bBehindCurtain || View.CurtainOpen>0.);
        if (Next.bVisible)
        {
            const FTransform Local(Next.Rotation,Next.Location,Next.Scale);
            if (!Component->GetRelativeTransform().Equals(Local)) { Component->SetRelativeTransform(Local); }
        }
        if (Component->IsVisible()!=bVisible) { Component->SetVisibility(bVisible); }
    }
}
}
