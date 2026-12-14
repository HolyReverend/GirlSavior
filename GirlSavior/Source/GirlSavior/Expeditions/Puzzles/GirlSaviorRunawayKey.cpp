#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzleDefinition.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "GirlSaviorRunawayKey"

bool AGirlSaviorExpeditionPuzzle::IsRunawayKey() const
{
    return IsValid(Definition) && Definition->bRunawayKey;
}

AGirlSaviorPuzzleInteractionPoint* AGirlSaviorExpeditionPuzzle::GetSecondaryPoint() const
{
    if (IsRunawayKey()) { return CatchPoint.Get(); }
    return IsStatueRequest() ? StatuePoint.Get() : VasePoint.Get();
}

bool AGirlSaviorExpeditionPuzzle::InstallRunawayKey(FGuid RunId)
{
    using namespace GirlSavior::RunawayKey;
    auto* Gate = BoundGate.Get();
    const auto Local = [this](const AActor& Actor)
    {
        return GetActorTransform().InverseTransformPosition(Actor.GetActorLocation());
    };
    if (!Gate || !Local(*RequestPoint).Equals(Lock + ActionHeight, 1.)
        || !Local(*CatchPoint).Equals(Plinth + ActionHeight, 1.)
        || !Local(*Gate).Equals(FVector(900, 0, 150), 2.)) { return false; }

    KeyArt.Reset();
    if (!KeyArt.Install(*this, *Gate, GirlSavior::PuzzleArt::CosmeticSeed(PuzzleId, GetActorLocation(), 0, RunId)))
    {
        KeyArt.Reset();
        return false;
    }
    Gate->SetPortcullisOwner(this);
    Chase = {};
    Chase.AttemptSeed = GetTypeHash(RunId);
    GateLift = 0.f;
    ProjectKeyState();
    SetActorTickEnabled(true);
    return true;
}

void AGirlSaviorExpeditionPuzzle::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsRunawayKey())
    {
        if (auto* Gate = BoundGate.Get()) { Gate->SetPortcullisOwner(nullptr); }
        KeyArt.Reset();
    }
    StatueArt.Reset();
    Super::EndPlay(Reason);
}

FText AGirlSaviorExpeditionPuzzle::GetKeyHint() const
{
    if (CanCatchKey()) { return LOCTEXT("Rest", "Ключ выдохся. Подойдите к нему и поймайте."); }
    if (Chase.HasPassedPier()) { return LOCTEXT("Second", "Перехватите ключ на бегу или дождитесь, пока он выдохнется."); }
    return bReadRequest ? LOCTEXT("Cut", "Срежьте путь перед тумбой и преградите ключу выход из угла.")
        : LOCTEXT("Goal", "Для решётки нужен ключ с четырьмя лепестками.");
}

bool AGirlSaviorExpeditionPuzzle::TryUseKeyAction(bool bAtLock, FText& OutStatus)
{
    if (bAtLock)
    {
        bReadRequest = true;
        OutStatus = GetKeyHint();
    }
    else if (CanCatchKey())
    {
        Chase.Phase = GirlSavior::RunawayKey::EPhase::Captured;
        OutStatus = LOCTEXT("Held", "Ключ пойман. Вернитесь к замку.");
    }
    else
    {
        OutStatus = LOCTEXT("TooFast", "Сначала остановите ключ.");
        return false;
    }
    ProjectKeyState();
    return true;
}

void AGirlSaviorExpeditionPuzzle::ProjectKeyState()
{
    using namespace GirlSavior::RunawayKey;
    if (!IsValid(CatchPoint)) { return; }
    const FVector Anchor = GetActorTransform().TransformPosition(FVector(Chase.Feet.X, Chase.Feet.Y, ActionHeight.Z));
    if (!CatchPoint->GetActorLocation().Equals(Anchor)) { CatchPoint->SetActorLocation(Anchor); }
    const int32 Hint = CanCatchKey() ? 3 : (bReadRequest && !Chase.HasKey() && !bThreatPreview ? (Chase.HasPassedPier() ? 2 : 1) : 0);
    KeyArt.Project(Chase.Feet, Chase.DistanceCm, Chase.Phase == EPhase::Running, CanCatchKey(),
        Chase.Phase == EPhase::Captured, bSolved, GateLift, Hint, Chase.HeadingDegrees,
        Chase.SpeedRatio, Chase.Fatigue, Chase.FallSeconds/FChase::FallDuration, Chase.InterceptHint());
}

void AGirlSaviorExpeditionPuzzle::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    using namespace GirlSavior::RunawayKey;
    if (!IsRunawayKey()) { TickDoorRequest(); return; }
    if (!BoundEncounter.IsValid() || !IsValid(CatchPoint)) { return; }
    if (bSolved)
    {
        GateLift = FMath::Min(1.f, GateLift + DeltaSeconds / .45f);
        ProjectKeyState();
        if (GateLift >= 1.f) { SetActorTickEnabled(false); }
        return;
    }
    auto* Hero = BoundEncounter->GetHero();
    if (!IsValid(Hero) || !CanUsePuzzle(*Hero))
    {
        if (Chase.Phase == EPhase::Running || CanCatchKey())
        {
            Chase.ResetUncaught();
            ProjectKeyState();
        }
        NextThreatPreviewSeconds = 0.;
        return;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now >= NextThreatPreviewSeconds)
    {
        NextThreatPreviewSeconds = Now + .15;
        const bool bBlocked = HasThreatAtPuzzle(*BoundEncounter.Get(), *Hero);
        if (bThreatPreview != bBlocked)
        {
            bThreatPreview = bBlocked;
            if (bBlocked) { Chase.ResetUncaught(); }
            ProjectKeyState();
        }
    }
    if (bThreatPreview || Chase.HasKey()) { return; }
    const auto* Movement = Cast<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement());
    const FVector HeroLocal = GetActorTransform().InverseTransformPosition(Hero->GetActorLocation());
    const auto Previous = Chase.Phase;
    const FVector Expected = GetActorTransform().TransformPosition(FVector(Chase.Feet.X, Chase.Feet.Y, ActionHeight.Z));
    if (!CatchPoint->GetActorLocation().Equals(Expected, 1.))
    {
        Chase.ResetUncaught();
        ProjectKeyState();
        return;
    }
    const double PreviousFall = Chase.FallSeconds;
    Chase.Advance(HeroLocal, Movement && Movement->IsDashing(), DeltaSeconds,
        Movement ? Movement->GetExpeditionWalkSpeed() : Hero->GetCharacterMovement()->MaxWalkSpeed,
        Definition->StartRadiusCm, Definition->StopRadiusCm);
    if (Previous != Chase.Phase || Chase.Phase == EPhase::Running || Chase.FallSeconds != PreviousFall)
    {
        ProjectKeyState();
        if (CanCatchKey() && Previous != EPhase::Waiting)
        {
            UGameplayStatics::PlaySoundAtLocation(this, Definition->RestSound, CatchPoint->GetActorLocation(), .65f);
        }
    }
}

#undef LOCTEXT_NAMESPACE
