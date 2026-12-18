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
class AGirlSaviorExpeditionCampfire;
class AGirlSaviorExpeditionRoute;
class AGirlSaviorExpeditionRoomModule;
class AGirlSaviorLootCache;
class AGirlSaviorRoomConnectionLayout;
class UBoxComponent;
class UStaticMesh;
class UGirlSaviorExpeditionAssemblyCatalog;
class UGirlSaviorWaveProfile;
struct FGirlSaviorResolvedExpeditionLayout;
struct FGirlSaviorResolvedExpeditionPuzzle;
struct FGirlSaviorExpeditionLayoutRecord;
struct FGirlSaviorRuntimeExpeditionPlan;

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

    void SetPassageSocket(const FTransform& WorldSocket, FBox2D OccupiedCamp = FBox2D(FVector2D(-1100, -800), FVector2D(1100, 800)))
    {
        PassageSocket = WorldSocket;
        RetainedCampBounds = OccupiedCamp;
    }
    bool Begin(const FGirlSaviorExpeditionLayoutRecord& Record, const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
        AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route, FText& OutError);
    EGirlSaviorExpeditionLayoutReadiness Poll(const AGirlSaviorCharacter& Pawn, FText& OutError);
    FTransform GetEntryTransform() const { return EntryTransform; }
    bool HasStagedPassageGeometry() const { return !PendingPassageBuild && BoundRoute.IsValid(); }
    bool MovePlayerStartToEntry();
    void Reset();

private:
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    friend class FPassageProjectionTest;
#endif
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

    bool Build(const FGirlSaviorExpeditionLayoutRecord& Record, const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
        AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route, FText& OutError);
    struct FBuildRooms;
    struct FPendingPassageBuild;
    EGirlSaviorExpeditionLayoutReadiness PollPassageBuild(const AGirlSaviorCharacter& Pawn, FText& OutError);
    bool FinishBuild(const FGirlSaviorExpeditionLayoutRecord& Record,
        const UGirlSaviorExpeditionAssemblyCatalog& Catalog, AGirlSaviorCombatEncounter& Encounter,
        AGirlSaviorExpeditionRoute& Route, AGirlSaviorRoomConnectionLayout* Manifest, UStaticMesh* Cube,
        FBuildRooms& LiveRooms, FText& OutError);
    bool SpawnLayoutRooms(const FGirlSaviorExpeditionLayoutRecord& Record,
        const UGirlSaviorExpeditionAssemblyCatalog& Catalog, AGirlSaviorCombatEncounter& Encounter,
        AGirlSaviorExpeditionRoute& Route, AGirlSaviorRoomConnectionLayout& Manifest, UStaticMesh& Cube,
        double SpawnCenterHeightCm, double WidestWaveRadiusCm, int32 FirstRoomIndex, int32 EndRoomIndex,
        FBuildRooms& LiveRooms, FText& OutError);
    bool SpawnLayoutSeamActors(const FGirlSaviorResolvedExpeditionLayout& Layout,
        AGirlSaviorRoomConnectionLayout& Manifest, UStaticMesh& Cube, const FBuildRooms& LiveRooms,
        AGirlSaviorCombatDoor*& FinalGate, AGirlSaviorCombatDoor*& PuzzleGate, FText& OutError);
    void RecordUnlinkedRoomContacts(double LandingDepthCm);
    bool SpawnRuntimeCampfires(const FGirlSaviorResolvedExpeditionLayout& Layout,
        AGirlSaviorExpeditionRoute& Route, const FBuildRooms& LiveRooms, FText& OutError);
    bool SpawnWeaponPassageSupplyCache(const FGirlSaviorRuntimeExpeditionPlan& RuntimePlan,
        AGirlSaviorExpeditionRoute& Route, const FBuildRooms& LiveRooms, FText& OutError);
    bool MoveBranchCues(AGirlSaviorExpeditionRoute& Route,
        const AGirlSaviorExpeditionRoomModule& Fork, const AGirlSaviorExpeditionRoomModule& Merge,
        const FBuildRooms& LiveRooms, bool bGathering, FText& OutError);
    void RegisterEncounterRooms(AGirlSaviorCombatEncounter& Encounter,
        const AGirlSaviorRoomConnectionLayout& Manifest, AGirlSaviorCombatRoom& Start, const FVector& EntryInward);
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
    bool PlacePuzzle(const FGirlSaviorResolvedExpeditionLayout& Layout, const FGirlSaviorResolvedExpeditionPuzzle& Resolved,
        const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
        const AGirlSaviorExpeditionRoomModule& Module, AGirlSaviorExpeditionRoute& Route, FText& OutError);
    bool MoveGroup(AActor& Anchor, TConstArrayView<AActor*> Companions, const FVector& Position,
        const FQuat& RelativeRotation = FQuat::Identity);
    bool MoveRoomPayload(AActor& Anchor, TConstArrayView<AActor*> Companions, const AGirlSaviorCombatRoom& Room,
        const FVector& LegacyOffset, const FVector& SmallRoomOffset, const FQuat& RelativeRotation = FQuat::Identity);
    bool MoveHearth(AGirlSaviorExpeditionCampfire& Hearth, TConstArrayView<AActor*> Companions,
        const AGirlSaviorCombatRoom& Early, const FVector& LegacyOffset);
    void PlaceExitVolume(UBoxComponent& Exit, const AGirlSaviorCombatRoom& Final, const FVector& LegacyOffset);

    bool ResolvePassageProjection(const FGirlSaviorExpeditionLayoutRecord& Record,
        const UGirlSaviorExpeditionAssemblyCatalog& Catalog, FText& OutError);
    bool PlaceStartWard(AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorCombatRoom& Start, FText& OutError);

    TSharedPtr<FPendingPassageBuild> PendingPassageBuild;
    TOptional<FTransform> PassageSocket;
    FBox PassageNavigationBounds = FBox(ForceInit);
    FBox2D RetainedCampBounds = FBox2D(ForceInit);
    FTransform RouteToWorld = FTransform::Identity;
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
    FTransform OriginalFirstRoomVolumeTransform = FTransform::Identity;
    FTransform OriginalExitVolumeTransform = FTransform::Identity;
    FVector OriginalExitVolumeExtent = FVector::ZeroVector;
    TWeakObjectPtr<AGirlSaviorCombatRoom> SmallExitHearthRoom;
    TWeakObjectPtr<AGirlSaviorRoomConnectionLayout> OriginalReconnaissanceLayout;
    FName OriginalReconnaissanceEarlyRoomId;
    FName OriginalReconnaissanceFirstRoomId;
    FName OriginalReconnaissanceSecondRoomId;
    FName OriginalReconnaissanceGateId;
    TMap<FName, FTransform> OriginalReconnaissanceCheckpointLandmarks;
    bool bReconnaissance = false;
    bool bWeaponSearch = false;
    bool bHunt = false;
    bool bHasSmallReturnRooms = false;
};
