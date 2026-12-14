#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"

#include "Components/PointLightComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Engine/World.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Puzzles/GirlSaviorThreeChestsPresentation.h"
#include "Expeditions/Puzzles/ThreeChestsLayout.h"
#include "ProceduralMeshComponent.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

#define LOCTEXT_NAMESPACE "GirlSaviorSideChallenge"

using ESideChallengePhase = EGirlSaviorRuntimeCheckpointSideContentPhase;

bool FGirlSaviorSideChallenge::IsBattle(FName RoleId)
{
    return RoleId == TEXT("SpurElite") || RoleId == TEXT("SpurMiniBoss");
}

bool FGirlSaviorSideChallenge::IsChallenge(FName RoleId)
{
    return IsBattle(RoleId) || RoleId == TEXT("ThreeChests") || RoleId == TEXT("MagicMirrors");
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
    if (RoleId == TEXT("BetrayingFloor")) { return FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")); }
    return FSoftObjectPath(IsBattle(RoleId)
        ? TEXT("/Game/Data/DataAssets/Combat/DA_EnemyStonebreaker.DA_EnemyStonebreaker")
        : TEXT("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache.BP_ExpeditionLootCache_C"));
}

int32 FGirlSaviorSideChallenge::ActionIndex(const AGirlSaviorExpeditionInteractionPoint* Point) const
{
    if (!Point || bSolved) { return INDEX_NONE; }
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
    if (Role == TEXT("MagicMirrors"))
    {
        return Index == 0 ? LOCTEXT("MirrorA", "Повернуть первое зеркало") : LOCTEXT("MirrorB", "Повернуть второе зеркало");
    }
    return LOCTEXT("TryChest", "Открыть сундук");
}

FText FGirlSaviorSideChallenge::Status() const
{
    if (Role == TEXT("MagicMirrors"))
    {
        return SwitchMask & 1 ? LOCTEXT("Receiver", "Луч дошёл до второго зеркала. Направьте его на приёмник.")
            : LOCTEXT("Source", "Соедините лучом источник, два зеркала и приёмник.");
    }
    if (bSolved) { return LOCTEXT("SuppliesFound", "Заберите припасы из сундука у ниши."); }
    if (Errors >= 2) { return LOCTEXT("LastSeal", "Осталась целая печать. Откройте сундук с ней."); }
    if (SwitchMask & 1) { return LOCTEXT("CaughtMimic", "Мимик! Сравните оставшиеся замки с оттиском."); }
    if (SwitchMask & 4) { return LOCTEXT("OldBoot", "Только старый сапог. Сравните замки с оттиском."); }
    return LOCTEXT("Inscription", "Припасы под целой печатью");
}

void FGirlSaviorSideChallenge::Refresh(bool bAnimateChoiceLids)
{
    if (Reward.IsValid())
    {
        // The elite uses the cache ledger for one automatic award, with no physical pickup.
        const bool bAutoAward = Role == TEXT("SpurElite");
        Reward->SetActorHiddenInGame(bAutoAward || !bSolved);
        if (bAutoAward && bSolved) { Reward->SetActorEnableCollision(false); }
    }
    if (auto* Presentation = ChestPresentation.Get())
    {
        Presentation->Project(SwitchMask, bSolved, bAnimateChoiceLids);
        return;
    }
    for (int32 Index = 0; Index < Indicators.Num(); ++Index)
    {
        auto* Indicator = Indicators[Index].Get();
        if (!Indicator) { continue; }
        const bool bTurned = (SwitchMask & (1 << Index)) != 0;
        if (Role == TEXT("MagicMirrors"))
        {
            Indicator->SetActorRotation(FRotator(0, bTurned ? 45 : -45, 0));
        }
        else if (auto* Chest = Cast<AGirlSaviorLootCache>(Indicator))
        {
            Chest->ApplyOpenedVisual(bTurned || (Index == 1 && bSolved), bAnimateChoiceLids);
        }
    }
    for (int32 Index = 0; Index < Beams.Num(); ++Index)
    {
        if (auto* Beam = Beams[Index].Get())
        {
            const bool bLit = Index == 0 || (Index == 1 && (SwitchMask & 1))
                || (Index == 2 && bSolved) || (Index == 3 && !(SwitchMask & 1)) || (Index == 4 && SwitchMask == 1);
            Beam->SetActorHiddenInGame(!bLit);
            if (auto* Spill = Beam->FindComponentByClass<UPointLightComponent>())
            {
                Spill->SetVisibility(bLit);
            }
        }
    }
    if (IdleReceiver.IsValid() && LitReceiver.IsValid())
    {
        IdleReceiver->SetVisibility(!bSolved);
        LitReceiver->SetVisibility(bSolved);
    }
}

bool FGirlSaviorSideChallenge::TryResolve(UGirlSaviorExpeditionLootComponent& Loot, bool bAnimateChoiceLids)
{
    if (bSolved || !Reward.IsValid() || !Loot.TryUnlockPuzzleCache(Cache(RoomId))) { return false; }
    if (Role == TEXT("SpurElite"))
    {
        FText Error;
        if (!Loot.TryOpenCache(Cache(RoomId), Error)) { return false; }
    }
    bSolved = true;
    Refresh(bAnimateChoiceLids);
    return true;
}

bool FGirlSaviorSideChallenge::TryUse(int32 Index, UGirlSaviorExpeditionLootComponent& Loot)
{
    if (bSolved || !Actions.IsValidIndex(Index) || !Actions[Index].IsValid()) { return false; }
    const uint8 Bit = 1 << Index;
    if (Role == TEXT("ThreeChests"))
    {
        if (Index == GirlSavior::ThreeChests::Seal) { return TryResolve(Loot, true); }
        if (SwitchMask & Bit) { return false; }
        ++Errors;
        SwitchMask |= Bit;
    }
    else
    {
        SwitchMask ^= Bit;
        if (SwitchMask == 3)
        {
            if (TryResolve(Loot)) { return true; }
            SwitchMask ^= Bit;
            return false;
        }
    }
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
        bSolved = Puzzle->bSolved;
        Errors = Puzzle->ErrorCount;
        SwitchMask = Puzzle->SwitchMask;
        if (Role == TEXT("MagicMirrors") ? SwitchMask > 3 || (SwitchMask == 3) != bSolved || Errors != 0
            : (SwitchMask & ~5) != 0 || Errors != int32(SwitchMask & 1) + int32((SwitchMask >> 2) & 1)) { return false; }
    }
    if (bSolved) { Init.RestoredUnlockedPuzzleCacheIds.Add(Cache(RoomId)); }
    return true;
}

#undef LOCTEXT_NAMESPACE
