#include "Expeditions/Puzzles/GirlSaviorMirrorBoard.h"

#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Puzzles/Presentation/MirrorArt.h"
#include "Expeditions/Puzzles/Presentation/ThreeChestsArt.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"

namespace GirlSavior::Mirrors
{
constexpr double BeamHeight = 100.;
const FRotator Facing(0, 180, 0);
const FLinearColor Gold(1.f,.52f,.14f);
const FLinearColor Ice(.24f,.56f,1.f);

FLinearColor LightColor(ESign Sign)
{
    return Sign == ESign::Triangle ? Ice : Gold;
}

UMaterialInstanceConstant* Finish(const TCHAR* Name)
{
    const FString Path = FString::Printf(TEXT("/Game/Art/Materials/Expeditions/Puzzles/MI_Mirror%s.MI_Mirror%s"), Name, Name);
    return LoadObject<UMaterialInstanceConstant>(nullptr, *Path);
}

void SetShown(TWeakObjectPtr<USceneComponent> Part, bool bVisible)
{
    if (Part.IsValid()) { Part->SetVisibility(bVisible); }
}

float Ease(float T)
{
    return T*T*(3.f-2.f*T);
}
}

AGirlSaviorMirrorBoard::AGirlSaviorMirrorBoard()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Board")));
    SetActorEnableCollision(false);
}

bool AGirlSaviorMirrorBoard::Install(int32 InTier, int32 LayoutSeed, FName Room, AGirlSaviorLootCache& Cache)
{
    using namespace GirlSavior::PuzzleArt;
    using namespace GirlSavior::Mirrors;
    if (Tier || !IsValidPose(InTier, 0)) { return false; }
    const double Started = FPlatformTime::Seconds();
    auto* Surface = Finish(TEXT("Surface"));
    auto* Silver = Finish(TEXT("Silver"));
    auto* Beam = Finish(TEXT("Beam"));
    auto* Cue = Finish(TEXT("Cue"));
    Click = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Expeditions/Puzzles/SW_ThreeChests_Click.SW_ThreeChests_Click"));
    Chime = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Expeditions/Puzzles/SW_PlatesSolved.SW_PlatesSolved"));
    if (!Surface || !Silver || !Beam || !Cue || !Click || !Chime) { return false; }

    Tier = InTier;
    this->Reward = &Cache;
    const auto At = [this](ENode Node) { return Anchor(Tier, Node); };
    const auto Seed = [&](ENode Node)
    {
        return HashCombineFast(CosmeticSeed(Room, At(Node), int32(Node)), uint32(LayoutSeed));
    };
    bool bReady = true;
    int32 Sections = 0, Triangles = 0;
    const auto Mount = [&](const FMesh& Mesh, UMaterialInterface* Material, FVector Location,
        FRotator Rotation = FRotator::ZeroRotator, uint32 PartSeed = 0, USceneComponent* Parent = nullptr)
        -> UProceduralMeshComponent*
    {
        auto* Part = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
        Part->SetupAttachment(Parent ? Parent : GetRootComponent());
        Part->SetRelativeLocationAndRotation(Location, Rotation);
        if (!InstallMirrorArt(*Part, Mesh, Material, PartSeed))
        {
            UE_LOG(LogTemp, Error, TEXT("Mirror section %d rejected at %s (%s)"), Sections, *Location.ToString(), *GetNameSafe(Material));
            bReady = false;
            Part->DestroyComponent();
            return nullptr;
        }
        Part->RegisterComponent();
        bReady &= Part->IsRegistered();
        ++Sections;
        Triangles += Mesh.Indices.Num()/3;
        return Part;
    };
    const auto Tint = [&](FLinearColor Color)
    {
        auto* Light = UMaterialInstanceDynamic::Create(Cue, this);
        Light->SetVectorParameterValue(TEXT("Tint"), Color);
        return Light;
    };
    auto* Enamel = Tint({.012f,.008f,.016f});
    auto* Amber = Tint(Gold*1.6f);
    auto* Blue = Tint(Ice*1.6f);
    const auto Fixture = [&](ENode Node, const FMesh& Mesh)
    {
        return Mount(Mesh, Surface, At(Node), Facing, Seed(Node));
    };
    for (int32 Index = 0; Index < FrameCount(Tier); ++Index)
    {
        const ENode Node = static_cast<ENode>(Index);
        TArray<float, TInlineAllocator<3>> Yaws;
        for (int32 Angle = 0; Angle < DetentCount(Tier, Index); ++Angle) { Yaws.Add(FrameYaw(Tier, Index, Angle)); }
        Mount(BuildMirrorBase(Seed(Node), Yaws), Surface, At(Node), FRotator::ZeroRotator, Seed(Node));
        auto* Pivot = Fixture(Node, BuildMirrorFrame(Seed(Node)));
        if (!Pivot) { return false; }
        Frames[Index].Pivot = Pivot;
        Frames[Index].Rim = Tint(Gold);
        Frames[Index].Latch = Mount(BuildMirrorLatch(), Frames[Index].Rim.Get(), At(Node));
        Mount(BuildMirrorGlass(), Silver, FVector::ZeroVector, FRotator::ZeroRotator, 0, Pivot);
        Mount(BuildMirrorRim(), Frames[Index].Rim.Get(), FVector::ZeroVector, FRotator::ZeroRotator, 0, Pivot);
        Mount(BuildMirrorPointer(), Amber, FVector::ZeroVector, FRotator::ZeroRotator, 0, Pivot);
    }
    const bool bDual = Tier == 3;
    const FVector Chest = At(ENode::Reward);
    RewardHome = GetActorTransform().TransformPosition(Chest);
    Cache.SetActorLocationAndRotation(RewardHome, GetActorTransform().TransformRotation(Facing.Quaternion()));
    FMesh Niche;
    BuildRewardNiche(Niche, Seed(ENode::Reward));
    Fixture(ENode::Reward, Niche);
    const auto Spill = [&](FVector Where, FLinearColor Color, float Lumens, float Radius)
    {
        auto* Light = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
        Light->SetupAttachment(GetRootComponent());
        Light->SetRelativeLocation(Where);
        Light->SetIntensityUnits(ELightUnits::Lumens);
        Light->SetIntensity(Lumens);
        Light->SetLightColor(Color);
        Light->SetAttenuationRadius(Radius);
        Light->SetSourceRadius(30.f);
        Light->SetCastShadows(false);
        Light->SetIndirectLightingIntensity(0.f);
        Light->SetVolumetricScatteringIntensity(0.f);
        Light->RegisterComponent();
        return Light;
    };
    NicheLight = Spill(Chest + FVector(-90,0,146), Gold, 210, 305);
    for (int32 Index = 0; Index <= int32(bDual); ++Index)
    {
        const bool bTriangle = Index == 1;
        const ENode Source = bTriangle ? ENode::TriangleLamp : ENode::CircleLamp;
        const ENode Target = bTriangle ? ENode::Bottom : ENode::Top;
        auto* Glow = bTriangle ? Blue : Amber;
        Fixture(Source, BuildMirrorLamp(Seed(Source), bDual));
        if (bDual) { Mount(BuildMirrorSignBacking(EMirrorSignBacking::Lamp), Enamel, At(Source), Facing); }
        Mount(BuildMirrorLampCore(bDual, bTriangle), Glow, At(Source), Facing);
        Spill(At(Source)+FVector(-50,bTriangle ? -55. : 55.,122), bTriangle ? Ice : Gold, 170, 335);
        Fixture(Target, BuildMirrorReceiver(Seed(Target)));
        Mount(BuildMirrorSignBacking(EMirrorSignBacking::Receiver), Enamel, At(Target), Facing);
        Mount(BuildMirrorRequiredSign(bTriangle), Glow, At(Target), Facing);
        auto& Socket = Sockets[Index];
        Socket.Circle = Mount(BuildMirrorIncomingSign(false), Amber, At(Target), Facing);
        if (bDual)
        {
            Socket.Triangle = Mount(BuildMirrorIncomingSign(true), Blue, At(Target), Facing);
            Socket.Cross = Mount(BuildMirrorMismatch(), Tint({1.f,.28f,.1f}), At(Target), Facing);
        }
        Socket.Fill = Mount(BuildMirrorFill(bTriangle), Glow, At(Target), Facing);
        const FVector Link = Chest - At(Target);
        Socket.Guide = Mount(BuildMirrorGuide(Link.Size(), true), Glow, At(Target), Link.Rotation());
    }
    Fixture(ENode::Dummy, BuildMirrorDummyBase(Seed(ENode::Dummy)));
    Straw = Mount(BuildMirrorDummy(Seed(ENode::Dummy)), Surface, At(ENode::Dummy)+FVector(0,0,MirrorDummyPivotZCm), Facing, Seed(ENode::Dummy));
    Fixture(ENode::Vase, BuildMirrorVase(Seed(ENode::Vase)));
    Dust = Mount(BuildMirrorDust(Seed(ENode::Vase)), Tint({.86f,.64f,.38f}), At(ENode::Vase)+FVector(0,0,MirrorVaseLipZCm));
    if (Tier == 2) { Fixture(ENode::Absorber, BuildMirrorPlate(Seed(ENode::Absorber))); }
    Fixture(ENode::Reset, BuildMirrorReset(Seed(ENode::Reset)));
    Mount(BuildMirrorSignBacking(EMirrorSignBacking::Reset), Enamel, At(ENode::Reset), Facing);
    BlockMark = Mount(BuildMirrorMismatch(), Tint({1.f,.29f,.08f}), At(ENode::A), Facing);
    ResetMark = Mount(BuildMirrorRewind(), Tint({.64f,.48f,.26f}), At(ENode::Reset), Facing);

    // Deduplicate shared legs across poses. Only visibility and intensity change during play.
    for (int32 Index = 0; Index < (Tier == 2 ? 3 : 2); ++Index)
    {
        const auto Target = Index == 0 ? ENode::Dummy : Index == 1 ? ENode::Vase : ENode::Absorber;
        DecoyLights[Index] = Spill(At(Target) + FVector(-74,0,124), Gold, 0, 187);
    }
    auto* Inlay = Tint({.20f,.119f,.054f});
    for (uint8 Pose = 0; Pose < 8; ++Pose)
    {
        const FOptics Projection = GirlSavior::Mirrors::Trace(Tier, Pose);
        for (const GirlSavior::Mirrors::FRay& Ray : Projection.Rays)
        {
            if (Paths.ContainsByPredicate([&](const FPath& Path) { return Path.Ray == Ray; })) { continue; }
            const FVector Span = At(Ray.To) - At(Ray.From);
            if (!Paths.ContainsByPredicate([&](const FPath& Path) { return Path.Ray.From == Ray.From && Path.Ray.To == Ray.To; }))
            {
                Mount(BuildMirrorGuide(Span.Size(), false), Inlay, At(Ray.From), Span.Rotation());
            }
            auto& Path = Paths.AddDefaulted_GetRef();
            Path.Ray = Ray;
            auto* Light = UMaterialInstanceDynamic::Create(Beam, this);
            const FVector Axis = GetActorTransform().TransformVectorNoScale(Span.GetSafeNormal());
            Light->SetVectorParameterValue(TEXT("Axis"), FLinearColor(Axis.X, Axis.Y, Axis.Z));
            Light->SetScalarParameterValue(TEXT("Focus"), Ray.bFocused ? 1.f : 0.f);
            Path.Light = Light;
            const FVector Start = At(Ray.From) + FVector(0,0,BeamHeight);
            Path.Shaft = Mount(BuildMirrorBeam(Span.Size(), 8., Ray.bFocused ? 8. : 47.), Light, Start, Span.Rotation());
            if (bDual)
            {
                const bool bTriangle = Ray.Sign == ESign::Triangle;
                Path.Bead = Mount(BuildMirrorBead(bTriangle), bTriangle ? Blue : Amber, Start + Span*.5, Facing);
            }
        }
    }
    UE_LOG(LogTemp, Display, TEXT("GS53_BOARD tier=%d triangles=%d sections=%d setup_ms=%.3f"), Tier, Triangles,
        Sections, (FPlatformTime::Seconds()-Started)*1000.);
    if (bReady) { Project(0, false); }
    return bReady;
}

void AGirlSaviorMirrorBoard::Project(uint8 Pose, bool bLive, int32 Action)
{
    using namespace GirlSavior::Mirrors;
    if (!Reward.IsValid() || !IsValidPose(Tier, Pose)) { return; }
    const FOptics Projection = GirlSavior::Mirrors::Trace(Tier, Pose);
    const bool bReset = Action == FrameCount(Tier);
    const bool bHitVase = Projection.Hits(ENode::Vase);
    const bool bWasLit = GirlSavior::Mirrors::Trace(Tier, CurrentPose).Hits(ENode::Vase);
    const bool bHitDummy = Projection.Hits(ENode::Dummy);
    for (int32 Index = 0; Index < FrameCount(Tier); ++Index)
    {
        auto& Frame = Frames[Index];
        const float Yaw = FrameYaw(Tier, Index, Detent(Tier, Pose, Index));
        if (bLive && Frame.TargetYaw == Yaw) { continue; }
        Frame.StartYaw = Frame.Pivot->GetRelativeRotation().Yaw;
        Frame.TargetYaw = Yaw;
        Frame.Travel = bLive ? 0.f : 1.f;
        if (Action == INDEX_NONE) { Action = Index; }
    }
    for (auto& Path : Paths)
    {
        Path.bActive = Projection.Rays.Contains(Path.Ray);
        if (!bLive) { Path.Brightness = Path.bActive ? 1.f : 0.f; }
        SetShown(Path.Bead, Path.bActive);
    }
    for (int32 Index = 0; Index < (Tier == 3 ? 2 : 1); ++Index)
    {
        const auto& Socket = Sockets[Index];
        const ESign Incoming = Index ? Projection.Bottom : Projection.Top;
        const bool bMatch = Incoming == (Index ? ESign::Triangle : ESign::Circle);
        SetShown(Socket.Circle, Incoming == ESign::Circle);
        SetShown(Socket.Triangle, Incoming == ESign::Triangle);
        SetShown(Socket.Cross, Incoming != ESign::None && !bMatch);
        SetShown(Socket.Fill, bMatch);
    }
    for (int32 Index = 0; Index < 3; ++Index)
    {
        if (!DecoyLights[Index].IsValid()) { continue; }
        const auto Target = Index == 0 ? ENode::Dummy : Index == 1 ? ENode::Vase : ENode::Absorber;
        const auto* Leg = Projection.Rays.FindByPredicate([Target](const auto& Ray) { return Ray.To == Target; });
        bContact[Index] = Leg != nullptr;
        if (Leg) { DecoyLights[Index]->SetLightColor(LightColor(Leg->Sign)); }
        if (!bLive) { Contact[Index] = Leg ? 1.f : 0.f; }
    }
    BlockPulse = 1.f;
    CurrentPose = Pose;
    bSolved = Projection.IsSolved(Tier);
    Reveal = bLive && bSolved ? 0.f : 1.f;
    if (!bLive || bReset)
    {
        Duck = Puff = ResetPulse = 1.f;
        if (!bLive) { NextPuffSeconds = 0; StopSounds(); }
    }
    if (bLive)
    {
        if (bReset) { ResetPulse = 0; }
        if (bHitDummy && !bDummyLit) { Duck = 0; }
        const double Now = GetWorld()->GetTimeSeconds();
        if (bHitVase && !bWasLit && Now >= NextPuffSeconds)
        {
            Puff = 0;
            NextPuffSeconds = Now + 1.15;
        }
        const FVector Origin = GetActorTransform().TransformPosition(Anchor(Tier, ActionNode(Tier, Action)) + FVector(0,0,85));
        if (ClickVoice.IsValid()) { ClickVoice->Stop(); }
        ClickVoice = UGameplayStatics::SpawnSoundAtLocation(this, Click, Origin, FRotator::ZeroRotator, .59f, bReset ? .74f : 1.18f);
        if (bSolved)
        {
            ChimeVoice = UGameplayStatics::SpawnSoundAtLocation(this, Chime, RewardHome, FRotator::ZeroRotator, .77f, .92f);
        }
    }
    bDummyLit = bHitDummy;
    SetShown(ResetMark, !bSolved);
    SetClaimed(false);
    ApplyMotion(0.f);
}

void AGirlSaviorMirrorBoard::ShowBlockedAction(int32 Action)
{
    using namespace GirlSavior::Mirrors;
    if (bSolved || !BlockMark.IsValid() || Action < 0 || Action > FrameCount(Tier)) { return; }
    BlockMark->SetRelativeLocation(Anchor(Tier, ActionNode(Tier,Action)) + FVector(-20,0,74));
    BlockPulse = 0.f;
    ApplyMotion(0.f);
}

void AGirlSaviorMirrorBoard::SetClaimed(bool bClaimed)
{
    using namespace GirlSavior::Mirrors;
    bClaimedAlready = bClaimed;
    const bool bGuide = bSolved && !bClaimed;
    SetShown(NicheLight, bGuide);
    for (const auto& Socket : Sockets) { SetShown(Socket.Guide, bGuide); }
}

void AGirlSaviorMirrorBoard::StopSounds()
{
    if (ClickVoice.IsValid()) { ClickVoice->Stop(); }
    if (ChimeVoice.IsValid()) { ChimeVoice->Stop(); }
    ClickVoice.Reset();
    ChimeVoice.Reset();
}

void AGirlSaviorMirrorBoard::EndPlay(const EEndPlayReason::Type Reason)
{
    StopSounds();
    Super::EndPlay(Reason);
}

void AGirlSaviorMirrorBoard::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Reward.IsValid()) { SetActorTickEnabled(false); return; }
    ApplyMotion(DeltaSeconds);
}

void AGirlSaviorMirrorBoard::ApplyMotion(float Seconds)
{
    using namespace GirlSavior::Mirrors;
    bool bMoving = false;
    const auto Advance = [&](float& Progress, float Duration)
    {
        Progress = FMath::Min(1.f, Progress + Seconds/Duration);
        bMoving |= Progress < 1.f;
    };
    Advance(Reveal, .85f);
    Advance(Puff, .62f);
    Advance(Duck, .47f);
    Advance(ResetPulse, .34f);
    Advance(BlockPulse, .56f);
    SetShown(BlockMark, BlockPulse < 1.f);
    if (BlockPulse < 1.f)
    {
        BlockMark->SetRelativeScale3D(FVector(1.f+ .15f*FMath::Square(FMath::Sin(PI*BlockPulse))));
    }
    const float Crest = FMath::Square(FMath::Sin(PI*Reveal));
    for (int32 Index = 0; Index < FrameCount(Tier); ++Index)
    {
        auto& Frame = Frames[Index];
        Advance(Frame.Travel, .235f);
        const float Yaw = Frame.StartYaw + FMath::FindDeltaAngleDegrees(Frame.StartYaw, Frame.TargetYaw)*Ease(Frame.Travel);
        Frame.Pivot->SetRelativeRotation(FRotator(0,Yaw,0));
        const float Flash = FMath::Square(FMath::Sin(PI*Frame.Travel));
        SetShown(Frame.Latch, bSolved);
        if (bSolved)
        {
            Frame.Latch->SetRelativeScale3D(FVector(.79f+.21f*Ease(FMath::Min(1.f,Reveal*2.f))+.075f*Crest));
        }
        Frame.Rim->SetVectorParameterValue(TEXT("Tint"), bSolved
            ? FLinearColor(1.f,.78f,.37f)*(1.55f+2.25f*Crest) : Gold*(.105f+Flash));
    }
    for (auto& Path : Paths)
    {
        const float Target = Path.bActive ? 1.f : 0.f;
        Path.Brightness = FMath::FInterpConstantTo(Path.Brightness, Target, Seconds, 8.f);
        bMoving |= Path.Brightness != Target;
        SetShown(Path.Shaft, Path.Brightness > 0.f);
        Path.Light->SetVectorParameterValue(TEXT("Tint"), LightColor(Path.Ray.Sign)*Ease(Path.Brightness)*(1.f+.42f*Crest));
    }
    for (int32 Index = 0; Index < 3; ++Index)
    {
        if (!DecoyLights[Index].IsValid()) { continue; }
        const float Goal = bContact[Index] ? 1.f : 0.f;
        Contact[Index] = FMath::FInterpConstantTo(Contact[Index], Goal, Seconds, 5.f);
        bMoving |= Contact[Index] != Goal;
        DecoyLights[Index]->SetIntensity(88.f*Ease(Contact[Index]));
        DecoyLights[Index]->SetVisibility(Contact[Index] > 0.f);
    }
    Straw->SetRelativeRotation(FRotator((bDummyLit ? -13.f : 0.f) - 25.f*FMath::Square(FMath::Sin(PI*Duck)),180,0));
    SetShown(Dust, Puff < 1.f);
    Dust->SetRelativeLocation(Anchor(Tier, ENode::Vase) + FVector(0,0,GirlSavior::PuzzleArt::MirrorVaseLipZCm+51*Ease(Puff)));
    Dust->SetRelativeScale3D(FVector(.12f+1.23f*FMath::Sin(PI*Puff)));
    const FVector DialCentre(0,0,80);
    const FQuat Spin(FVector(.819152,0,.573576).GetSafeNormal(), -.58*FMath::Sin(PI*ResetPulse));
    ResetMark->SetRelativeLocationAndRotation(Anchor(Tier, ENode::Reset)
        + Facing.RotateVector(DialCentre - Spin.RotateVector(DialCentre)), Facing.Quaternion()*Spin);
    if (bSolved)
    {
        Reward->SetActorLocation(RewardHome - Reward->GetActorForwardVector()*(95.*(1.-Ease(Reveal))));
        if (!bClaimedAlready) { NicheLight->SetIntensity(210.f+150.f*Crest); }
    }
    SetActorTickEnabled(bMoving);
}
