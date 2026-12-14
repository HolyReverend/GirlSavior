#include "Expeditions/GirlSaviorExpeditionCampfire.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Expeditions/Campfire/GirlSaviorCampfireRecipe.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorCampfire, Log, All);

namespace
{
constexpr double HearthFloorOffsetCm = -90.;

void ConfigureCampfireMesh(UStaticMeshComponent& Mesh)
{
    Mesh.SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh.SetGenerateOverlapEvents(false);
    Mesh.SetCanEverAffectNavigation(false);
    Mesh.SetCastShadow(false);
}
}

AGirlSaviorExpeditionCampfire::AGirlSaviorExpeditionCampfire()
{
    InteractionKind = EGirlSaviorExpeditionInteractionKind::Campfire;

    HearthSurface = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("HearthSurface"));
    HearthSurface->SetupAttachment(GetRootComponent());
    GirlSavior::PuzzleArt::Configure(*HearthSurface);
    HearthSurface->SetRelativeLocation(FVector(0,0,HearthFloorOffsetCm));

    HearthLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("HearthLight"));
    HearthLight->SetupAttachment(GetRootComponent());
    HearthLight->SetMobility(EComponentMobility::Movable);
    HearthLight->SetRelativeLocation(FVector(0, 0, 42));
    HearthLight->SetIntensityUnits(ELightUnits::Lumens);
    HearthLight->SetIntensity(1200.f);
    HearthLight->SetAttenuationRadius(650.f);
    HearthLight->SetLightColor(FLinearColor(1.f, 0.49f, 0.20f));
    HearthLight->SetSourceRadius(14.f);
    HearthLight->SetVisibility(false);

    FlameVisual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlameVisual"));
    FlameVisual->SetupAttachment(GetRootComponent());
    FlameVisual->SetMobility(EComponentMobility::Movable);
    ConfigureCampfireMesh(*FlameVisual);
    FlameVisual->SetVisibility(false);

    WarningAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("WarningAudio"));
    WarningAudio->SetupAttachment(GetRootComponent());
    WarningAudio->bAutoActivate = false;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> StripMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    for (const FName Name : {FName(TEXT("WardNorth")), FName(TEXT("WardSouth")),
        FName(TEXT("WardEast")), FName(TEXT("WardWest"))})
    {
        auto* Strip = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Strip->SetupAttachment(GetRootComponent());
        Strip->SetMobility(EComponentMobility::Movable);
        Strip->SetStaticMesh(StripMesh.Object);
        ConfigureCampfireMesh(*Strip);
        Strip->SetVisibility(false);
        WardOutline.Add(Strip);
    }
}

void AGirlSaviorExpeditionCampfire::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    // Another actor's BeginPlay can already bind and restore this hearth.
    FullLightIntensity = HearthLight->Intensity;
    FullFlameScale = FlameVisual->GetRelativeScale3D();
    if (WardOutlineMaterial)
    {
        for (UStaticMeshComponent* Strip : WardOutline)
        {
            Strip->SetMaterial(0, WardOutlineMaterial);
        }
    }
    StopBurnPresentation();
}

bool AGirlSaviorExpeditionCampfire::InstallHearthFuel(uint32 Seed, bool bSpent, UMaterialInterface* Surface)
{
    const double Start = FPlatformTime::Seconds();
    GirlSavior::PuzzleArt::FMesh Mesh;
    GirlSavior::CampfireArt::BuildHearth(Mesh, Seed, bSpent);
    if (!GirlSavior::PuzzleArt::InstallSection(*HearthSurface, Mesh, Surface, static_cast<float>(Seed % 65521u)))
    {
        UE_LOG(LogGirlSaviorCampfire, Warning, TEXT("Failed to install hearth for %s"), *SourceId.ToString());
        return false;
    }
    HearthSeed = Seed;
    bSpentFuel = bSpent;
    UE_LOG(LogGirlSaviorCampfire, Log, TEXT("Hearth v1 %s seed=%u spent=%d triangles=%d buildAndUploadMs=%.3f"),
        *SourceId.ToString(), Seed, bSpent, Mesh.Indices.Num()/3, (FPlatformTime::Seconds()-Start)*1000.);
    return true;
}

void AGirlSaviorExpeditionCampfire::PrepareHearthVisual()
{
    const uint32 Seed = GirlSavior::PuzzleArt::CosmeticSeed(SourceId, GetActorLocation(), 1, BoundRunId);
    const bool bSpent = Phase == EGirlSaviorCampfirePhase::Spent;
    if (bGeneratedHearth && Seed == HearthSeed && bSpent == bSpentFuel) { return; }

    auto* Surface = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Campfire/M_AbyssHearth.M_AbyssHearth"));
    auto* Fire = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Campfire/M_AbyssFlame.M_AbyssFlame"));
    auto* Outline = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Campfire/M_AbyssWard.M_AbyssWard"));
    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!Surface || !Fire || !Outline || !Plane || !InstallHearthFuel(Seed, bSpent, Surface)) { return; }

    bGeneratedHearth = true;
    VisualMesh->SetVisibility(false);
    VisualMesh->SetCastShadow(false);
    FlameVisual->SetStaticMesh(Plane);
    FlameVisual->SetMaterial(0, Fire);
    FlameVisual->SetCustomPrimitiveDataFloat(0, static_cast<float>(Seed % 65521u));
    FlameVisual->SetRelativeLocation(FVector(0,0,HearthFloorOffsetCm + 73. + 86.));
    // The camera has a fixed world yaw, including in rotated rooms.
    FlameVisual->SetWorldRotation(FRotationMatrix::MakeFromXY(FVector(-1,1,0), FVector::UpVector).ToQuat());
    FullFlameScale = FVector(1.32,1.72,1.);
    FlameVisual->SetRelativeScale3D(FullFlameScale);
    // Keep the bowl from projecting a wide, hard shadow around the entire plinth.
    HearthLight->SetRelativeLocation(FVector(0, 0, HearthFloorOffsetCm + 166.));
    HearthLight->SetSourceRadius(34.f);
    for (UStaticMeshComponent* Strip : WardOutline)
    {
        Strip->SetStaticMesh(Plane);
        Strip->SetMaterial(0, Outline);
    }
}

void AGirlSaviorExpeditionCampfire::SetFireHeat(float Heat)
{
    if (bGeneratedHearth)
    {
        HearthSurface->SetCustomPrimitiveDataFloat(1, Heat);
        FlameVisual->SetCustomPrimitiveDataFloat(1, Heat);
    }
    else
    {
        FlameVisual->SetRelativeScale3D(FullFlameScale * FMath::Max(Heat, .05f));
    }
}

void AGirlSaviorExpeditionCampfire::StartBurnPresentation(const AGirlSaviorSafeArea& Ward)
{
    HearthLight->SetIntensity(FullLightIntensity);
    HearthLight->SetVisibility(true);
    SetFireHeat(1.f);
    FlameVisual->SetVisibility(true);

    const auto& Box = *Ward.SafeVolume;
    const FTransform& Transform = Box.GetComponentTransform();
    const FVector Extent = Box.GetScaledBoxExtent();
    // Generated wards extend below the floor. Their vertical half extent is unrelated to the floor height.
    const double FloorZ = GetActorLocation().Z + HearthFloorOffsetCm + WardOutlineLiftCm;
    for (int32 Index = 0; Index < WardOutline.Num(); ++Index)
    {
        const bool bRunsAlongX = Index < 2;
        const double Side = Index % 2 == 0 ? 1.0 : -1.0;
        FVector Center = Transform.TransformPositionNoScale(
            FVector(bRunsAlongX ? 0.0 : Side * Extent.X, bRunsAlongX ? Side * Extent.Y : 0.0, 0.));
        Center.Z = FloorZ;
        const double LengthCm = 2. * (bRunsAlongX ? Extent.X : Extent.Y) + (bGeneratedHearth ? 3. : 9.);
        const FQuat Rotation = Transform.GetRotation() * FQuat(FVector::UpVector, bRunsAlongX ? 0. : UE_HALF_PI);
        const FVector Dimensions(LengthCm, bGeneratedHearth ? 36. : 9., bGeneratedHearth ? 100. : 2.);
        auto& Strip = *WardOutline[Index];
        Strip.SetWorldTransform(FTransform(Rotation, Center, Dimensions / 100.));
        if (bGeneratedHearth) { Strip.SetCustomPrimitiveDataFloat(0, LengthCm); }
        Strip.SetVisibility(true);
    }
}

void AGirlSaviorExpeditionCampfire::StopBurnPresentation()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(FadePresentationTimer);
    }
    HearthLight->SetVisibility(false);
    FlameVisual->SetVisibility(false);
    if (bGeneratedHearth)
    {
        SetFireHeat(0.f);
        if (Phase == EGirlSaviorCampfirePhase::Spent && !bSpentFuel && !IsActorBeingDestroyed()
            && GetWorld() && !GetWorld()->bIsTearingDown)
        {
            InstallHearthFuel(HearthSeed, true, HearthSurface->GetMaterial(0));
        }
    }
    for (UStaticMeshComponent* Strip : WardOutline)
    {
        Strip->SetVisibility(false);
    }
    WarningAudio->Stop();
}

void AGirlSaviorExpeditionCampfire::UpdateFadePresentation()
{
    const float Fraction = FMath::Clamp(static_cast<float>(GetRemainingBurnSeconds()) / FadeWarningSeconds, 0.f, 1.f);
    HearthLight->SetIntensity(FullLightIntensity * Fraction);
    SetFireHeat(Fraction);
}

bool AGirlSaviorExpeditionCampfire::HasValidAuthoredSetup(const AGirlSaviorCombatEncounter& Encounter) const
{
    if (SourceId.IsNone() || !IsValid(InteractionVolume) || !IsValid(Boundary)
        || Boundary == Encounter.SafeArea || Boundary->GetWorld() != GetWorld() || Boundary->bStartsActive
        || !IsValid(Boundary->SafeVolume) || !Boundary->SafeVolume->IsQueryCollisionEnabled()
        || Boundary->SafeVolume->GetScaledBoxExtent().GetMin() <= 0.0
        || !FMath::IsFinite(BurnDurationSeconds) || !FMath::IsFinite(FadeWarningSeconds)
        || FadeWarningSeconds <= 0.f || FadeWarningSeconds >= BurnDurationSeconds || EgressAnchors.IsEmpty())
    {
        return false;
    }

    const FVector Extent = InteractionVolume->GetUnscaledBoxExtent();
    const FTransform& Transform = InteractionVolume->GetComponentTransform();
    for (int32 CornerIndex = 0; CornerIndex < 8; ++CornerIndex)
    {
        const FVector Corner = Transform.TransformPosition(FVector((CornerIndex & 1) ? Extent.X : -Extent.X,
            (CornerIndex & 2) ? Extent.Y : -Extent.Y, (CornerIndex & 4) ? Extent.Z : -Extent.Z));
        if (!Boundary->IntersectsSegment(Corner, Corner))
        {
            return false;
        }
    }
    TSet<const AActor*> UniqueAnchors;
    for (const AActor* Anchor : EgressAnchors)
    {
        if (!IsValid(Anchor) || Anchor->GetWorld() != GetWorld() || Anchor->GetActorLocation().ContainsNaN()
            || Anchor == this || Anchor == Boundary || UniqueAnchors.Contains(Anchor)
            || Boundary->IntersectsSegment(Anchor->GetActorLocation(), Anchor->GetActorLocation()))
        {
            return false;
        }
        UniqueAnchors.Add(Anchor);
    }
    return true;
}

void AGirlSaviorExpeditionCampfire::BindToEncounter(AGirlSaviorCombatEncounter& Encounter)
{
    BoundEncounter = &Encounter;
    BoundBoundary = Boundary;
    BoundRunId = Encounter.GetCampRunId();
    PrepareHearthVisual();
    Boundary->OnEndPlay.AddUniqueDynamic(this, &ThisClass::HandleBoundaryEndPlay);
}

bool AGirlSaviorExpeditionCampfire::IsBoundToCurrentRun(const AGirlSaviorCombatEncounter& Encounter) const
{
    return BoundEncounter.Get() == &Encounter && Encounter.GetWorld() == GetWorld()
        && BoundRunId.IsValid() && BoundRunId == Encounter.GetCampRunId();
}

bool AGirlSaviorExpeditionCampfire::CanIgnite(const AGirlSaviorCombatEncounter& Encounter) const
{
    const auto* Ward = BoundBoundary.Get();
    return Phase == EGirlSaviorCampfirePhase::Unlit && IsBoundToCurrentRun(Encounter) && Ward && IsValid(Ward->SafeVolume)
        && !Ward->IsProtectionActive() && Encounter.GetRunState() == EGirlSaviorRunState::Active
        && !Encounter.GetActiveCampfireBoundary() && !GetWorld()->IsPaused();
}

bool AGirlSaviorExpeditionCampfire::IsHeroInsideBoundary(const AGirlSaviorCharacter& Hero) const
{
    const auto* Ward = BoundBoundary.Get();
    return Ward && IsValid(Ward->SafeVolume) && Ward->IntersectsCapsule(Hero);
}

bool AGirlSaviorExpeditionCampfire::TryIgnite(AGirlSaviorCombatEncounter& Encounter)
{
    const auto* Hero = Encounter.GetHero();
    if (!CanIgnite(Encounter) || !IsValid(Hero) || !Hero->IsLocallyControlled()
        || !Hero->GetDamageReceiver()->IsAlive() || !IsHeroInsideBoundary(*Hero) || !IsPawnInReach(*Hero))
    {
        return false;
    }

    Phase = EGirlSaviorCampfirePhase::Burning;
    auto& Timers = GetWorld()->GetTimerManager();
    Timers.SetTimer(ExpiryTimer, this, &ThisClass::HandleExpiry, BurnDurationSeconds, false);
    Timers.SetTimer(WarningTimer, this, &ThisClass::HandleFadeWarning, BurnDurationSeconds - FadeWarningSeconds, false);
    Encounter.HandleCampfireProtectionChanged(*BoundBoundary.Get(), true);
    const auto* Ward = BoundBoundary.Get();
    if (Phase != EGirlSaviorCampfirePhase::Burning || !Ward || Encounter.GetActiveCampfireBoundary() != Ward)
    {
        FinishBurning(false);
        return false;
    }
    UE_LOG(LogGirlSaviorCampfire, Display, TEXT("Campfire ignited: run=%s id=%s t=%.3f"),
        *BoundRunId.ToString(), *SourceId.ToString(), GetWorld()->GetTimeSeconds());
    StartBurnPresentation(*Ward);
    OnCampfirePhaseChanged(Phase);
    return Phase == EGirlSaviorCampfirePhase::Burning && IsBoundToCurrentRun(Encounter);
}

double AGirlSaviorExpeditionCampfire::GetRemainingBurnSeconds() const
{
    if (Phase != EGirlSaviorCampfirePhase::Burning || !GetWorld())
    {
        return 0.0;
    }
    return FMath::Max(0.f, GetWorld()->GetTimerManager().GetTimerRemaining(ExpiryTimer));
}

bool AGirlSaviorExpeditionCampfire::CaptureCheckpoint(FName RoomId, FGirlSaviorExpeditionCheckpointCampfire& Out) const
{
    const auto* Encounter = BoundEncounter.Get();
    const auto* Ward = BoundBoundary.Get();
    if (RoomId.IsNone() || SourceId.IsNone() || !Encounter || !IsBoundToCurrentRun(*Encounter) || !Ward
        || Ward->IsProtectionActive() != (Phase == EGirlSaviorCampfirePhase::Burning))
    {
        return false;
    }

    FGirlSaviorExpeditionCheckpointCampfire Captured;
    Captured.SourceId = SourceId;
    Captured.RoomId = RoomId;
    Captured.Phase = Phase;
    if (Phase == EGirlSaviorCampfirePhase::Burning)
    {
        const auto& Timers = GetWorld()->GetTimerManager();
        if (Encounter->GetActiveCampfireBoundary() != Ward || !Timers.TimerExists(ExpiryTimer))
        {
            return false;
        }
        Captured.BurnRemainingSeconds = GetRemainingBurnSeconds();
        Captured.bFadeWarningPending = Timers.TimerExists(WarningTimer);
        if (Captured.bFadeWarningPending)
        {
            Captured.FadeRemainingSeconds = FMath::Max(0.f, Timers.GetTimerRemaining(WarningTimer));
        }
    }
    Out = Captured;
    return true;
}

bool AGirlSaviorExpeditionCampfire::ApplyCheckpoint(const FGirlSaviorExpeditionCheckpointCampfire& State, FName RoomId)
{
    auto* Encounter = BoundEncounter.Get();
    auto* Ward = BoundBoundary.Get();
    if (!Encounter || !IsBoundToCurrentRun(*Encounter) || !Ward || !HasValidAuthoredSetup(*Encounter)
        || Phase != EGirlSaviorCampfirePhase::Unlit || Ward->IsProtectionActive()
        || SourceId != State.SourceId || RoomId.IsNone() || RoomId != State.RoomId
        || State.Phase > EGirlSaviorCampfirePhase::Spent
        || !(State.BurnRemainingSeconds >= 0.0 && State.BurnRemainingSeconds <= BurnDurationSeconds)
        || !(State.FadeRemainingSeconds >= 0.0 && State.FadeRemainingSeconds <= State.BurnRemainingSeconds)
        || (!State.bFadeWarningPending && State.FadeRemainingSeconds != 0.0))
    {
        return false;
    }
    if (State.Phase != EGirlSaviorCampfirePhase::Burning)
    {
        if (State.BurnRemainingSeconds != 0.0 || State.bFadeWarningPending)
        {
            return false;
        }
        Phase = State.Phase;
        StopBurnPresentation();
        return true;
    }

    if (!Encounter->RestoreCampfireProtection(*Ward))
    {
        return false;
    }
    Phase = State.Phase;
    auto& Timers = GetWorld()->GetTimerManager();
    Timers.SetTimer(ExpiryTimer, this, &ThisClass::HandleExpiry, BurnDurationSeconds, false,
        static_cast<float>(State.BurnRemainingSeconds));
    StartBurnPresentation(*Ward);
    if (State.bFadeWarningPending)
    {
        Timers.SetTimer(WarningTimer, this, &ThisClass::HandleFadeWarning, FadeWarningSeconds, false,
            static_cast<float>(State.FadeRemainingSeconds));
    }
    else
    {
        StartFadePresentation();
    }
    return true;
}

void AGirlSaviorExpeditionCampfire::FinishBurning(bool bPresentPhase, AGirlSaviorSafeArea* EndingBoundary)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ExpiryTimer);
        World->GetTimerManager().ClearTimer(WarningTimer);
    }
    if (Phase != EGirlSaviorCampfirePhase::Burning)
    {
        return;
    }

    Phase = EGirlSaviorCampfirePhase::Spent;
    StopBurnPresentation();
    if (auto* Ward = EndingBoundary ? EndingBoundary : BoundBoundary.Get())
    {
        if (auto* Encounter = BoundEncounter.Get())
        {
            Encounter->HandleCampfireProtectionChanged(*Ward, false);
        }
        else
        {
            Ward->SetProtectionActive(false);
        }
    }
    if (bPresentPhase)
    {
        OnCampfirePhaseChanged(Phase);
    }
}

void AGirlSaviorExpeditionCampfire::StopCampfire()
{
    FinishBurning(!IsActorBeingDestroyed());
    if (auto* Ward = BoundBoundary.Get())
    {
        Ward->OnEndPlay.RemoveDynamic(this, &ThisClass::HandleBoundaryEndPlay);
    }
    BoundBoundary.Reset();
    BoundEncounter.Reset();
    BoundRunId.Invalidate();
}

void AGirlSaviorExpeditionCampfire::HandleExpiry()
{
    const auto* Encounter = BoundEncounter.Get();
    if (!Encounter || !IsBoundToCurrentRun(*Encounter))
    {
        StopCampfire();
        return;
    }
    UE_LOG(LogGirlSaviorCampfire, Display, TEXT("Campfire expired: run=%s id=%s t=%.3f"),
        *BoundRunId.ToString(), *SourceId.ToString(), GetWorld()->GetTimeSeconds());
    FinishBurning(true);
}

void AGirlSaviorExpeditionCampfire::HandleFadeWarning()
{
    const auto* Encounter = BoundEncounter.Get();
    if (Encounter && IsBoundToCurrentRun(*Encounter) && Phase == EGirlSaviorCampfirePhase::Burning)
    {
        UE_LOG(LogGirlSaviorCampfire, Display, TEXT("Campfire fade warning: run=%s id=%s t=%.3f remaining=%.3f"),
            *BoundRunId.ToString(), *SourceId.ToString(), GetWorld()->GetTimeSeconds(), GetRemainingBurnSeconds());
        if (FadeWarningSound)
        {
            WarningAudio->SetSound(FadeWarningSound);
            WarningAudio->SetAttenuationSettings(FadeWarningAttenuation);
            WarningAudio->Play();
        }
        StartFadePresentation();
        OnCampfireFadeWarning();
    }
}

void AGirlSaviorExpeditionCampfire::StartFadePresentation()
{
    UpdateFadePresentation();
    GetWorld()->GetTimerManager().SetTimer(FadePresentationTimer, this, &ThisClass::UpdateFadePresentation, 0.05f, true);
}

void AGirlSaviorExpeditionCampfire::HandleBoundaryEndPlay(AActor* Actor, EEndPlayReason::Type EndPlayReason)
{
    // A streamed-out or destroyed ward may have invalidated its weak link already.
    FinishBurning(!IsActorBeingDestroyed(), Cast<AGirlSaviorSafeArea>(Actor));
    StopCampfire();
}

void AGirlSaviorExpeditionCampfire::EndPlay(EEndPlayReason::Type EndPlayReason)
{
    StopCampfire();
    Super::EndPlay(EndPlayReason);
}
