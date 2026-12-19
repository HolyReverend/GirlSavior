#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "Expeditions/Rooms/GirlSaviorSlimeLayout.h"

#include "Expeditions/Puzzles/GirlSaviorShootingGallery.h"
#include "Expeditions/Puzzles/MagicMirrors.h"
#include "Expeditions/Puzzles/GirlSaviorMirrorBoard.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDisplay.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Engine/World.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Puzzles/GirlSaviorThreeChestsPresentation.h"
#include "Expeditions/Puzzles/ThreeChestsLayout.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

#define LOCTEXT_NAMESPACE "GirlSaviorSideChallenge"

using ESideChallengePhase = EGirlSaviorRuntimeCheckpointSideContentPhase;

bool FGirlSaviorSideChallenge::IsBattle(FName RoleId)
{
    return RoleId == TEXT("SpurElite") || RoleId == TEXT("SpurMiniBoss");
}

bool FGirlSaviorSideChallenge::IsChallenge(FName RoleId)
{
    return IsBattle(RoleId) || RoleId == TEXT("ThreeChests") || RoleId == TEXT("MagicMirrors")
        || RoleId == TEXT("MagicShootingGallery");
}

FName FGirlSaviorSideChallenge::Source(FName Room)
{
    return FName(*(Room.ToString() + TEXT(".Challenge")));
}

FName FGirlSaviorSideChallenge::Cache(FName Room)
{
    return FName(*(Room.ToString() + TEXT(".Reward")));
}

FSoftObjectPath FGirlSaviorSideChallenge::Definition(FName RoleId)
{
    if (GirlSavior::ExpeditionAssembly::IsRuntimeTrapRole(RoleId)) { return FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")); }
    if (RoleId == TEXT("SpurElite") && FParse::Param(FCommandLine::Get(), TEXT("RiftWeaver78")))
    {
        return FSoftObjectPath(TEXT("/Game/Data/DataAssets/Combat/DA_EnemyRiftWeaver.DA_EnemyRiftWeaver"));
    }
    return FSoftObjectPath(IsBattle(RoleId)
        ? TEXT("/Game/Data/DataAssets/Combat/DA_EnemyStonebreaker.DA_EnemyStonebreaker")
        : TEXT("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache.BP_ExpeditionLootCache_C"));
}

int32 FGirlSaviorSideChallenge::ActionIndex(const AGirlSaviorExpeditionInteractionPoint* Point) const
{
    if (!Point || bSolved || (GalleryTier && (!GalleryBoard.IsValid() || !GalleryBoard->CanStart()))) { return INDEX_NONE; }
    const int32 Index = Actions.IndexOfByPredicate([Point](const auto& Entry) { return Entry.Get() == Point; });
    return Index != INDEX_NONE && Role == TEXT("ThreeChests") && (SwitchMask & (1 << Index)) ? INDEX_NONE : Index;
}

bool FGirlSaviorSideChallenge::IsThreatPreviewActive(const AGirlSaviorCombatEncounter& Encounter,
    const AGirlSaviorCharacter& Hero) const
{
    const double Now = Encounter.GetWorld()->GetTimeSeconds();
    if (Now >= NextThreatCheckSeconds)
    {
        bThreatPreview = AGirlSaviorExpeditionPuzzle::HasThreatAtPuzzle(Encounter,Hero);
        NextThreatCheckSeconds = Now + .25;
    }
    return bThreatPreview;
}

FText FGirlSaviorSideChallenge::Prompt(int32 Index) const
{
    if (const auto* Board = GalleryBoard.Get())
    {
        if (Board->GetView().Phase == GirlSavior::Gallery::EPhase::Timeout)
        {
            return GalleryTier == 3 ? LOCTEXT("RetryPair", "Повторить пару") : LOCTEXT("RetryGallery", "Повторить");
        }
        return LOCTEXT("StartGallery", "Начать");
    }
    if (Role == TEXT("MagicMirrors"))
    {
        return Index == GirlSavior::Mirrors::FrameCount(MirrorTier)
            ? LOCTEXT("ResetMirrors", "Сбросить зеркала") : LOCTEXT("TurnMirror", "Повернуть зеркало");
    }
    return LOCTEXT("TryChest", "Открыть сундук");
}

FText FGirlSaviorSideChallenge::Status() const
{
    if (TieredRewardLevel())
    {
        return FText::GetEmpty();
    }
    if (bSolved) { return LOCTEXT("SuppliesFound", "Заберите припасы из сундука у ниши."); }
    if (Errors >= 2) { return LOCTEXT("LastSeal", "Осталась целая печать. Откройте сундук с ней."); }
    if (SwitchMask & 1) { return LOCTEXT("CaughtMimic", "Мимик! Сравните оставшиеся замки с оттиском."); }
    if (SwitchMask & 4) { return LOCTEXT("OldBoot", "Только старый сапог. Сравните замки с оттиском."); }
    return LOCTEXT("Inscription", "Припасы под целой печатью");
}

void FGirlSaviorSideChallenge::Refresh(bool bAnimate)
{
    if (Reward.IsValid())
    {
        // The elite uses the cache ledger for one automatic award, with no physical pickup.
        const bool bAutoAward = Role == TEXT("SpurElite");
        Reward->SetActorHiddenInGame(bAutoAward || !bSolved);
        if (bAutoAward && bSolved) { Reward->SetActorEnableCollision(false); }
    }
    if (auto* Gallery = GalleryBoard.Get())
    {
        Gallery->Project(bSolved, bAnimate);
        return;
    }
    if (auto* Board = MirrorBoard.Get())
    {
        Board->Project(SwitchMask, bAnimate);
        return;
    }
    if (auto* Presentation = ChestPresentation.Get())
    {
        Presentation->Project(SwitchMask, bSolved, bAnimate);
        return;
    }
    for (int32 Index = 0; Index < Indicators.Num(); ++Index)
    {
        auto* Indicator = Indicators[Index].Get();
        if (!Indicator) { continue; }
        const bool bTurned = (SwitchMask & (1 << Index)) != 0;
        if (auto* Chest = Cast<AGirlSaviorLootCache>(Indicator))
        {
            Chest->ApplyOpenedVisual(bTurned || (Index == 1 && bSolved), bAnimate);
        }
    }
}

bool FGirlSaviorSideChallenge::IsRewardReady() const
{
    if (GalleryTier) { return bSolved && GalleryBoard.IsValid() && GalleryBoard->IsRewardReady(); }
    return bSolved && (MirrorTier == 0 || (MirrorBoard.IsValid() && MirrorBoard->IsRewardReady()));
}

void FGirlSaviorSideChallenge::UpdateTieredReward(bool bClaimed) const
{
    if (auto* Board = MirrorBoard.Get()) { Board->SetClaimed(bClaimed); }
    if (auto* Gallery = GalleryBoard.Get()) { Gallery->SetClaimed(bClaimed); }
    for (const auto& Sign : TierSigns)
    {
        if (Sign.IsValid()) { Sign->ShowEntrancePreview(TieredRewardLevel(), bClaimed); }
    }
}

bool FGirlSaviorSideChallenge::TryResolve(UGirlSaviorExpeditionLootComponent& Loot, bool bAnimate)
{
    if (bSolved || !Reward.IsValid() || !Loot.TryUnlockPuzzleCache(Cache(RoomId))) { return false; }
    if (Role == TEXT("SpurElite"))
    {
        FText Error;
        if (!Loot.TryOpenCache(Cache(RoomId), Error)) { return false; }
    }
    bSolved = true;
    Refresh(bAnimate);
    return true;
}

bool FGirlSaviorSideChallenge::TryUse(int32 Index, UGirlSaviorExpeditionLootComponent& Loot)
{
    if (bSolved || !Actions.IsValidIndex(Index) || !Actions[Index].IsValid()) { return false; }
    if (GalleryTier) { return GalleryBoard.IsValid() && GalleryBoard->TryStart(); }
    const uint8 Bit = 1 << Index;
    if (Role == TEXT("ThreeChests"))
    {
        if (Index == GirlSavior::ThreeChests::Seal) { return TryResolve(Loot, true); }
        if (SwitchMask & Bit) { return false; }
        ++Errors;
        SwitchMask |= Bit;
    }
    else if (Role == TEXT("MagicMirrors"))
    {
        using namespace GirlSavior::Mirrors;
        const uint8 Previous = SwitchMask;
        SwitchMask = AfterAction(MirrorTier, Previous, Index);
        if (Trace(MirrorTier, SwitchMask).IsSolved(MirrorTier))
        {
            if (TryResolve(Loot, true)) { return true; }
            SwitchMask = Previous;
            return false;
        }
        if (auto* Board = MirrorBoard.Get()) { Board->Project(SwitchMask, true, Index); }
        return true;
    }
    else { return false; }
    Refresh(Role == TEXT("ThreeChests"));
    return true;
}

bool FGirlSaviorSideChallenge::Capture(FGirlSaviorExpeditionCheckpointRoute& Route, const FGirlSaviorRunLootSnapshot& Loot) const
{
    const auto* Chest = Loot.Caches.Find(Cache(RoomId));
    if (!Chest || !Reward.IsValid() || (Chest->bOpened && !bSolved)) { return false; }
    if (IsBattle())
    {
        auto* Side = Route.Runtime.SideContent.FindByPredicate([this](const auto& Row) { return Row.RoomId == RoomId; });
        if (!Side || (!bSolved && !Guardian.IsValid())) { return false; }
        Side->Phase = bSolved ? ESideChallengePhase::Resolved : ESideChallengePhase::Active;
        Side->bRewardClaimed = Chest->bOpened;
    }
    else
    {
        auto* Puzzle = Route.Runtime.Puzzles.FindByPredicate([this](const auto& Row) { return Row.RoomId == RoomId; });
        if (!Puzzle || Puzzle->Awards != Chest->ResolvedAwards) { return false; }
        Puzzle->bSolved = bSolved;
        Puzzle->ErrorCount = Errors;
        Puzzle->bHintUnlocked = Errors >= 2;
        Puzzle->SwitchMask = SwitchMask;
    }
    return true;
}

bool FGirlSaviorSideChallenge::Read(const FGirlSaviorExpeditionCheckpointRoute& Route, FGirlSaviorRunLootInit& Init)
{
    if (IsBattle())
    {
        const auto* Side = Route.Runtime.SideContent.FindByPredicate([this](const auto& Row) { return Row.RoomId == RoomId; });
        if (!Side || Side->Phase == ESideChallengePhase::Ready) { return false; }
        bSolved = Side->Phase == ESideChallengePhase::Resolved;
    }
    else
    {
        const auto* Puzzle = Route.Runtime.Puzzles.FindByPredicate([this](const auto& Row) { return Row.RoomId == RoomId; });
        if (!Puzzle) { return false; }
        // The route already matched the frozen binding, including any pre-step-53 tier I award.
        if (MirrorTier) { Init.RuntimePuzzleCacheAwards.Add(Cache(RoomId), Puzzle->Awards); }
        bSolved = Puzzle->bSolved;
        Errors = Puzzle->ErrorCount;
        SwitchMask = Puzzle->SwitchMask;
        if (GalleryTier)
        {
            if (Puzzle->FamilyId != Role || Puzzle->VariantId != VariantId || Puzzle->Tier != GalleryTier
                || Errors != 0 || SwitchMask || Puzzle->bHintUnlocked || Puzzle->bHintRevealed
                || !Puzzle->InputOrder.IsEmpty()) { return false; }
        }
        else if (Role == TEXT("MagicMirrors") ? Puzzle->FamilyId != Role || Puzzle->VariantId != VariantId
            || Puzzle->Tier != MirrorTier || !GirlSavior::Mirrors::IsValidPose(MirrorTier, SwitchMask)
            || GirlSavior::Mirrors::Trace(MirrorTier, SwitchMask).IsSolved(MirrorTier) != bSolved || Errors != 0
            : (SwitchMask & ~5) != 0 || Errors != int32(SwitchMask & 1) + int32((SwitchMask >> 2) & 1)) { return false; }
    }
    if (bSolved) { Init.RestoredUnlockedPuzzleCacheIds.Add(Cache(RoomId)); }
    return true;
}

#undef LOCTEXT_NAMESPACE
