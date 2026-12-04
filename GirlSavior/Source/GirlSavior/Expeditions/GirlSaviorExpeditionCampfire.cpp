#include "Expeditions/GirlSaviorExpeditionCampfire.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorCampfire, Log, All);

namespace
{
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

void AGirlSaviorExpeditionCampfire::BeginPlay()
{
    Super::BeginPlay();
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

void AGirlSaviorExpeditionCampfire::StartBurnPresentation(const AGirlSaviorSafeArea& Ward)
{
    HearthLight->SetIntensity(FullLightIntensity);
    HearthLight->SetVisibility(true);
    FlameVisual->SetRelativeScale3D(FullFlameScale);
    FlameVisual->SetVisibility(true);

    const auto& Box = *Ward.SafeVolume;
    const FTransform& Transform = Box.GetComponentTransform();
    const FVector Extent = Box.GetScaledBoxExtent();
    constexpr double WidthCm = 9.0;
    constexpr double ThicknessCm = 2.0;
    constexpr double CubeWidthCm = 100.0;
    for (int32 Index = 0; Index < WardOutline.Num(); ++Index)
    {
        const bool bRunsAlongX = Index < 2;
        const double Side = Index % 2 == 0 ? 1.0 : -1.0;
        const FVector Center(bRunsAlongX ? 0.0 : Side * Extent.X, bRunsAlongX ? Side * Extent.Y : 0.0,
            -Extent.Z + WardOutlineLiftCm);
        const FVector Dimensions(bRunsAlongX ? 2 * Extent.X + WidthCm : WidthCm,
            bRunsAlongX ? WidthCm : 2 * Extent.Y + WidthCm, ThicknessCm);
        auto& Strip = *WardOutline[Index];
        Strip.SetWorldTransform(FTransform(Transform.GetRotation(),
            Transform.TransformPositionNoScale(Center), Dimensions / CubeWidthCm));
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
    FlameVisual->SetRelativeScale3D(FullFlameScale * FMath::Max(Fraction, 0.05f));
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
