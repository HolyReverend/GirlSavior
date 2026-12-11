#pragma once

#include "CoreMinimal.h"

class AActor;
class ATriggerBox;
class AGirlSaviorEnemyCharacter;
class AGirlSaviorCameraRoomBounds;
class AGirlSaviorCharacter;
class AGirlSaviorCombatDoor;
class AGirlSaviorCombatEncounter;
class AGirlSaviorCombatRoom;
class AGirlSaviorExpeditionRoute;
class AGirlSaviorExpeditionRoomModule;
class AGirlSaviorLootCache;
class AGirlSaviorRoomConnectionLayout;
class UGirlSaviorExpeditionAssemblyCatalog;
class UGirlSaviorWaveProfile;
struct FGirlSaviorResolvedExpeditionLayout;

enum class EGirlSaviorExpeditionLayoutReadiness : uint8
{
    Pending,
    Ready,
    Failed,
};

class FGirlSaviorExpeditionLayoutMaterializer final
{
public:
    FGirlSaviorExpeditionLayoutMaterializer() = default;
    ~FGirlSaviorExpeditionLayoutMaterializer();
    FGirlSaviorExpeditionLayoutMaterializer(const FGirlSaviorExpeditionLayoutMaterializer&) = delete;
    FGirlSaviorExpeditionLayoutMaterializer& operator=(const FGirlSaviorExpeditionLayoutMaterializer&) = delete;

    bool Begin(const FGirlSaviorResolvedExpeditionLayout& Layout, const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
        AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route, FText& OutError);
    EGirlSaviorExpeditionLayoutReadiness Poll(const AGirlSaviorCharacter& Pawn, FText& OutError) const;
    FTransform GetEntryTransform() const { return EntryTransform; }
    bool MovePlayerStartToEntry();
    void Reset();

private:
    struct FSeam
    {
        FName Id;
        FVector Threshold;
        FVector FirstFloor;
        FVector SecondFloor;
        TWeakObjectPtr<AGirlSaviorCombatDoor> Gate;
        TWeakObjectPtr<AActor> WallCap;
        bool bGated = false;
        bool bSealed = false;
    };

    struct FRoomReadiness
    {
        TWeakObjectPtr<AGirlSaviorCombatRoom> CombatRoom;
        TWeakObjectPtr<AGirlSaviorCameraRoomBounds> CameraBounds;
        TArray<FVector> OpenLandingFloors;
        int32 RequiredClosedGateApproaches = 0;
    };

    struct FMovedActor
    {
        TWeakObjectPtr<AActor> Actor;
        FTransform OriginalTransform;
    };

    bool Build(const FGirlSaviorResolvedExpeditionLayout& Layout, const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
        AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route, FText& OutError);
    bool PlaceRescuePayloads(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        const AGirlSaviorCombatRoom& Start, const AGirlSaviorCombatRoom& Early, const AGirlSaviorCombatRoom& Arena,
        const AGirlSaviorCombatRoom& Final, const AGirlSaviorCombatRoom& Risk, int32 FinalModuleYawQuarterTurns, FText& OutError);
    bool PlaceGatheringPayloads(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        const AGirlSaviorCombatRoom& Start, const AGirlSaviorCombatRoom& Early, const AGirlSaviorCombatRoom& Shared,
        const AGirlSaviorCombatRoom& Final, FName EarlyCacheId, FName SharedCacheId, FText& OutError);
    bool PlaceWeaponSearchPayloads(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        const AGirlSaviorCombatRoom& Start, const AGirlSaviorCombatRoom& Introduction, const AGirlSaviorCombatRoom& Early,
        const AGirlSaviorCombatRoom& Required, const AGirlSaviorCombatRoom& Find,
        const AGirlSaviorCombatRoom& Final, FText& OutError);
    bool PlaceHuntPayloads(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        const AGirlSaviorCombatRoom& Start, const AGirlSaviorCombatRoom& Early,
        const AGirlSaviorCombatRoom& Arena, const AGirlSaviorCombatRoom& Final, FText& OutError);
    bool PlaceReconnaissancePayloads(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        const AGirlSaviorCombatRoom& Start, const AGirlSaviorCombatRoom& Early,
        const AGirlSaviorCombatRoom& First, const AGirlSaviorCombatRoom& Second,
        const AGirlSaviorCombatRoom& Final, FText& OutError);
    bool PlacePuzzle(const FGirlSaviorResolvedExpeditionLayout& Layout, const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
        const AGirlSaviorExpeditionRoomModule& Module, AGirlSaviorExpeditionRoute& Route, FText& OutError);
    bool MoveGroup(AActor& Anchor, TConstArrayView<AActor*> Companions, const FVector& Position,
        const FQuat& RelativeRotation = FQuat::Identity);

    TWeakObjectPtr<AGirlSaviorCombatEncounter> BoundEncounter;
    TWeakObjectPtr<AGirlSaviorExpeditionRoute> BoundRoute;
    TWeakObjectPtr<UGirlSaviorWaveProfile> OriginalActiveRescueProfile;
    TWeakObjectPtr<AActor> HoldingPlayerStart;
    TArray<TWeakObjectPtr<AActor>> SpawnedActors;
    TArray<FMovedActor> MovedActors;
    struct FPlacedEnemyBinding
    {
        TWeakObjectPtr<AGirlSaviorEnemyCharacter> Enemy;
        TWeakObjectPtr<ATriggerBox> OriginalFixtureRoomBounds;
        TArray<FName> OriginalTags;
        FVector SpawnFloor;
    };
    TArray<FPlacedEnemyBinding> PlacedEnemyBindings;
    TMap<TWeakObjectPtr<AGirlSaviorLootCache>, FName> OriginalCacheRoomIds;
    TArray<FSeam> Seams;
    TArray<FRoomReadiness> Rooms;
    FTransform EntryTransform = FTransform::Identity;
    FVector EntryLandingFloor = FVector::ZeroVector;
    FVector OriginalFirstRoomVolumeLocation = FVector::ZeroVector;
    FVector OriginalExitVolumeLocation = FVector::ZeroVector;
    TWeakObjectPtr<AGirlSaviorRoomConnectionLayout> OriginalReconnaissanceLayout;
    FName OriginalReconnaissanceEarlyRoomId;
    FName OriginalReconnaissanceFirstRoomId;
    FName OriginalReconnaissanceSecondRoomId;
    FName OriginalReconnaissanceGateId;
    TMap<FName, FTransform> OriginalReconnaissanceCheckpointLandmarks;
    bool bReconnaissance = false;
    bool bWeaponSearch = false;
    bool bHunt = false;
};
