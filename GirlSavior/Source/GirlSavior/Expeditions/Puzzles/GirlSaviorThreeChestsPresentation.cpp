#include "Expeditions/Puzzles/GirlSaviorThreeChestsPresentation.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Components/PointLightComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Puzzles/GirlSaviorThreeChestsSounds.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzlePropRecipes.h"
#include "Expeditions/Puzzles/Presentation/ThreeChestsArt.h"
#include "Expeditions/Puzzles/ThreeChestsLayout.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"

namespace GirlSavior::ThreeChests
{
constexpr float RevealDuration = 1.15f;
constexpr float GagDuration = 1.02f;
constexpr float LandingSeconds = .82f;
constexpr float PeekDuration = .62f;

static float Ease(float Begin, float End, float Time)
{
    return FMath::SmoothStep(Begin, End, Time);
}

static float PeekAngle(float Time)
{
    return 17.f * (Ease(.09f,.27f,Time) - Ease(.36f,.5f,Time));
}
}

UGirlSaviorThreeChestsPresentation::UGirlSaviorThreeChestsPresentation()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

bool UGirlSaviorThreeChestsPresentation::Install(const GirlSavior::ThreeChests::FLayout& Layout,
    const FGirlSaviorSideChallenge& Challenge, AGirlSaviorCombatEncounter& Encounter)
{
    using namespace GirlSavior::PuzzleArt;
    using namespace GirlSavior::ThreeChests;
    if (!IsRegistered() || BoundEncounter.IsValid() || Challenge.Indicators.Num() != 3 || !Challenge.Reward.IsValid())
    {
        return false;
    }
    BoundEncounter = &Encounter;
    Reward = Challenge.Reward;
    RewardHome = Layout.Reward.GetLocation();
    auto* Spill = NewObject<UPointLightComponent>(GetOwner(),NAME_None,RF_Transient);
    Spill->SetupAttachment(GetOwner()->GetRootComponent());
    Spill->SetMobility(EComponentMobility::Movable);
    Spill->SetRelativeLocation(GetOwner()->GetActorTransform().InverseTransformPosition(
        Layout.Reward.TransformPosition(FVector(49,0,127))));
    Spill->SetIntensityUnits(ELightUnits::Lumens);
    Spill->SetLightColor(FLinearColor(1.f,.64f,.30f));
    Spill->SetAttenuationRadius(261.f);
    Spill->SetSourceRadius(34.f);
    Spill->SetSpecularScale(0.f);
    Spill->SetCastShadows(false);
    Spill->SetIndirectLightingIntensity(0.f);
    Spill->SetVolumetricScatteringIntensity(0.f);
    Spill->SetVisibility(false);
    Spill->RegisterComponent();
    NicheLight = Spill;
    Sounds = LoadObject<UGirlSaviorThreeChestsSounds>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_ThreeChestsSounds.DA_ThreeChestsSounds"));
    const auto Mount = [&](USceneComponent* Parent, const FTransform& WorldTransform, FName Tag,
        int32 Part, void (*Build)(FMesh&,uint32)) -> UProceduralMeshComponent*
    {
        const uint32 Seed = CosmeticSeed(Challenge.RoomId,WorldTransform.GetLocation(),Part,Encounter.GetCampRunId());
        auto* Mesh = NewObject<UProceduralMeshComponent>(GetOwner(),NAME_None,RF_Transient);
        Mesh->SetupAttachment(Parent);
        Mesh->SetRelativeTransform(WorldTransform.GetRelativeTransform(Parent->GetComponentTransform()));
        Mesh->ComponentTags.Add(Tag);
        Configure(*Mesh);
        FMesh Geometry;
        Build(Geometry,Seed);
        if (!GirlSavior::PuzzleArt::Install(*Mesh,Geometry,Seed))
        {
            Mesh->DestroyComponent();
            return nullptr;
        }
        Mesh->RegisterComponent();
        return Mesh->IsRegistered() ? Mesh : nullptr;
    };
    auto* Root = GetOwner()->GetRootComponent();
    for (int32 Role = 0; Role < 3; ++Role)
    {
        Choices[Role] = Cast<AGirlSaviorLootCache>(Challenge.Indicators[Role].Get());
        if (!Choices[Role].IsValid() || !Mount(Root,Layout.Seats[Role],TEXT("ChestPlinth"),Role,BuildChestPlinth))
        {
            return false;
        }
    }
    if (!Mount(Root,Layout.Plate,TEXT("PuzzleChestSealPlate"),3,BuildChestCluePlate)
        || !Mount(Root,Layout.Reward,TEXT("RewardNiche"),4,BuildRewardNiche)) { return false; }
    Boot = Mount(Choices[Junk]->GetRootComponent(),Layout.Choice(Junk),TEXT("JunkBoot"),5,BuildJunkBoot);
    Eyes = Mount(Choices[Mimic]->GetRootComponent(),Layout.Choice(Mimic),TEXT("MimicEyes"),6,BuildMimicEyes);
    if (!Boot.IsValid() || !Eyes.IsValid()) { return false; }

    PulseStart = Layout.Seats[Seal].TransformPosition(FVector(60,0,0));
    auto* Surface = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/M_CapriciousFootprint.M_CapriciousFootprint"));
    FMesh Strip;
    BuildChestPulse(Strip);
    auto* Light = NewObject<UProceduralMeshComponent>(GetOwner(),NAME_None,RF_Transient);
    Light->SetupAttachment(Root);
    Configure(*Light);
    Light->SetVisibility(false);
    Light->SetCastShadow(false);
    Light->ComponentTags.Add(TEXT("ChestSealPulse"));
    if (Surface && InstallSection(*Light,Strip,Surface,0))
    {
        Light->RegisterComponent();
        Pulse = Light;
        Glow = Light->CreateDynamicMaterialInstance(0);
        if (Glow.IsValid()) { Glow->SetScalarParameterValue(TEXT("Success"),1.65f); }
    }
    else { Light->DestroyComponent(); }
    return true;
}

void UGirlSaviorThreeChestsPresentation::Project(uint8 CheckedMask, bool bSolved, bool bLive)
{
    using namespace GirlSavior::ThreeChests;
    const bool bNewJunk = (CheckedMask & (1 << Junk)) != 0;
    const bool bNewMimic = (CheckedMask & (1 << Mimic)) != 0;
    if (!bLive)
    {
        bAwaitingApproach = !bSolved && CheckedMask == 0;
        PeekSeconds = 0.f;
        bPeeking = false;
        bClaimed = false;
        JunkSeconds = MimicSeconds = GagDuration;
        SolveSeconds = RevealDuration;
        InterruptedPeekDegrees = 0.f;
    }
    else
    {
        if (bNewJunk && !bJunk) { JunkSeconds = 0.f; }
        if (bNewMimic && !bMimic) { MimicSeconds = 0.f; }
        if (bSolved && !bResolved) { SolveSeconds = 0.f; }
        if (bPeeking && (bNewMimic || bSolved))
        {
            InterruptedPeekDegrees = PeekAngle(PeekSeconds);
            bPeeking = false;
        }
    }
    bJunk = bNewJunk;
    bMimic = bNewMimic;
    bResolved = bSolved;
    if (bMimic || bResolved) { bAwaitingApproach = false; }
    PoseChoices();
    PoseReveal();
    UpdateTickRate();
}

void UGirlSaviorThreeChestsPresentation::UpdateTickRate()
{
    using namespace GirlSavior::ThreeChests;
    const bool bMoving = bPeeking || (bJunk && JunkSeconds < GagDuration)
        || (bMimic && MimicSeconds < GagDuration) || (bResolved && SolveSeconds < RevealDuration);
    SetComponentTickInterval(bMoving ? 0.f : .12f);
    SetComponentTickEnabled(bMoving || bAwaitingApproach);
}

void UGirlSaviorThreeChestsPresentation::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* TickFunction)
{
    using namespace GirlSavior::ThreeChests;
    Super::TickComponent(DeltaTime,TickType,TickFunction);
    if (!Reward.IsValid() || !Choices[Mimic].IsValid() || !Choices[Junk].IsValid() || !Choices[Seal].IsValid())
    {
        SetComponentTickEnabled(false);
        return;
    }
    if (bAwaitingApproach && BoundEncounter.IsValid())
    {
        const auto* Hero = BoundEncounter->GetHero();
        if (IsValid(Hero) && FVector::DistSquared(Hero->GetActorLocation(),Choices[Mimic]->GetActorLocation()) < FMath::Square(340.))
        {
            bAwaitingApproach = false;
            bPeeking = true;
            PeekSeconds = 0.f;
        }
        else if (!bJunk || JunkSeconds >= GagDuration) { return; }
    }
    if (bPeeking)
    {
        PeekSeconds += DeltaTime;
        bPeeking = PeekSeconds < PeekDuration;
    }
    const auto Advance = [DeltaTime](float& Time, float Limit, float CueTime)
    {
        const float Old = Time;
        Time = FMath::Min(Time + DeltaTime,Limit);
        return Old < CueTime && Time >= CueTime;
    };
    if (bJunk && Advance(JunkSeconds,GagDuration,LandingSeconds) && Sounds && Sounds->Slap)
    {
        UGameplayStatics::PlaySoundAtLocation(this,Sounds->Slap,Choices[Junk]->GetActorLocation(),.73f);
    }
    if (bMimic && Advance(MimicSeconds,GagDuration,.17f) && Sounds && Sounds->Squeak)
    {
        UGameplayStatics::PlaySoundAtLocation(this,Sounds->Squeak,Choices[Mimic]->GetActorLocation(),.56f);
    }
    if (bResolved && Advance(SolveSeconds,RevealDuration,.105f) && Sounds && Sounds->Click)
    {
        UGameplayStatics::PlaySoundAtLocation(this,Sounds->Click,Choices[Seal]->GetActorLocation(),.8f);
    }
    PoseChoices();
    PoseReveal();
    UpdateTickRate();
}

void UGirlSaviorThreeChestsPresentation::PoseChoices()
{
    using namespace GirlSavior::ThreeChests;
    if (auto* Case = Choices[Junk].Get())
    {
        Case->PosePuzzleChoice(bJunk ? 105.f * Ease(0,.29f,JunkSeconds) : 0.f);
        if (Boot.IsValid())
        {
            const float Travel = bJunk ? FMath::Clamp((JunkSeconds - .085f) / (LandingSeconds - .085f),0.f,1.f) : 0.f;
            const float Blend = Ease(0,1,Travel);
            const float Bounce = bJunk ? Ease(.82f,.89f,JunkSeconds) - Ease(.89f,1.f,JunkSeconds) : 0.f;
            const FVector Position = FMath::Lerp(FVector(36,-23,24),FVector(1,0,8),Blend)
                + FVector::UpVector * (410.f * Travel * (1.f - Travel) + Bounce * 7.f);
            const FRotator Rotation(14. - 14. * Blend + 40. * FMath::Sin(Travel * 2 * UE_PI),
                -8. - 27. * Blend - 51. * FMath::Sin(Travel * UE_PI), 15. * FMath::Sin(Travel * UE_PI));
            Boot->SetRelativeTransform(FTransform(Rotation,Position,FVector(.84 + .16 * Blend)));
        }
    }
    if (auto* Case = Choices[Mimic].Get())
    {
        const float T = MimicSeconds;
        const float Jump = Ease(.04f,.32f,T) - Ease(.49f,.81f,T);
        const float Feet = bMimic ? Ease(.02f,.21f,T) : 0.f;
        float Lift = bMimic ? 8 * Feet + 17 * Jump - 3 * (Ease(.72f,.81f,T) - Ease(.81f,1.f,T)) : 0.f;
        float Angle = bMimic ? 13 * Feet + 27 * Jump + InterruptedPeekDegrees * (1 - Ease(0,.2f,T)) : 0.f;
        if (bPeeking)
        {
            Angle = PeekAngle(PeekSeconds);
            Lift = -3 * (Ease(0,.1f,PeekSeconds) - Ease(.1f,.24f,PeekSeconds));
        }
        else if (bResolved && !bMimic)
        {
            Lift = 5 * (Ease(.1f,.24f,SolveSeconds) - Ease(.24f,.39f,SolveSeconds));
            Angle = InterruptedPeekDegrees * (1 - Ease(0,.13f,SolveSeconds));
        }
        Case->PosePuzzleChoice(Angle,Lift,Feet + (bMimic ? .67f * Jump : 0.f));
        if (Eyes.IsValid())
        {
            Eyes->SetVisibility(Angle > 7.f);
            Eyes->SetRelativeLocation(FVector(0, bMimic ? 3 * Jump : 0, Lift));
        }
    }
    if (auto* Case = Choices[Seal].Get())
    {
        Case->PosePuzzleChoice(bResolved ? 105 * Ease(.12f,.46f,SolveSeconds) : 0.f,
            0,0,bResolved ? Ease(0,.12f,SolveSeconds) : 0.f);
    }
}

void UGirlSaviorThreeChestsPresentation::FinishRewardSlide()
{
    bClaimed = true;
    PoseReveal();
}

void UGirlSaviorThreeChestsPresentation::PoseReveal()
{
    using namespace GirlSavior::ThreeChests;
    if (!Reward.IsValid()) { return; }
    const float T = bClaimed ? RevealDuration : SolveSeconds;
    const bool bTravelling = bResolved && T > .14f && T < .74f && Glow.IsValid();
    if (Pulse.IsValid())
    {
        Pulse->SetVisibility(bTravelling);
        if (bTravelling)
        {
            const FVector Delta = RewardHome - PulseStart;
            const float Progress = Ease(.14f,.74f,T);
            const float Opacity = Ease(.14f,.24f,T) * (1 - Ease(.61f,.74f,T));
            const float Length = FMath::Min(215.f,float(Delta.Size()));
            const FVector Direction = Delta.GetSafeNormal();
            Pulse->SetWorldTransform(FTransform(Direction.Rotation(),
                PulseStart + (Delta - Direction * Length) * Progress + FVector(0,0,3),
                FVector(Length / 100.f,1.55f * Opacity,1)));
            Glow->SetScalarParameterValue(TEXT("Visibility"),Opacity);
        }
    }
    const float Slide = bResolved ? Ease(.61f,RevealDuration,T) : 1.f;
    if (NicheLight.IsValid())
    {
        const float Intensity = bResolved && !bClaimed ? 132.f * Ease(.44f,.78f,T) : 0.f;
        NicheLight->SetIntensity(Intensity);
        NicheLight->SetVisibility(Intensity > 0);
    }
    Reward->SetActorLocation(RewardHome - Reward->GetActorForwardVector() * (95 * (1 - Slide)));
    Reward->SetActorHiddenInGame(!bResolved || T < .58f);
}
