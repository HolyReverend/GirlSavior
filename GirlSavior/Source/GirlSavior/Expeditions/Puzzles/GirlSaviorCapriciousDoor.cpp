#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCapriciousDoor"

void AGirlSaviorExpeditionPuzzle::SetReadingBrow(bool bRaise)
{
    if (bBrowRaised == bRaise) { return; }
    bBrowRaised = bRaise;
    if (auto* Gate = BoundGate.Get()) { Gate->SetCapriciousBrowRaised(bRaise); }
}

void AGirlSaviorExpeditionPuzzle::SetRewardClaimed(bool bClaimed)
{
    if (IsRunawayKey()) { KeyArt.SetRewardClaimed(bClaimed); return; }
    if (bRewardClaimed == bClaimed) { return; }
    bRewardClaimed = bClaimed;
    RefreshFloorGuide();
}

void AGirlSaviorExpeditionPuzzle::ConfigureStatueRequest(AGirlSaviorPuzzleInteractionPoint& Anchor, int32 RouteSeed)
{
    StatuePoint = &Anchor;
    Lap = GirlSavior::CapriciousDoor::FLap(GirlSavior::CapriciousDoor::ChoosePrintDirection(RouteSeed));
}

bool AGirlSaviorExpeditionPuzzle::CanStartLap() const
{
    return IsStatueRequest() && !bSolved && !bThreatPreview && Lap.IsReady(GetWorld()->GetTimeSeconds());
}

void AGirlSaviorExpeditionPuzzle::ProjectRing()
{
    const double Now = GetWorld()->GetTimeSeconds();
    const auto Cue = Lap.FeedbackAt(Now);
    bAnimatingFootprints = !Lap.IsReady(Now) || Cue.RecentProgress < 1.f;
    StatueArt.Project(Cue.Start, Cue.Count, Cue.ErrorIndex, bThreatPreview, bSolved,
        Cue.Visibility, Cue.Failure, Cue.RecentProgress);
}

void AGirlSaviorExpeditionPuzzle::ResetDoorAttempt()
{
    Lap.Clear();
    bAnimatingFootprints = false;
    SuccessFirstPrint = INDEX_NONE;
    NextThreatPreviewSeconds = DoorMessageUntilSeconds = 0.;
    bThreatPreview = false;
    SetReadingBrow(false);
}

FText AGirlSaviorExpeditionPuzzle::GetDoorRoomStatus(const AGirlSaviorCharacter& Hero) const
{
    if (IsRunawayKey() || !BoundRoom.IsValid() || !BoundRoom->ContainsPoint(Hero.GetActorLocation()))
    {
        return FText::GetEmpty();
    }
    if (bThreatPreview && !bSolved) { return LOCTEXT("DoorBlocked", "Сначала разберитесь с врагами"); }
    return GetWorld()->GetTimeSeconds() < DoorMessageUntilSeconds ? DoorMessage : FText::GetEmpty();
}

void AGirlSaviorExpeditionPuzzle::TickDoorRequest()
{
    using namespace GirlSavior::CapriciousDoor;
    if (bSolved)
    {
        if (SuccessFirstPrint == INDEX_NONE || !StatueArt.UpdateSuccessWave(SuccessFirstPrint,
            GetWorld()->GetTimeSeconds() - SuccessStartedSeconds))
        {
            SuccessFirstPrint = INDEX_NONE;
            SetActorTickEnabled(false);
        }
        return;
    }
    auto* Encounter = BoundEncounter.Get();
    auto* Hero = Encounter ? Encounter->GetHero() : nullptr;
    if (!IsValid(Hero) || !CanUsePuzzle(*Hero))
    {
        const bool bResetVisible = Lap.Count || bThreatPreview || bBrowRaised || bAnimatingFootprints;
        Lap.Interrupt();
        if (bResetVisible)
        {
            bThreatPreview = false;
            NextThreatPreviewSeconds = 0.;
            SetReadingBrow(false);
            if (IsStatueRequest()) { ProjectRing(); }
        }
        return;
    }

    const double Now = GetWorld()->GetTimeSeconds();
    SetReadingBrow(RequestPoint->IsPawnInReach(*Hero));
    bool bUpdate = bAnimatingFootprints;
    const bool bAtRing = IsStatueRequest() && (Lap.Count > 0
        || FVector::DistSquared2D(Hero->GetActorLocation(), StatuePoint->GetActorLocation()) <= FMath::Square(RadiusCm + HalfWidthCm));
    if (Now >= NextThreatPreviewSeconds || (bAtRing && (bThreatPreview || Encounter->GetLiveEnemyCount() > 0)))
    {
        NextThreatPreviewSeconds = Now + .15;
        const bool bBlocked = HasThreatAtPuzzle(*Encounter, *Hero);
        if (bBlocked != bThreatPreview)
        {
            bThreatPreview = bBlocked;
            if (bBlocked) { Lap.Interrupt(); }
            bUpdate = true;
        }
    }
    if (!IsStatueRequest()) { return; }
    if (CanStartLap())
    {
        const FVector Delta = Hero->GetActorLocation() - StatuePoint->GetFloorCueLocation();
        const FVector Local = GetActorTransform().InverseTransformVectorNoScale(Delta);
        const auto Step = Lap.Sample(FVector2D(Local), Now);
        bUpdate |= Step != FLap::EResult::Unchanged;
        if (Step == FLap::EResult::Completed)
        {
            if (HasThreatAtPuzzle(*Encounter, *Hero))
            {
                bThreatPreview = true;
            }
            else
            {
                FText Result;
                const bool bOpened = TryUnlockPassage(Encounter->GetExpeditionLoot(), Result);
                DoorMessage = MoveTemp(Result);
                DoorMessageUntilSeconds = Now + 3.;
                if (bOpened) { return; }
            }
            Lap.Clear();
        }
    }
    if (bUpdate) { ProjectRing(); }
}

#undef LOCTEXT_NAMESPACE
