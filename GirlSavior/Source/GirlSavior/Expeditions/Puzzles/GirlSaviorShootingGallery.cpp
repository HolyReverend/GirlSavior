#include "Expeditions/Puzzles/GirlSaviorShootingGallery.h"

#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Components/SphereComponent.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

using namespace GirlSavior::Gallery;

AGirlSaviorShootingGallery::AGirlSaviorShootingGallery()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Stage")));
}

bool AGirlSaviorShootingGallery::Install(int32 Tier, uint32 Seed, AGirlSaviorExpeditionRoute& Route,
    AGirlSaviorCombatEncounter& Encounter, AGirlSaviorLootCache& Cache)
{
    if (Tier < 1 || Tier > 3 || Reward.IsValid()) { return false; }
    const double Started = FPlatformTime::Seconds();
    BoundEncounter = &Encounter;
    BoundRoute = &Route;
    Reward = &Cache;
    Tap = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Expeditions/Puzzles/SW_ThreeChests_Click.SW_ThreeChests_Click"));
    Chime = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Expeditions/Puzzles/SW_PlatesSolved.SW_PlatesSolved"));
    Bell = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Expeditions/Puzzles/SW_PlateTriangle.SW_PlateTriangle"));
    Sigh = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Expeditions/Puzzles/SW_RunawayKey_Sigh.SW_RunawayKey_Sigh"));
    Round = FRound(Tier);
    if (!Tap || !Chime || !Bell || !Sigh || !Art.Install(*this, Tier, Seed) || !Display.Install(*this, Tier)
        || !Curtain.Install(*this, Tier, Seed) || !Finale.Install(*this, Tier, Seed)) { return false; }
    Cache.SetActorLocationAndRotation(GetActorTransform().TransformPosition(Chest), GetActorRotation() + FRotator(0,180,0));
    for (int32 Index = 0; Index < TargetCount(Tier); ++Index)
    {
        auto* Box = NewObject<UBoxComponent>(this);
        Box->SetupAttachment(GetRootComponent());
        Box->InitBoxExtent(FVector(7, DiscRadiusCm, DiscRadiusCm));
        Box->SetCanEverAffectNavigation(false);
        Box->SetGenerateOverlapEvents(false);
        Box->SetCollisionObjectType(ECC_WorldDynamic);
        Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        Box->SetCollisionResponseToChannel(GirlSaviorCombatChannels::HeroProjectile, ECR_Block);
        Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Box->RegisterComponent();
        Surfaces.Add(Box);
    }
    auto* Approach = NewObject<USphereComponent>(this);
    Approach->SetupAttachment(GetRootComponent());
    Approach->SetRelativeLocation(GirlSavior::Gallery::Mark + FVector(0,0,AimHeightCm));
    Approach->InitSphereRadius(145.f);
    Approach->SetCanEverAffectNavigation(false);
    Approach->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Approach->SetCollisionResponseToAllChannels(ECR_Ignore);
    Approach->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Approach->RegisterComponent();
    UE_LOG(LogTemp, Display, TEXT("Gallery54 installed tier=%d seed=%u installMs=%.2f"), Tier, Seed,
        (FPlatformTime::Seconds() - Started) * 1000.);
    return true;
}

void AGirlSaviorShootingGallery::FrameStage()
{
    auto* Hero = BoundEncounter.IsValid() ? BoundEncounter->GetHero() : nullptr;
    auto* Controller = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
    if (!Controller || StageCamera.IsValid()) { return; }
    if (auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager))
    {
        Camera->BeginPuzzleDemonstration(*this, *Hero, GetActorTransform().TransformPosition(FVector(72,0,0)), 1.30);
        StageCamera = Camera;
        GetWorldTimerManager().SetTimer(FocusCheck, this, &AGirlSaviorShootingGallery::CheckStageFocus, .15f, true);
    }
}

void AGirlSaviorShootingGallery::CheckStageFocus()
{
    if (Round.IsInPlay()) { return; }
    const auto* Encounter = BoundEncounter.Get();
    const auto* Hero = Encounter ? Encounter->GetHero() : nullptr;
    if (!Hero || !StageCamera.IsValid() || Encounter->GetRunState() != EGirlSaviorRunState::Active
        || AGirlSaviorExpeditionPuzzle::HasThreatAtPuzzle(*Encounter, *Hero))
    {
        ReleaseView();
    }
}

void AGirlSaviorShootingGallery::ReleaseView()
{
    GetWorldTimerManager().ClearTimer(FocusCheck);
    if (StageCamera.IsValid()) { StageCamera->EndPuzzleDemonstration(*this); }
    StageCamera.Reset();
}

void AGirlSaviorShootingGallery::NotifyActorBeginOverlap(AActor* OtherActor)
{
    Super::NotifyActorBeginOverlap(OtherActor);
    if (BoundEncounter.IsValid() && BoundEncounter->GetHero() == OtherActor && Round.Phase != EPhase::Solved
        && !AGirlSaviorExpeditionPuzzle::HasThreatAtPuzzle(*BoundEncounter.Get(), *BoundEncounter->GetHero()))
    {
        FrameStage();
    }
}

void AGirlSaviorShootingGallery::NotifyActorEndOverlap(AActor* OtherActor)
{
    Super::NotifyActorEndOverlap(OtherActor);
    if (BoundEncounter.IsValid() && BoundEncounter->GetHero() == OtherActor) { ReleaseView(); }
}

FView AGirlSaviorShootingGallery::GetView() const
{
    FView V = Round.View(GetWorld()->GetTimeSeconds());
    V.bClaimed = bClaimed;
    return V;
}

FVector AGirlSaviorShootingGallery::WorldCenter(int32 Index) const
{
    return GetActorTransform().TransformPosition(GetView().Centers[FMath::Clamp(Index,0,3)]);
}

bool AGirlSaviorShootingGallery::CheckAreaAndThreat(bool bCheckThreat)
{
    const auto* Encounter = BoundEncounter.Get();
    const auto* Hero = Encounter ? Encounter->GetHero() : nullptr;
    if (!Hero || Encounter->GetRunState() != EGirlSaviorRunState::Active || !BoundRoute.IsValid()) { return false; }
    if (FVector::DistSquared2D(Hero->GetActorLocation(), GetActorTransform().TransformPosition(GirlSavior::Gallery::Mark)) > 150. * 150.)
    {
        InterruptShow(false);
        return false;
    }
    if (bCheckThreat && AGirlSaviorExpeditionPuzzle::HasThreatAtPuzzle(*Encounter, *Hero))
    {
        BlockForThreat();
        return false;
    }
    return true;
}

bool AGirlSaviorShootingGallery::TryStart()
{
    if (!CanStart() || !CheckAreaAndThreat()) { return false; }
    PreserveClosingStage();
    if (!Round.Start(GetWorld()->GetTimeSeconds())) { return false; }
    bSignalled = bPlayedFinale = false;
    NextRetryThreatCheck = 0.;
    StopVoices();
    FrameStage();
    PlayTap(GirlSavior::Gallery::Mark, .95f);
    Present();
    return true;
}

void AGirlSaviorShootingGallery::BlockForThreat()
{
    InterruptShow(true);
    PlayTap(GirlSavior::Gallery::Mark, .65f);
}

void AGirlSaviorShootingGallery::PreserveClosingStage()
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (Round.CurtainTravel(Now) <= 0.) { ClosingStage.Reset(); }
    else if (!ClosingStage)
    {
        ClosingStage = Round.View(Now);
        ClosingStageSampleSeconds = Now;
    }
}

void AGirlSaviorShootingGallery::InterruptShow(bool bThreat)
{
    PreserveClosingStage();
    Round.Interrupt(GetWorld()->GetTimeSeconds(), bThreat);
    StopVoices();
    ReleaseView();
    Present();
}

void AGirlSaviorShootingGallery::OnHeroImpact(const UPrimitiveComponent* Surface, const AActor* Shooter, double LaunchSeconds)
{
    const int32 Index = Surfaces.IndexOfByPredicate([Surface](const auto& Box) { return Box.Get() == Surface; });
    if (Index == INDEX_NONE || !Round.IsInPlay() || !BoundEncounter.IsValid()
        || BoundEncounter->GetHero() != Shooter || !CheckAreaAndThreat()) { return; }
    const double Now = GetWorld()->GetTimeSeconds();
    const FRound Before = Round;
    const auto Result = Round.Contact(Index, LaunchSeconds, Now);
    if (Result == EContact::Ignored) { return; }
    if (Result == EContact::Solved)
    {
        auto* Challenge = BoundRoute->SideChallenges.FindByPredicate([this](const auto& Row) { return Row.GalleryBoard.Get() == this; });
        if (!Challenge || !Challenge->TryResolve(BoundEncounter->GetExpeditionLoot(), true))
        {
            Round = Before;
            return;
        }
        BoundRoute->PendingSideCheckpointRoom = Challenge->RoomId;
    }
    if (Result == EContact::NextPair)
    {
        ClosingStage = Before.View(Now);
        ClosingStage->Hit[Index] = true;
        ClosingStage->HitAge[Index] = 0.;
        ClosingStageSampleSeconds = Now;
        bSignalled = false;
    }
    PlayTap(Before.View(Now).Centers[Index], Result == EContact::Closed ? .63f : 1.24f);
    Present();
}

void AGirlSaviorShootingGallery::Project(bool bSolved, bool bAnimate)
{
    if (!bAnimate)
    {
        StopVoices();
        ClosingStage.Reset();
        bSignalled = bPlayedFinale = bSolved;
        NextRetryThreatCheck = 0.;
        Round = FRound(Round.Tier);
        if (bSolved)
        {
            Round.Pair = Round.Tier == 3 ? 2 : 0;
            Round.Phase = EPhase::Solved;
            Round.PhaseStart = GetWorld()->GetTimeSeconds() - 100.;
            Round.CloseEnd = Round.PhaseStart;
        }
    }
    else if (bSolved)
    {
        ChimeVoice = UGameplayStatics::SpawnSoundAtLocation(this, Chime,
            GetActorTransform().TransformPosition(Chest), FRotator::ZeroRotator, .74f, 1.05f);
    }
    Present();
}

void AGirlSaviorShootingGallery::SetClaimed(bool bOpened)
{
    if (bClaimed != bOpened)
    {
        bClaimed = bOpened;
        Present();
    }
}

bool AGirlSaviorShootingGallery::IsRewardReady() const
{
    return Round.Phase == EPhase::Solved && GetWorld()->GetTimeSeconds() >= Round.PhaseStart + .85;
}

void AGirlSaviorShootingGallery::Present()
{
    const FView V = GetView();
    const double Now = GetWorld()->GetTimeSeconds();
    if (ClosingStage && Now < Round.CloseEnd)
    {
        FView Outgoing = *ClosingStage;
        Outgoing.CurtainOpen = V.CurtainOpen;
        for (auto& Age : Outgoing.HitAge) { Age += Now - ClosingStageSampleSeconds; }
        Art.Apply(Outgoing);
    }
    else
    {
        ClosingStage.Reset();
        Art.Apply(V);
    }
    Curtain.Apply(V);
    Finale.Apply(V);
    if (!bSignalled && V.SignalAge >= 0.)
    {
        bSignalled = true;
        PlayStageCue(Bell, 1.32f);
        PlayTap(FVector(206,0,300), 1.16f);
    }
    if (!bPlayedFinale && V.FinaleAge >= 0. && V.FinaleAge < FinaleSeconds)
    {
        bPlayedFinale = true;
        if (V.Phase == EPhase::Timeout) { PlayStageCue(Sigh, .83f); }
    }
    Display.Apply(V);
    for (int32 I = 0; I < Surfaces.Num(); ++I)
    {
        auto* Surface = Surfaces[I].Get();
        Surface->SetRelativeLocation(V.Centers[I]);
        const bool bActive = V.Phase == EPhase::Live && !V.Hit[I];
        if (bActive != Surface->IsQueryCollisionEnabled())
        {
            Surface->SetCollisionEnabled(bActive ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
        }
    }
    if (V.Phase == EPhase::Solved && Reward.IsValid())
    {
        if (V.FinaleAge >= 1.85) { ReleaseView(); }
        const double Slide = FMath::SmoothStep(0., .85, V.PhaseSeconds);
        Reward->SetActorLocation(GetActorTransform().TransformPosition(Chest + FVector(85. * (1. - Slide), 0, 0)));
    }
    if (V.bOpen != bWasOpen && V.Phase == EPhase::Live && !V.Hit[1]) { PlayTap(V.Centers[1], V.bOpen ? 1.45f : .76f); }
    bWasOpen = V.bOpen;
    SetActorTickEnabled(Round.IsInPlay() || Now < Round.CloseEnd
        || (V.Phase == EPhase::Solved && V.FinaleAge < FinaleSeconds));
}

void AGirlSaviorShootingGallery::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!BoundRoute.IsValid() || !Reward.IsValid() || !BoundEncounter.IsValid())
    {
        ReleaseView();
        StopVoices();
        SetActorTickEnabled(false);
        return;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    const auto Previous = Round.Phase;
    if (Previous == EPhase::Timeout && Now >= Round.CloseEnd + FinaleSeconds && NextRetryThreatCheck > 0.)
    {
        // Check the exact rim each frame, but avoid repeated path queries and drawing a stationary stage.
        const bool bDue = Now >= NextRetryThreatCheck;
        if (bDue) { NextRetryThreatCheck = Now + .1; }
        CheckAreaAndThreat(bDue);
        return;
    }
    if (Round.IsInPlay() && !CheckAreaAndThreat()) { return; }
    Round.Advance(Now);
    if (Round.Phase == EPhase::Timeout && Round.Phase != Previous) { PlayTap(GirlSavior::Gallery::Mark, .64f); }
    Present();
    if (Round.Phase == EPhase::Timeout && GetWorld()->GetTimeSeconds() >= Round.CloseEnd + FinaleSeconds)
    {
        NextRetryThreatCheck = Now + .1;
    }
}

void AGirlSaviorShootingGallery::PlayTap(FVector LocalPoint, float Pitch)
{
    if (TapVoice.IsValid()) { TapVoice->Stop(); }
    TapVoice = UGameplayStatics::SpawnSoundAtLocation(this, Tap, GetActorTransform().TransformPosition(LocalPoint),
        FRotator::ZeroRotator, .65f, Pitch);
}

void AGirlSaviorShootingGallery::PlayStageCue(USoundBase* Cue, float Pitch)
{
    if (StageVoice.IsValid()) { StageVoice->Stop(); }
    StageVoice = UGameplayStatics::SpawnSoundAtLocation(this, Cue,
        GetActorTransform().TransformPosition(FVector(220,0,280)), FRotator::ZeroRotator, .55f, Pitch);
}

void AGirlSaviorShootingGallery::StopVoices()
{
    if (StageVoice.IsValid()) { StageVoice->Stop(); }
    if (TapVoice.IsValid()) { TapVoice->Stop(); }
    if (ChimeVoice.IsValid()) { ChimeVoice->Stop(); }
}

void AGirlSaviorShootingGallery::EndPlay(const EEndPlayReason::Type Reason)
{
    ReleaseView();
    StopVoices();
    Super::EndPlay(Reason);
}
