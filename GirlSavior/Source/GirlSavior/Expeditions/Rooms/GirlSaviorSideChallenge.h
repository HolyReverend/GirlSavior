#pragma once

#include "CoreMinimal.h"

class AGirlSaviorEnemyCharacter;
class AGirlSaviorCharacter;
class AGirlSaviorCombatEncounter;
class AGirlSaviorExpeditionInteractionPoint;
class AGirlSaviorLootCache;
class AGirlSaviorMusicalPlatesDisplay;
class UGirlSaviorExpeditionLootComponent;
class UGirlSaviorThreeChestsPresentation;
class AGirlSaviorMirrorBoard;
class AGirlSaviorShootingGallery;
struct FGirlSaviorExpeditionCheckpointRoute;
struct FGirlSaviorRunLootInit;
struct FGirlSaviorRunLootSnapshot;

struct FGirlSaviorSideChallenge
{
    FName RoomId;
    FName Role;
    FName VariantId;
    TWeakObjectPtr<AGirlSaviorLootCache> Reward;
    TWeakObjectPtr<AGirlSaviorEnemyCharacter> Guardian;
    TArray<TWeakObjectPtr<AGirlSaviorExpeditionInteractionPoint>> Actions;
    TArray<TWeakObjectPtr<AActor>> Indicators;
    TWeakObjectPtr<AGirlSaviorMirrorBoard> MirrorBoard;
    TArray<TWeakObjectPtr<AGirlSaviorMusicalPlatesDisplay>> TierSigns;
    int32 MirrorTier = 0;
    TWeakObjectPtr<AGirlSaviorShootingGallery> GalleryBoard;
    int32 GalleryTier = 0;
    int32 TieredRewardLevel() const { return GalleryTier ? GalleryTier : MirrorTier; }
    bool IsRewardReady() const;
    void UpdateTieredReward(bool bClaimed) const;
    TWeakObjectPtr<UGirlSaviorThreeChestsPresentation> ChestPresentation;
    TWeakObjectPtr<AGirlSaviorMusicalPlatesDisplay> EntranceSign;
    int32 Errors = 0;
    uint8 SwitchMask = 0;
    bool bSolved = false;

    static bool IsChallenge(FName RoleId);
    static bool IsBattle(FName RoleId);
    static FName Source(FName Room);
    static FName Cache(FName Room);
    static FSoftObjectPath Definition(FName RoleId);
    bool IsBattle() const { return IsBattle(Role); }
    int32 ActionIndex(const AGirlSaviorExpeditionInteractionPoint* Point) const;
    FText Prompt(int32 Index) const;
    FText Status() const;
    bool IsThreatPreviewActive(const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorCharacter& Hero) const;
    mutable double NextThreatCheckSeconds = 0.;
    mutable bool bThreatPreview = false;
    bool TryUse(int32 Index, UGirlSaviorExpeditionLootComponent& Loot);
    bool TryResolve(UGirlSaviorExpeditionLootComponent& Loot, bool bAnimate = false);
    void Refresh(bool bAnimate = false);
    bool Capture(FGirlSaviorExpeditionCheckpointRoute& Route, const FGirlSaviorRunLootSnapshot& Loot) const;
    bool Read(const FGirlSaviorExpeditionCheckpointRoute& Route, FGirlSaviorRunLootInit& Init);
};
