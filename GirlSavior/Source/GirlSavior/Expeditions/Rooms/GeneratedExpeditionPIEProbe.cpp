#if WITH_EDITOR || UE_BUILD_DEVELOPMENT

#include "Algo/Compare.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Expeditions/Puzzles/GirlSaviorShootingGallery.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "ProceduralMeshComponent.h"
#include "Containers/Ticker.h"
#include "Containers/UnrealString.h"
#include "Core/GirlSaviorMainMenu.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Core/UI/GirlSaviorSessionMenuWidget.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "Expeditions/Traps/GirlSaviorBetrayingFloor.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#if WITH_EDITOR
#include "Framework/Application/SlateApplication.h"
#include "ShaderCompiler.h"
#include "ImageUtils.h"
#include "Widgets/SViewport.h"
#endif
#include "GameFramework/CharacterMovementComponent.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "Expeditions/GirlSaviorExpeditionNavigationCue.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/GirlSaviorThreeChestsPresentation.h"
#include "Expeditions/Puzzles/ThreeChestsLayout.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlates.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDisplay.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchLayout.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionTableGenerator.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "UObject/Package.h"
#include "UObject/UObjectIterator.h"

DEFINE_LOG_CATEGORY_STATIC(LogGeneratedExpeditionProbe, Log, All);

namespace
{
const TCHAR CampMap[] = TEXT("/Game/Maps/TestMaps/CampPrototype");
const TCHAR GeneratedMap[] = TEXT("/Game/Maps/TestMaps/RescueLioraGenerated");
const TCHAR PuzzleGateMap[] = TEXT("/Game/Maps/TestMaps/RescueLioraPuzzleGate");
const TCHAR PuzzleSideMap[] = TEXT("/Game/Maps/TestMaps/RescueLioraPuzzleSide");
const TCHAR CheckpointRoundTripFlag[] = TEXT("GirlSaviorWitnessCheckpointRoundTrip");
const FName LioraMission(TEXT("Rescue.Liora"));
const FName ReconMission(TEXT("Reconnaissance.Borderland"));

FName GetProbeMission()
{
    FString Mission;
    return FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbeMission="), Mission) ? FName(*Mission) : LioraMission;
}

bool MatchesLiveRuntimeRoute(const FGirlSaviorExpeditionLayoutRecord& Record, const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    const AGirlSaviorExpeditionRoute& Route, bool bLogGatePose)
{
    const auto* Manifest = Route.GeneratedRoomLayout.Get();
    const auto& Saved = Checkpoint.Route;
    const auto& Layout = Record.Layout;
    if (!Record.RuntimePlan || !Manifest || !Checkpoint.IsStructurallyValid() || !Saved.IsRuntimeGenerated()
        || Checkpoint.RecordVersion != FGirlSaviorExpeditionCheckpoint::RuntimeRouteRecordVersion
        || Checkpoint.RunId != Record.RunId || Checkpoint.DestinationMap != Record.Destination
        || Saved.Assembly.EntryMarkerId != Record.EntryMarkerId || Saved.Assembly.GridStepCm != Layout.GridStepCm
        || Saved.Runtime.PrimaryPath != Record.RuntimePlan->PrimaryPath || Saved.Runtime.AlternatePath != Record.RuntimePlan->AlternatePath
        || Saved.Rooms.Num() != Layout.Rooms.Num() || Saved.Rooms.Num() != Manifest->Rooms.Num()
        || Saved.Connections.Num() != Layout.Connections.Num() || Saved.Connections.Num() != Manifest->Connections.Num())
    {
        return false;
    }
    for (const auto& Room : Saved.Rooms)
    {
        const auto* Placement = Layout.Rooms.FindByPredicate([&Room](const auto& Row) { return Row.SlotId == Room.RoomId; });
        const auto* Module = Manifest->Rooms.FindByPredicate([&Room](const auto& Actor)
            { return IsValid(Actor.Get()) && Actor->RoomInstanceId == Room.RoomId; });
        const FVector Center(Room.GridCenter.X * Layout.GridStepCm, Room.GridCenter.Y * Layout.GridStepCm, 0.0);
        const FQuat Rotation = FRotator(0.0, Room.YawQuarterTurns * 90.0, 0.0).Quaternion();
        if (!Placement || !Module || Placement->VariantId != Room.VariantId || Placement->GridCenter != Room.GridCenter
            || Placement->YawQuarterTurns != Room.YawQuarterTurns || !(*Module)->GetActorLocation().Equals(Center)
            || !(*Module)->GetActorQuat().Equals(Rotation))
        {
            return false;
        }
    }
    for (const auto& Link : Saved.Connections)
    {
        const auto* Placed = Layout.Connections.FindByPredicate([&Link](const auto& Row) { return Row.ConnectionId == Link.ConnectionId; });
        const auto* Live = Manifest->Connections.FindByPredicate([&Link](const auto& Row) { return Row.ConnectionId == Link.ConnectionId; });
        if (!Placed || !Live || Placed->GatePurpose != Link.GatePurpose || Live->First != Link.First || Live->Second != Link.Second
            || Live->InsertKind != Link.InsertKind || !IsValid(Live->InsertActor.Get()))
        {
            return false;
        }
        if (Link.InsertKind == EGirlSaviorRoomInsert::Gate)
        {
            const auto* Door = Cast<AGirlSaviorCombatDoor>(Live->InsertActor.Get());
            if (!Door || Door->IsOpen() != Link.bGateOpen) { return false; }
            const auto* Surface = Door->FindComponentByClass<UProceduralMeshComponent>();
            if (!Surface || !Surface->IsVisible() || Surface->GetNumSections() != 1
                || !IsValid(Surface->GetMaterial(0)) || Surface->GetMaterial(0)->GetFName() != TEXT("MI_AbyssDoor")
                || Door->Visual->IsVisible() || Door->Bounds->IsQueryCollisionEnabled() == Link.bGateOpen
                || Door->IsActorTickEnabled())
            {
                return false;
            }
            const auto& Data = Surface->GetCustomPrimitiveData().Data;
            if (Data.Num() < 3 || Data[1] != (Link.bGateOpen ? 174.f : 0.f)) { return false; }
            if (bLogGatePose)
            {
                UE_LOG(LogTemp, Display, TEXT("Abyss gate %s initial pose %.0f cm, engraving %.0f, blocked %d"),
                    *Link.ConnectionId.ToString(), Data[1], Data[2], Door->Bounds->IsQueryCollisionEnabled());
            }
        }
    }
    return true;
}

bool CheckLiveSmallReturnRooms(const FGirlSaviorExpeditionLayoutRecord& Record, const AGirlSaviorExpeditionRoute& Route,
    int32& OutSmallRooms)
{
    const auto* Plan = Record.RuntimePlan.Get();
    const auto* Manifest = Route.GeneratedRoomLayout.Get();
    if (!Plan || Plan->ProfileRevision < 2 || !Manifest || !Record.Layout.ShapeId.IsNone())
    {
        return false;
    }
    const auto IsSmall = [](const AGirlSaviorExpeditionRoomModule& Module)
    {
        return Module.FootprintInGridSteps == FIntPoint(12, 12);
    };
    const auto HasReturnPoint = [&](FName SourceId, const AGirlSaviorExpeditionInteractionPoint* Point)
    {
        const auto* Binding = Plan->RoomBindings.FindByPredicate([SourceId](const auto& Entry) { return Entry.SourceId == SourceId; });
        const auto* Module = Binding ? Manifest->Rooms.FindByPredicate([&Binding](const auto& Room)
            { return IsValid(Room.Get()) && Room->RoomInstanceId == Binding->RoomId; }) : nullptr;
        if (!Module || !IsSmall(**Module) || !IsValid(Point)) { return false; }
        const FVector Offset = (*Module)->GetActorTransform().InverseTransformPosition(Point->GetActorLocation());
        return FMath::Abs(Offset.X) < 600.0 && FMath::Abs(Offset.Y) < 600.0;
    };
    OutSmallRooms = 0;
    for (const auto& Room : Manifest->Rooms)
    {
        if (IsValid(Room.Get()) && IsSmall(*Room)) { ++OutSmallRooms; }
    }
    if (Plan->ProfileRevision == 4)
    {
        const int32 Count = Plan->SelectedPhysicalRoomCount;
        int32 Guardians = 0;
        int32 Actions = 0;
        for (const auto& Challenge : Route.SideChallenges)
        {
            if (!Challenge.Reward.IsValid() || Challenge.Reward->RequiredRoomId != Challenge.RoomId
                || !Challenge.Reward->IsHidden() || (Challenge.IsBattle() != Challenge.Guardian.IsValid())
                || Challenge.Actions.Num() != (Challenge.IsBattle() ? 0 : Challenge.GalleryTier > 0 ? 1 : Challenge.Role == TEXT("MagicMirrors") && Challenge.MirrorTier == 3 ? 4 : 3))
            {
                return false;
            }
            Guardians += int32(Challenge.IsBattle());
            Actions += Challenge.Actions.Num();
        }
        const auto& Layout = Plan->Layout;
        int32 Bends = 0;
        for (const auto& Spur : Plan->Spurs)
        {
            const auto* Host = Layout.Rooms.FindByPredicate([&Spur](const auto& Room) { return Room.SlotId == Spur.HostRoomId; });
            if (!Host) { return false; }
            bool bBent = false;
            for (const auto Id : Spur.RoomIds)
            {
                const auto* Found = Manifest->Rooms.FindByPredicate([Id](const auto& Entry) { return Entry && Entry->RoomInstanceId == Id; });
                if (!Found || !(*Found)->CombatRoom || (*Found)->CombatRoom->Neighbors.Num() != (Id == Spur.RoomIds.Last() ? 1 : 2))
                {
                    return false;
                }
                const FVector Delta = (*Found)->GetActorLocation() - FVector(Host->GridCenter.X * Layout.GridStepCm, Host->GridCenter.Y * Layout.GridStepCm, 0);
                bBent |= FMath::Abs(Delta.X) > 1 && FMath::Abs(Delta.Y) > 1;
            }
            Bends += int32(bBent);
        }
        const auto Turns = GirlSavior::ExpeditionAssembly::MeasureTableRouteTurns(*Plan);
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Table turns main=%d alternate=%d junctions=%d"),
            Turns.Main, Turns.Alternate, Turns.Junctions);
        if (!Turns.SupportsRoute(*Plan) || Turns.BentSpurs != Bends) { return false; }
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Table detours bent=%d straight=%d"), Bends, Plan->Spurs.Num() - Bends);
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Table world rooms=%d spurs=%d hearths=%d guardians=%d actions=%d floors=%d"),
            Count, Plan->Spurs.Num(), Route.GetCampfires().Num(), Guardians, Actions, Route.RuntimeFloor.IsValid());
        if (Plan->Spurs.Num() != FMath::Max(1, (Count - 1) / 10) || Plan->Spurs.Num() != 1 + Route.SideChallenges.FilterByPredicate([Plan](const auto& Row)
                { return Plan->Spurs.ContainsByPredicate([&Row](const auto& Spur) { return Spur.RoomIds.Last() == Row.RoomId; }); }).Num()
            || Route.GetCampfires().Num() != (Count >= 37 ? 2 : 1)
            || (Count <= 20 && (OutSmallRooms < 3 || OutSmallRooms > 4))) { return false; }
    }
    return Manifest->Rooms.Num() == Plan->SelectedPhysicalRoomCount
        && HasReturnPoint(Plan->Milestones.EarlyExitSourceId, Route.EarlyExtraction)
        && HasReturnPoint(Plan->Milestones.FinalExitSourceId, Route.FinalExtraction);
}

bool MatchesMap(const UWorld& World, const TCHAR* Package)
{
    return UWorld::RemovePIEPrefix(World.GetPackage()->GetName()) == Package;
}

bool Finish(bool bPassed, const FString& Details)
{
    UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_14C_%s %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), *Details);
    FString StartupScenario;
    if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbe="), StartupScenario))
    {
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
    }
    return false;
}

AGirlSaviorExpeditionTable* FindExpeditionTable(UWorld& World)
{
    for (TActorIterator<AGirlSaviorExpeditionTable> It(&World); It; ++It)
    {
        return *It;
    }
    return nullptr;
}

bool ReadCheckpointBanks(TArray<uint8>& BankA, TArray<uint8>& BankB)
{
    FString Profile;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Profile)) { return false; }
    FGuid ProfileId;
    if (!FGuid::ParseExact(Profile, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid()) { return false; }
    const FString Base = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"),
        TEXT("E1_CampaignTest_") + ProfileId.ToString(EGuidFormats::Digits));
    const bool bReadA = FFileHelper::LoadFileToArray(BankA, *(Base + TEXT("_A.sav")), FILEREAD_Silent);
    const bool bReadB = FFileHelper::LoadFileToArray(BankB, *(Base + TEXT("_B.sav")), FILEREAD_Silent);
    return bReadA || bReadB;
}

bool SetInitialWriteFault(UGirlSaviorCampaignSaveSubsystem& Campaign, FGuid CampaignId, bool bFail)
{
#if WITH_DEV_AUTOMATION_TESTS || UE_BUILD_DEVELOPMENT
    return Campaign.SetBankWriteFailureForTests(CampaignId, bFail);
#else
    return false;
#endif
}

bool MoveWitnessOutOfShelter(UWorld& World, AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
    const FVector& Spawn)
{
    const auto* Route = Encounter.GetBoundExpeditionRoute();
    const auto* Entry = Route ? Route->GetEntryRoom() : nullptr;
    if (!Entry) { return false; }
    const auto* Capsule = Hero.GetCapsuleComponent();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(CheckpointEntryWitness), false, &Hero);
    const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
    const auto Channel = Capsule->GetCollisionObjectType();
    const auto Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
    for (int32 Distance = 150; Distance <= 1800; Distance += 150)
    {
        for (int32 Angle = 0; Angle < 360; Angle += 45)
        {
            FVector Destination = Spawn + FVector::ForwardVector.RotateAngleAxis(Angle, FVector::UpVector) * Distance;
            FHitResult Floor;
            if (!Entry->ContainsPoint(Destination)
                || !World.LineTraceSingleByChannel(Floor, Destination, Destination - FVector(0, 0, 150), Channel, Query, Responses)
                || Floor.ImpactNormal.Z < 0.7)
            {
                continue;
            }
            Destination.Z = Floor.ImpactPoint.Z + HalfHeight + 2.0;
            if (Encounter.CrossesSafeAreaWithCapsule(Destination, Destination, Radius, HalfHeight)
                || World.OverlapBlockingTestByChannel(Destination, FQuat::Identity, Channel, Shape, Query, Responses))
            {
                continue;
            }
            return Hero.SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics);
        }
    }
    return false;
}

enum class ECheckpointRoundTripPhase : uint8
{
    FreshLaunch,
    PlayInEntry,
    ReturnToCamp,
    Restore,
    Hold,
    Release
};

constexpr TCHAR SmallCampfireWitnessFlag[] = TEXT("GirlSaviorWitnessSmallCampfire=");

struct FSmallCampfireWitness
{
    enum class EStep : uint8
    {
        Stage, Approach, Unlit, Ignite, Offer, Choose, BurningA, BurningB, NoTorch, Leave, Return, Fading, Spent, Reuse, Save
    };

    FString Mode;
    FString CaptureDirectory;
    FString PendingCapture;
    TWeakObjectPtr<AGirlSaviorExpeditionCampfire> Hearth;
    TWeakObjectPtr<UPointLightComponent> Torch;
    TWeakObjectPtr<AGirlSaviorPlayerController> TestController;
    TSet<TWeakObjectPtr<UGirlSaviorEnemyAttackComponent>> SuspendedAttacks;
    FVector ViewPosition;
    FVector OutsidePosition;
    FVector SeamDestination;
    FVector HearthEntry;
    FName UpgradeId;
    FName SaveRoom;
    int64 GenerationBeforeSeam = 0;
    double CaptureAfter = 0;
    double InteractPressedAt = 0;
    double FrameSampleStart = 0;
    int32 SampleFrames = 0;
    EStep Step = EStep::Stage;
    bool bTorchHidden = false;

    ~FSmallCampfireWitness()
    {
        if (bTorchHidden && Torch.IsValid()) { Torch->SetVisibility(true); }
        if (TestController.IsValid()) { TestController->SetAllowBackgroundViewportInputForTest(false); }
        for (const auto& Attack : SuspendedAttacks)
        {
            if (Attack.IsValid()) { Attack->SetComponentTickEnabled(true); }
        }
    }

    static bool MoveHero(AGirlSaviorCharacter& Hero, const FVector& Position, bool bSweep = false)
    {
        Hero.GetCharacterMovement()->StopMovementImmediately();
        FHitResult Hit;
        if (!Hero.SetActorLocation(Position, bSweep, &Hit, ETeleportType::TeleportPhysics) || Hit.bBlockingHit)
        {
            return false;
        }
        if (const auto* Controller = Cast<APlayerController>(Hero.GetController()))
        {
            if (auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager))
            {
                Camera->RequestFollowSnap();
            }
        }
        return true;
    }

    static void SendInteractKey(AGirlSaviorPlayerController& Controller, UWorld& World, EInputEvent Event)
    {
        Controller.InputKey(FInputKeyEventArgs(World.GetGameViewport()->Viewport, INPUTDEVICEID_NONE, EKeys::E,
            Event, FPlatformTime::Cycles64()));
    }

    bool Capture(const TCHAR* Label, EStep Next, const UWorld& World)
    {
        if (!World.GetGameViewport() || !World.GetGameViewport()->Viewport)
        {
            return Finish(false, TEXT("SmallCampfire witness requires a rendered game viewport."));
        }
        if (FPlatformTime::Seconds() < CaptureAfter || FScreenshotRequest::IsScreenshotRequested()) { return true; }
        PendingCapture = FPaths::Combine(CaptureDirectory, FString(Label) + TEXT(".png"));
        if (IFileManager::Get().FileExists(*PendingCapture))
        {
            return Finish(false, FString::Printf(TEXT("Use a fresh capture directory: %s"), *PendingCapture));
        }
#if WITH_EDITOR
        if (World.WorldType == EWorldType::PIE)
        {
            // A global screenshot can be consumed by an unrelated editor viewport.
            const auto GameViewport = World.GetGameViewport()->GetGameViewportWidget();
            TArray<FColor> Pixels;
            FIntVector Size = FIntVector::ZeroValue;
            if (!GameViewport || !FSlateApplication::Get().TakeScreenshot(GameViewport.ToSharedRef(), Pixels, Size)
                || Size.X <= 0 || Size.Y <= 0 || Pixels.Num() != Size.X * Size.Y)
            {
                return Finish(false, TEXT("Cannot read the actual PIE game viewport."));
            }
            for (auto& Pixel : Pixels) { Pixel.A = 255; }
            TArray64<uint8> Encoded;
            FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Encoded);
            if (Encoded.IsEmpty() || !FFileHelper::SaveArrayToFile(Encoded, *PendingCapture))
            {
                return Finish(false, TEXT("Cannot save the PIE hearth capture."));
            }
        }
        else
#endif
        {
            FScreenshotRequest::RequestScreenshot(PendingCapture, true, false);
        }
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_48_FRAME name=%s t=%.3f"), Label, World.GetTimeSeconds());
        Step = Next;
        CaptureAfter = FPlatformTime::Seconds() + 0.25;
        return true;
    }

    bool TickSave(AGirlSaviorExpeditionRoute& Route, AGirlSaviorCharacter& Hero,
        const FGirlSaviorExpeditionCheckpoint& Checkpoint, int64 Generation)
    {
        const auto ExpectedPhase = Mode == TEXT("SaveBurning") ? EGirlSaviorCampfirePhase::Burning : EGirlSaviorCampfirePhase::Spent;
        if (Hearth->GetCampfirePhase() != ExpectedPhase) { return Finish(false, TEXT("Hearth phase expired before checkpoint.")); }
        if (SaveRoom.IsNone())
        {
            const auto* Row = Checkpoint.Campfires.FindByPredicate([this](const auto& Fire) { return Fire.SourceId == Hearth->SourceId; });
            const FName HearthRoomId = Row ? Row->RoomId : NAME_None;
            const auto* Layout = Route.GeneratedRoomLayout.Get();
            if (!Layout || !Row) { return Finish(false, TEXT("Missing generated hearth layout.")); }
            const auto ResolveEntry = [Layout, &Hero](const FGirlSaviorRoomOpeningRef& Endpoint, FVector& Location)
            {
                const auto* Module = Layout->Rooms.FindByPredicate([&](const auto& Actor)
                    { return Actor && Actor->RoomInstanceId == Endpoint.RoomInstanceId; });
                if (!Module) { return false; }
                const auto* Opening = (*Module)->Openings.FindByPredicate([&](const auto& Candidate)
                    { return Candidate.OpeningId == Endpoint.OpeningId; });
                if (!Opening) { return false; }
                Location = (Opening->EntryTransformLocal * (*Module)->GetActorTransform()).GetLocation();
                Location.Z = (*Module)->GetActorLocation().Z + Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.;
                return true;
            };
            // Generated marker transforms belong to the module openings, not the fixed-map neighbor fields.
            for (const auto& Link : Layout->Connections)
            {
                const bool bFirst = Link.First.RoomInstanceId == HearthRoomId;
                if (!bFirst && Link.Second.RoomInstanceId != HearthRoomId) { continue; }
                const auto& From = bFirst ? Link.First : Link.Second;
                const auto& To = bFirst ? Link.Second : Link.First;
                const auto* Door = Cast<AGirlSaviorCombatDoor>(Link.InsertActor.Get());
                if ((Door && !Door->IsOpen()) || Route.WasCheckpointRoomVisited(To.RoomInstanceId)) { continue; }
                FVector Start;
                if (!ResolveEntry(From, Start) || !ResolveEntry(To, SeamDestination)) { continue; }
                SaveRoom = To.RoomInstanceId;
                HearthEntry = Start;
                GenerationBeforeSeam = Generation;
                CaptureAfter = FPlatformTime::Seconds() + .15;
                UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_48_CROSS from=%s to=%s start=%s destination=%s"),
                    *HearthRoomId.ToString(), *SaveRoom.ToString(), *Start.ToString(), *SeamDestination.ToString());
                return MoveHero(Hero, Start) || Finish(false, TEXT("Cannot reach hearth opening."));
            }
            return Finish(false, TEXT("Hearth has no open connection to an unvisited module."));
        }
        if (!SeamDestination.IsZero())
        {
            const FVector Destination = SeamDestination;
            SeamDestination = FVector::ZeroVector;
            return MoveHero(Hero, Destination, true) || Finish(false, TEXT("Hearth checkpoint seam blocked the hero."));
        }
        if (Generation <= GenerationBeforeSeam) { return true; }
        const auto* Saved = Checkpoint.Campfires.FindByPredicate([this](const auto& Row) { return Row.SourceId == Hearth->SourceId; });
        const bool bSaved = Saved && Saved->Phase == ExpectedPhase && Checkpoint.Marker.RoomId == SaveRoom
            && Checkpoint.Trigger == EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry
            && (UpgradeId.IsNone() || Checkpoint.Upgrades.AcquiredCardIds.Contains(UpgradeId));
        if (!bSaved) { return Finish(false, TEXT("Published checkpoint did not contain the observed hearth state.")); }
        // The staged approach skipped the incoming seam. Cross it on the return so a later
        // camera move within the hearth room cannot publish a new first-entry checkpoint.
        if (SaveRoom != Saved->RoomId && !Route.WasCheckpointRoomVisited(Saved->RoomId))
        {
            SaveRoom = Saved->RoomId;
            GenerationBeforeSeam = Generation;
            SeamDestination = HearthEntry;
            CaptureAfter = FPlatformTime::Seconds() + .15;
            return true;
        }
        UE_LOG(LogGeneratedExpeditionProbe, Display,
            TEXT("GIRLSAVIOR_48_SAVE phase=%s run=%s source=%s generation=%lld marker=%s remaining=%.4f upgrade=%s"),
            *Mode, *Checkpoint.RunId.ToString(EGuidFormats::Digits), *Saved->SourceId.ToString(), Generation,
            *Checkpoint.Marker.MarkerId.ToString(), Saved->BurnRemainingSeconds, *UpgradeId.ToString());
        return Finish(true, FString::Printf(TEXT("scenario=SmallCampfire mode=%s"), *Mode));
    }

    bool Tick(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route, AGirlSaviorPlayerController& Controller,
        const FGirlSaviorExpeditionCheckpoint& Checkpoint, int64 Generation)
    {
        auto* Hero = Encounter.GetHero();
        if (!Hero || !Hero->GetWorld()) { return Finish(false, TEXT("SmallCampfire witness lost its hero.")); }
        UWorld& World = *Hero->GetWorld();
        for (auto* Enemy : Encounter.GetLivingEnemies())
        {
            if (auto* Attack = Enemy->GetAttackComponent(); Attack && Attack->IsComponentTickEnabled())
            {
                SuspendedAttacks.Add(Attack);
                Attack->SetComponentTickEnabled(false);
            }
        }
        if (!PendingCapture.IsEmpty())
        {
            if (IFileManager::Get().FileSize(*PendingCapture) <= 0) { return true; }
            PendingCapture.Reset();
        }
        if (FPlatformTime::Seconds() < CaptureAfter) { return true; }
        if (Step == EStep::Stage)
        {
            Step = EStep::Approach;
            return MoveWitnessOutOfShelter(World, Encounter, *Hero, Hero->GetActorLocation())
                || Finish(false, TEXT("Cannot leave the starting shelter for the hearth."));
        }
        if (Step == EStep::Approach)
        {
            if (Encounter.GetRunState() != EGirlSaviorRunState::Active) { return true; }
            const auto Fires = Route.GetCampfires();
            if (Fires.IsEmpty() || !IsValid(Fires[0]) || !IsValid(Fires[0]->Boundary)
                || Fires[0]->EgressAnchors.IsEmpty() || !IsValid(Fires[0]->EgressAnchors[0]))
            {
                return Finish(false, TEXT("SmallCampfire witness requires the bound hearth, ward and an escape anchor."));
            }
            Hearth = Fires[0];
            Torch = Hero->FindComponentByClass<UPointLightComponent>();
            if (!Torch.IsValid() || !Torch->IsVisible()) { return Finish(false, TEXT("SmallCampfire witness needs the visible hero Torch.")); }
            const FVector Center = Hearth->GetActorLocation();
            OutsidePosition = Hearth->EgressAnchors[0]->GetActorLocation();
            OutsidePosition.Z = Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.;
            ViewPosition = Center + (OutsidePosition - Center).GetSafeNormal2D() * 155.;
            ViewPosition.Z = OutsidePosition.Z;
            if (CaptureDirectory.IsEmpty()) { CaptureDirectory = FPaths::ProjectSavedDir() / TEXT("SmallCampfireWitness"); }
            CaptureDirectory = FPaths::ConvertRelativePathToFull(CaptureDirectory);
            IFileManager::Get().MakeDirectory(*CaptureDirectory, true);
            UE_LOG(LogGeneratedExpeditionProbe, Display,
                TEXT("GIRLSAVIOR_48_SETUP mode=%s map=%s mission=%s run=%s seed=%d source=%s class=%s view=%s exit=%s torchRadius=%.1f attacksTickDisabled=1 diagnosticMovement=1"),
                *Mode, *World.GetMapName(), *Checkpoint.MissionId.ToString(), *Checkpoint.RunId.ToString(EGuidFormats::Digits),
                Checkpoint.Route.Assembly.Seed, *Hearth->SourceId.ToString(), *Hearth->GetClass()->GetPathName(),
                *ViewPosition.ToString(), *OutsidePosition.ToString(),
                Torch->AttenuationRadius);
            if (!MoveHero(*Hero, ViewPosition)) { return Finish(false, TEXT("Cannot stage the hearth approach.")); }
            CaptureAfter = FPlatformTime::Seconds() + 0.75;
            Step = EStep::Unlit;
            return true;
        }
        if (!Hearth.IsValid() || !Torch.IsValid()) { return Finish(false, TEXT("SmallCampfire witness lost its hearth or Torch.")); }
        const auto Phase = Hearth->GetCampfirePhase();
        const bool bProtected = Hearth->Boundary->IsProtectionActive();
        FText Error;
        switch (Step)
        {
        case EStep::Unlit:
            return Capture(TEXT("48-Unlit"), EStep::Ignite, World);
        case EStep::Ignite:
            if (!Hearth->IsPawnInReach(*Hero))
            {
                FVector Closer = Hero->GetActorLocation();
                const FVector ToHearth = Hearth->GetActorLocation() - Closer;
                if (ToHearth.Size2D() < 30.) { return Finish(false, TEXT("Hearth interaction volume inaccessible.")); }
                Closer += ToHearth.GetSafeNormal2D() * 30.;
                CaptureAfter = FPlatformTime::Seconds() + .10;
                return MoveHero(*Hero, Closer, true) || Finish(false, TEXT("Blocked approaching the hearth."));
            }
            if (Phase != EGirlSaviorCampfirePhase::Unlit || bProtected || !Hearth->CanIgnite(Encounter)
                || Route.GetInteractionView(*Hero).Prompt.IsEmpty())
            {
                return Finish(false, FString::Printf(TEXT("Unlit hearth lacks prompt. phase=%d protected=%d canIgnite=%d state=%d"),
                    int32(Phase), bProtected, Hearth->CanIgnite(Encounter), int32(Encounter.GetRunState())));
            }
            if (Mode == TEXT("Manual"))
            {
                UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_48_MANUAL ready for mapped interaction"));
                return false;
            }
            TestController = &Controller;
            Controller.SetAllowBackgroundViewportInputForTest(true);
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            if (!Controller.CanUseGameplayInput()) { return true; }
            SendInteractKey(Controller, World, IE_Pressed);
            InteractPressedAt = FPlatformTime::Seconds();
            Step = EStep::Offer;
            return true;
        case EStep::Offer:
        {
            if (InteractPressedAt != 0)
            {
                if (FPlatformTime::Seconds() - InteractPressedAt < 0.12) { return true; }
                SendInteractKey(Controller, World, IE_Released);
                InteractPressedAt = 0;
                if (!MoveHero(*Hero, ViewPosition)) { return Finish(false, TEXT("Cannot frame the burning hearth.")); }
                if (Phase == EGirlSaviorCampfirePhase::Unlit)
                {
                    return Finish(false, TEXT("Mapped E did not ignite the reachable hearth."));
                }
            }
            const auto* Run = Encounter.GetExpeditionUpgradeRun();
            const auto* Offer = Run ? Run->GetPendingOffer() : nullptr;
            if (Offer && World.IsPaused())
            {
                return Capture(TEXT("48-Offer"), EStep::Choose, World);
            }
            if (!Run && Phase == EGirlSaviorCampfirePhase::Burning) { Step = EStep::BurningA; }
            return true;
        }
        case EStep::Choose:
        {
            const auto* Run = Encounter.GetExpeditionUpgradeRun();
            const auto* Offer = Run ? Run->GetPendingOffer() : nullptr;
            if (!Offer || Offer->CardIds.IsEmpty() || Offer->Source.InstanceId != Hearth->SourceId)
            {
                return Finish(false, TEXT("Ignition did not open the expected paused upgrade offer."));
            }
            const auto Source = Offer->Source;
            UpgradeId = Offer->CardIds[0];
            Step = EStep::BurningA;
            return (Encounter.TryConfirmExpeditionUpgrade(Controller, Checkpoint.RunId, Source, UpgradeId, Error)
                && Run->GetAcquiredCardIds().Contains(UpgradeId)) || Finish(false, Error.ToString());
        }
        case EStep::BurningA:
            if (World.IsPaused()) { return true; }
            if (Phase != EGirlSaviorCampfirePhase::Burning || !bProtected || !Hearth->HearthLight->IsVisible()
                || !Hearth->IsHeroInsideBoundary(*Hero))
            {
                return Finish(false, TEXT("Ignition did not enable the visible protected ward."));
            }
            if (Mode == TEXT("SaveBurning")) { Step = EStep::Save; return true; }
            return Capture(TEXT("48-BurningA"), EStep::BurningB, World);
        case EStep::BurningB:
            return Capture(TEXT("48-BurningB"), EStep::NoTorch, World);
        case EStep::NoTorch:
            if (!bTorchHidden)
            {
                Torch->SetVisibility(false);
                bTorchHidden = true;
                CaptureAfter = FPlatformTime::Seconds() + 0.35;
                return true;
            }
            return Capture(TEXT("48-Burning-TorchHidden"), EStep::Leave, World);
        case EStep::Leave:
            Torch->SetVisibility(true);
            bTorchHidden = false;
            Step = EStep::Return;
            return MoveHero(*Hero, OutsidePosition, true) || Finish(false, TEXT("Hearth escape was obstructed."));
        case EStep::Return:
            if (!bProtected || Hearth->IsHeroInsideBoundary(*Hero))
            {
                return Finish(false, TEXT("Hearth escape did not leave the active ward."));
            }
            Step = EStep::Fading;
            return MoveHero(*Hero, ViewPosition, true) || Finish(false, TEXT("Returning to the hearth was obstructed."));
        case EStep::Fading:
            if (!Hearth->IsHeroInsideBoundary(*Hero) || Phase != EGirlSaviorCampfirePhase::Burning || !bProtected)
            {
                return Finish(false, TEXT("Returned hero missed the active ward or fade."));
            }
            if (FrameSampleStart == 0.) { FrameSampleStart = FPlatformTime::Seconds(); }
            ++SampleFrames;
            if (Hearth->GetRemainingBurnSeconds() > Hearth->FadeWarningSeconds * .38) { return true; }
            if (!Route.GetInteractionView(*Hero).CampfireFadeSeconds.IsSet()) { return Finish(false, TEXT("Missing fade timer.")); }
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_48_SCENE frames=%d meanMs=%.3f"),
                SampleFrames, (FPlatformTime::Seconds()-FrameSampleStart)*1000. / SampleFrames);
            return Capture(TEXT("48-Fading"), EStep::Spent, World);
        case EStep::Spent:
            if (Phase != EGirlSaviorCampfirePhase::Spent) { return true; }
            if (bProtected || Hearth->HearthLight->IsVisible() || Hearth->CanIgnite(Encounter)
                || !Route.GetInteractionView(*Hero).bCampfireSpentNearby)
            {
                return Finish(false, TEXT("Spent hearth kept protection, light or ignition."));
            }
            if (!Hearth->IsPawnInReach(*Hero))
            {
                FVector Reach = Hearth->GetActorLocation() + (ViewPosition - Hearth->GetActorLocation()).GetSafeNormal2D() * 60.;
                Reach.Z = ViewPosition.Z;
                return MoveHero(*Hero, Reach) || Finish(false, TEXT("Cannot approach the spent hearth."));
            }
            SendInteractKey(Controller, World, IE_Pressed);
            InteractPressedAt = FPlatformTime::Seconds();
            Step = EStep::Reuse;
            return true;
        case EStep::Reuse:
            if (FPlatformTime::Seconds() - InteractPressedAt < 0.12) { return true; }
            SendInteractKey(Controller, World, IE_Released);
            if (!MoveHero(*Hero, ViewPosition)) { return Finish(false, TEXT("Cannot frame ash.")); }
            if (Hearth->GetCampfirePhase() != EGirlSaviorCampfirePhase::Spent || Hearth->Boundary->IsProtectionActive())
            {
                return Finish(false, TEXT("Spent hearth could be reused."));
            }
            return Capture(TEXT("48-Spent"), EStep::Save, World);
        case EStep::Save:
            return Mode == TEXT("Live")
                ? Finish(true, FString::Printf(TEXT("scenario=SmallCampfire mode=Live source=%s upgrade=%s escape=1 reuseRejected=1"),
                    *Hearth->SourceId.ToString(), *UpgradeId.ToString()))
                : TickSave(Route, *Hero, Checkpoint, Generation);
        default:
            return Finish(false, TEXT("Unexpected SmallCampfire witness step."));
        }
    }
};

struct FThreeChests51Witness
{
    enum class EStep : uint8
    {
        LeaveShelter, Approach, Choose, JunkApex, ChooseMimic, MimicRise, ChooseSeal,
        Pulse, Slide, Closed, Claim, Claimed, FinishAfterCapture
    };

    FString Mode;
    FString CaptureDirectory;
    FString PendingCapture;
    EStep Step = EStep::LeaveShelter;
    FName RoomId;
    FVector ApproachPosition;
    double StageStartedSeconds = 0.0;
    int64 GenerationBeforeInteraction = 0;
    FGirlSaviorRunBagState InitialBag;
    TArray<FGirlSaviorMaterialAward> FrozenAwards;
    uint8 ExpectedMask = 0;
    bool bExpectedSolved = false;
    bool bExpectedClaimed = false;

    bool FinishWitness(bool bPassed, const FString& Details) const
    {
        return Finish(bPassed, FString::Printf(TEXT("scenario=ThreeChests51 mode=%s stage=%u %s"),
            *Mode, uint32(Step), *Details));
    }

    static bool MoveHero(AGirlSaviorCharacter& Hero, FVector Position)
    {
        Position.Z = Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0;
        return Hero.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
    }

    bool Capture(const UWorld& World, const TCHAR* Filename, EStep Next, double ElapsedSeconds,
        const TCHAR* Scenario = TEXT("ThreeChests51"))
    {
        const auto FailCapture = [&](const FString& Reason)
        {
            return Finish(false, FString::Printf(TEXT("scenario=%s mode=%s stage=%u %s"), Scenario, *Mode, uint32(Step), *Reason));
        };
        auto* Viewport = World.GetGameViewport();
        if (!Viewport || !Viewport->Viewport) { return FailCapture(TEXT("requires a rendered game viewport")); }
        PendingCapture = CaptureDirectory / Filename;
        if (IFileManager::Get().FileExists(*PendingCapture))
        {
            return FailCapture(FString::Printf(TEXT("use a fresh capture directory: %s"), *PendingCapture));
        }
#if WITH_EDITOR
        if (World.WorldType == EWorldType::PIE)
        {
            const auto GameViewport = Viewport->GetGameViewportWidget();
            TArray<FColor> Pixels;
            FIntVector Size = FIntVector::ZeroValue;
            if (!GameViewport || !FSlateApplication::Get().TakeScreenshot(GameViewport.ToSharedRef(), Pixels, Size)
                || Size.X <= 0 || Size.Y <= 0 || Pixels.Num() != Size.X * Size.Y)
            {
                return FailCapture(TEXT("cannot read the PIE game viewport"));
            }
            for (auto& Pixel : Pixels) { Pixel.A = 255; }
            TArray64<uint8> Encoded;
            FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Encoded);
            if (Encoded.IsEmpty() || !FFileHelper::SaveArrayToFile(Encoded, *PendingCapture))
            {
                return FailCapture(TEXT("cannot save the PIE capture"));
            }
        }
        else
#endif
        {
            FScreenshotRequest::RequestScreenshot(PendingCapture, true, false);
        }
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("%s capture=%s elapsedSeconds=%.3f"), Scenario, Filename, ElapsedSeconds);
        Step = Next;
        return true;
    }

    bool MatchesBag(const FGirlSaviorRunBagState& Bag) const
    {
        auto ExpectedMaterials = InitialBag.MaterialCounts;
        if (bExpectedClaimed)
        {
            for (const auto& Award : FrozenAwards) { ExpectedMaterials.FindOrAdd(Award.MaterialId) += Award.Count; }
        }
        return ExpectedMaterials.OrderIndependentCompareEqual(Bag.MaterialCounts)
            && InitialBag.IndividualFinds == Bag.IndividualFinds;
    }

    bool CheckLive(const FGirlSaviorSideChallenge& Row, const UGirlSaviorExpeditionLootComponent& Loot) const
    {
        const FName CacheId = FGirlSaviorSideChallenge::Cache(RoomId);
        return Row.SwitchMask == ExpectedMask && Row.Errors == (ExpectedMask & 1) + ((ExpectedMask >> 2) & 1)
            && Row.bSolved == bExpectedSolved && Loot.IsPuzzleCacheUnlocked(CacheId) == bExpectedSolved
            && Loot.IsCacheOpened(CacheId) == bExpectedClaimed && MatchesBag(Loot.GetBagState());
    }

    bool HasCommittedState(const FGirlSaviorExpeditionCheckpoint& Checkpoint, int64 Generation) const
    {
        if (Generation <= GenerationBeforeInteraction
            || Checkpoint.Trigger != EGirlSaviorExpeditionCheckpointTrigger::SideChallengeUpdated
            || Checkpoint.Marker.RoomId != RoomId)
        {
            return false;
        }
        const FName CacheId = FGirlSaviorSideChallenge::Cache(RoomId);
        const auto* Puzzle = Checkpoint.Route.Runtime.Puzzles.FindByPredicate([this](const auto& Row) { return Row.RoomId == RoomId; });
        const auto* Cache = Checkpoint.Loot.Caches.Find(CacheId);
        return Puzzle && Puzzle->SwitchMask == ExpectedMask && Puzzle->bSolved == bExpectedSolved
            && Puzzle->bHintUnlocked == (ExpectedMask == 5)
            && Puzzle->ErrorCount == (ExpectedMask & 1) + ((ExpectedMask >> 2) & 1)
            && Puzzle->Awards == FrozenAwards && Cache && Cache->ResolvedAwards == FrozenAwards
            && Cache->bOpened == bExpectedClaimed && MatchesBag(Checkpoint.MakeLiveLootSnapshot().Bag)
            && Checkpoint.IsStructurallyValid();
    }

    bool Choose(AGirlSaviorCharacter& Hero, AGirlSaviorExpeditionRoute& Route, const FGirlSaviorSideChallenge& Row,
        const UGirlSaviorExpeditionLootComponent& Loot, int32 ActionIndex, EStep Next, int64 Generation, double Now)
    {
        const auto* Action = Row.Actions[ActionIndex].Get();
        if (!Action || !MoveHero(Hero, Action->GetActorLocation() - Action->GetActorRightVector() * 62.))
        {
            return FinishWitness(false, FString::Printf(TEXT("cannot position at action=%d"), ActionIndex));
        }
        FText Error;
        if (!Route.TryInteract(Hero, Error))
        {
            return FinishWitness(false, FString::Printf(TEXT("action=%d rejected reason=%s"), ActionIndex, *Error.ToString()));
        }
        bExpectedSolved = ActionIndex == 1;
        if (bExpectedSolved && (!Row.Reward->IsHidden() || !MoveHero(Hero,Row.Reward->GetActorLocation())
            || Route.TryInteract(Hero,Error) || !MoveHero(Hero,Action->GetActorLocation() - Action->GetActorRightVector() * 62.)))
        {
            return FinishWitness(false,TEXT("hidden reward was already actionable or positioning failed"));
        }
        if (!bExpectedSolved) { ExpectedMask |= 1 << ActionIndex; }
        if (!CheckLive(Row, Loot) || Route.TryInteract(Hero, Error) || !CheckLive(Row, Loot))
        {
            return FinishWitness(false, FString::Printf(TEXT("invalid live mask, bag or duplicate response for action=%d"), ActionIndex));
        }
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("ThreeChests51 action=%d mask=%u solved=%d previousElapsedSeconds=%.3f"),
            ActionIndex, uint32(ExpectedMask), bExpectedSolved, Now - StageStartedSeconds);
        GenerationBeforeInteraction = Generation;
        StageStartedSeconds = Now;
        Step = Next;
        return true;
    }

    bool Tick(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        const FGirlSaviorExpeditionCheckpoint& Checkpoint, int64 Generation)
    {
        auto* Hero = Encounter.GetHero();
        if (!Hero) { return FinishWitness(false, TEXT("missing expedition hero")); }
        auto& World = *Encounter.GetWorld();
        const double Now = World.GetTimeSeconds();
        if (Step == EStep::LeaveShelter)
        {
            if (!MoveWitnessOutOfShelter(World, Encounter, *Hero, Hero->GetActorLocation()))
            {
                return FinishWitness(false, TEXT("could not leave the starting shelter"));
            }
            Step = EStep::Approach;
            return true;
        }
        if (Encounter.GetRunState() != EGirlSaviorRunState::Active) { return true; }
        const auto* Row = Route.SideChallenges.FindByPredicate([](const auto& Entry) { return Entry.Role == TEXT("ThreeChests"); });
        if (!Row || Row->Actions.Num() != 3 || !Row->Reward.IsValid())
        {
            return FinishWitness(false, TEXT("missing Three Chests binding"));
        }
        const auto& Loot = Encounter.GetExpeditionLoot();
        if (RoomId.IsNone())
        {
            RoomId = Row->RoomId;
            const auto* Room = Encounter.Rooms.FindByPredicate([this](const auto& Entry)
                { return IsValid(Entry.Get()) && Entry->RoomId == RoomId; });
            const auto* Puzzle = Checkpoint.Route.Runtime.Puzzles.FindByPredicate([this](const auto& Entry) { return Entry.RoomId == RoomId; });
            const auto* Cache = Checkpoint.Loot.Caches.Find(FGirlSaviorSideChallenge::Cache(RoomId));
            if (!Room || !Puzzle || Puzzle->Tier != 1 || Puzzle->Awards.IsEmpty() || !Cache
                || Cache->ResolvedAwards != Puzzle->Awards || Checkpoint.Route.Assembly.Seed != 1)
            {
                return FinishWitness(false, TEXT("incorrect room, seed, tier or frozen award"));
            }
            FrozenAwards = Cache->ResolvedAwards;
            InitialBag = Loot.GetBagState();
            ApproachPosition = (*Room)->GetActorLocation() + FVector(-270, -270, 0);
            if (!MoveHero(*Hero, ApproachPosition) || !CheckLive(*Row, Loot) || !Row->Reward->IsHidden())
            {
                return FinishWitness(false, TEXT("invalid starting state or approach placement"));
            }
            StageStartedSeconds = Now;
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("ThreeChests51 placement=teleport run=%s room=%s variant=%s tier=%d seed=%d"),
                *Checkpoint.RunId.ToString(EGuidFormats::Digits), *RoomId.ToString(), *Row->VariantId.ToString(), Puzzle->Tier, Checkpoint.Route.Assembly.Seed);
            return true;
        }
        const auto* Current = Encounter.GetCurrentRoom();
        if (!Current || Current->RoomId != RoomId || FScreenshotRequest::IsScreenshotRequested()) { return true; }
        if (!PendingCapture.IsEmpty())
        {
            if (IFileManager::Get().FileSize(*PendingCapture) <= 0)
            {
                return FinishWitness(false, FString::Printf(TEXT("missing capture: %s"), *PendingCapture));
            }
            PendingCapture.Reset();
        }
#if WITH_EDITOR
        if (Step == EStep::Approach && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
        {
            StageStartedSeconds = Now;
            return true;
        }
#endif
        const double Elapsed = Now - StageStartedSeconds;
        switch (Step)
        {
        case EStep::Approach:
            if (Elapsed >= .75) { return Capture(World, TEXT("01-Approach.png"), EStep::Choose, Elapsed); }
            break;
        case EStep::Choose:
            return Mode == TEXT("SealFirst")
                ? Choose(*Hero, Route, *Row, Loot, 1, EStep::Pulse, Generation, Now)
                : Choose(*Hero, Route, *Row, Loot, 2, EStep::JunkApex, Generation, Now);
        case EStep::JunkApex:
            if (Elapsed >= .48)
            {
                return Capture(World, TEXT("02-JunkApex.png"),
                    Mode == TEXT("SaveWrong") ? EStep::FinishAfterCapture : EStep::ChooseMimic, Elapsed);
            }
            break;
        case EStep::ChooseMimic:
            return Choose(*Hero, Route, *Row, Loot, 0, EStep::MimicRise, Generation, Now);
        case EStep::MimicRise:
            if (Elapsed >= .34) { return Capture(World, TEXT("03-MimicRise.png"), EStep::ChooseSeal, Elapsed); }
            break;
        case EStep::ChooseSeal:
            return Choose(*Hero, Route, *Row, Loot, 1, EStep::Pulse, Generation, Now);
        case EStep::Pulse:
            if (Elapsed >= .42) { return Capture(World, TEXT("04-SolvedPulse.png"), EStep::Slide, Elapsed); }
            break;
        case EStep::Slide:
            if (Elapsed >= .8)
            {
                return Capture(World, TEXT("05-CacheSlide.png"), Mode == TEXT("SealFirst") ? EStep::Claim : EStep::Closed, Elapsed);
            }
            break;
        case EStep::Closed:
            if (Elapsed < 1.25 || !HasCommittedState(Checkpoint, Generation)) { break; }
            if (!CheckLive(*Row, Loot) || Row->Reward->IsHidden())
            {
                return FinishWitness(false, TEXT("cache not available and unclaimed after solving"));
            }
            return Capture(World, TEXT("06-RewardClosed.png"),
                Mode == TEXT("SaveSolved") ? EStep::FinishAfterCapture : EStep::Claim, Elapsed);
        case EStep::Claim:
            return Claim(*Hero, Route, *Row, Loot, Generation, Now);
        case EStep::Claimed:
            if (Elapsed < .75 || !HasCommittedState(Checkpoint, Generation)) { break; }
            return Capture(World, TEXT("07-Claimed.png"), EStep::FinishAfterCapture, Elapsed);
        case EStep::FinishAfterCapture:
            if (HasCommittedState(Checkpoint, Generation)) { return FinishCommitted(Checkpoint, Generation); }
            break;
        default:
            break;
        }
        return true;
    }

    bool Claim(AGirlSaviorCharacter& Hero, AGirlSaviorExpeditionRoute& Route, const FGirlSaviorSideChallenge& Row,
        const UGirlSaviorExpeditionLootComponent& Loot, int64 Generation, double Now)
    {
        FText Error;
        if (!MoveHero(Hero, Row.Reward->GetActorTransform().TransformPosition({97,-54,0})) || !Route.TryInteract(Hero, Error))
        {
            return FinishWitness(false, FString::Printf(TEXT("reward claim rejected reason=%s"), *Error.ToString()));
        }
        bExpectedClaimed = true;
        if (!CheckLive(Row, Loot) || Route.TryInteract(Hero, Error) || !CheckLive(Row, Loot))
        {
            return FinishWitness(false, TEXT("incorrect reward credit or duplicate claim"));
        }
        GenerationBeforeInteraction = Generation;
        StageStartedSeconds = Now;
        Step = EStep::Claimed;
        return true;
    }

    bool FinishCommitted(const FGirlSaviorExpeditionCheckpoint& Checkpoint, int64 Generation) const
    {
        return FinishWitness(true, FString::Printf(TEXT("run=%s room=%s marker=%s generation=%lld generationBefore=%lld mask=%u solved=%d claimed=%d awardRows=%d"),
            *Checkpoint.RunId.ToString(EGuidFormats::Digits), *RoomId.ToString(), *Checkpoint.Marker.MarkerId.ToString(),
            Generation, GenerationBeforeInteraction, uint32(ExpectedMask), bExpectedSolved, bExpectedClaimed, FrozenAwards.Num()));
    }
};

#include "MusicalPlates52Witness.inl"
#include "MagicMirrors53Witness.inl"
#include "Gallery54Witness.inl"

struct FTableLaunchProbe
{
    TUniquePtr<FMusicalPlates52Witness> MusicalPlates52;
    TUniquePtr<FMagicMirrors53Witness> MagicMirrors53;
    TUniquePtr<FGallery54Witness> Gallery54;
    TUniquePtr<FSmallCampfireWitness> SmallCampfire;
    TUniquePtr<FThreeChests51Witness> ThreeChests51;
    FName ManualPuzzle;
    FName ManualPuzzleRoom;
    double ManualArrivalSeconds = 0;

    bool TickManualPuzzle(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route)
    {
        auto* Hero = Encounter.GetHero();
        if (!Hero) { return true; }
        if (!bSideRunStarted)
        {
            bSideRunStarted = MoveWitnessOutOfShelter(*Encounter.GetWorld(), Encounter, *Hero, Hero->GetActorLocation());
            return bSideRunStarted || Finish(false, TEXT("Cannot leave the starting shelter"));
        }
        if (Encounter.GetRunState() != EGirlSaviorRunState::Active) { return true; }
        if (ManualPuzzleRoom.IsNone())
        {
            FVector Destination;
            if (ManualPuzzle == TEXT("Door") && Route.FixedPuzzle && Route.FixedPuzzle->RequestPoint)
            {
                ManualPuzzleRoom = Route.FixedPuzzle->RoomId;
                Destination = Route.FixedPuzzle->RequestPoint->GetActorLocation() - FVector(75, 0, 0);
            }
            else if (ManualPuzzle == TEXT("Plates") && Route.FixedSidePuzzle && Route.FixedSidePuzzle->ShowPoint)
            {
                ManualPuzzleRoom = Route.FixedSidePuzzle->RoomId;
                Destination = FVector::ZeroVector;
                for (const auto& Plate : Route.FixedSidePuzzle->Plates)
                {
                    if (!IsValid(Plate)) { return Finish(false, TEXT("Missing manual plate")); }
                    Destination += Plate->GetActorLocation();
                }
                Destination /= UGirlSaviorMusicalPlatesDefinition::SymbolCount;
            }
            else
            {
                const auto* Challenge = Route.SideChallenges.FindByPredicate([this](const auto& Row)
                {
                    return Row.Role == ManualPuzzle && !Row.bSolved;
                });
                if (!Challenge || Challenge->Actions.IsEmpty() || !Challenge->Actions[0].IsValid())
                {
                    return Finish(false, TEXT("Missing manual puzzle in the selected route"));
                }
                ManualPuzzleRoom = Challenge->RoomId;
                const auto* Room = Encounter.Rooms.FindByPredicate([this](const auto& Entry)
                {
                    return IsValid(Entry.Get()) && Entry->RoomId == ManualPuzzleRoom;
                });
                if (!Room) { return Finish(false, TEXT("Missing manual puzzle room")); }
                Destination = Challenge->GalleryTier ? Challenge->Actions[0]->GetActorLocation()
                    : (*Room)->GetActorLocation() + (ManualPuzzle == TEXT("MagicMirrors")
                    ? FRotator(0,45,0).RotateVector(Challenge->MirrorTier == 3 ? FVector(-120,65,0) : FVector(-222,-58,0))
                    : FVector(-270, -270, 0));
            }
            Destination.Z = Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2;
            if (!Hero->SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics))
            {
                return Finish(false, TEXT("Manual puzzle placement failed"));
            }
            ManualArrivalSeconds = Encounter.GetWorld()->GetTimeSeconds();
            return true;
        }
        const auto* Current = Encounter.GetCurrentRoom();
        if (!Current || Current->RoomId != ManualPuzzleRoom
            || Encounter.GetWorld()->GetTimeSeconds() - ManualArrivalSeconds < .75) { return true; }
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Manual puzzle ready: %s room=%s hero=%s"),
            *ManualPuzzle.ToString(), *ManualPuzzleRoom.ToString(), *Hero->GetActorLocation().ToString());
        return false;
    }

    TWeakObjectPtr<UGameInstance> Instance;
    TWeakObjectPtr<UWorld> OriginalCamp;
    TWeakObjectPtr<UWorld> FreshExpedition;
    TWeakObjectPtr<UWorld> ResumedExpedition;
    FString Expected;
    FName MissionId;
    double DeadlineSeconds = 0.0;
    double RejectCheckSeconds = 0.0;
    double GeneratedHoldSinceSeconds = 0.0;
    bool bSawRecovery = false;
    bool bSawInitialHold = false;
    int32 ExpectedPathLength = 0;
    FString ExpectedPuzzleRole;
    FString ExpectedDestination;
    bool bCheckSmallReturns = false;
    TArray<FName> DraftAbilities;
    TArray<FName> UnlockedWeapons;
    TArray<FName> RescuedHeroines;
    TMap<FName, int32> Warehouse;
    int32 ExpeditionReceipts = 0;
    int32 RescueReceipts = 0;
    bool bCheckpointRoundTrip = false;
    ECheckpointRoundTripPhase CheckpointPhase = ECheckpointRoundTripPhase::FreshLaunch;
    FGirlSaviorExpeditionCheckpoint InitialCheckpoint;
    FGuid CheckpointCampaignId;
    int64 CheckpointGeneration = 0;
    FVector FreshSpawn = FVector::ZeroVector;
    FVector HeldSpawn = FVector::ZeroVector;
    double HoldStartedSeconds = 0.0;
    double HeldWorldSeconds = 0.0;
    double ObservedHoldSeconds = 0.0;
    TArray<uint8> InitialBankA;
    TArray<uint8> InitialBankB;
    bool bSawInvalidContentRejection = false;
    bool bRetriedInitialWrite = false;
    bool bInitialWriteFaultArmed = false;
    TArray<FGirlSaviorGeneratedDepartureGeometry> InitialDepartureHistory;

    ~FTableLaunchProbe()
    {
        if (bInitialWriteFaultArmed && Instance.IsValid())
        {
            const auto* Profile = Instance->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
            if (auto* Campaign = Profile ? Profile->GetCampaignSave() : nullptr)
            {
                SetInitialWriteFault(*Campaign, CheckpointCampaignId, false);
            }
        }
    }

    bool CampaignProgressMatches(const FGirlSaviorCampaignState& State) const
    {
        return State.UnlockedWeaponIds == UnlockedWeapons && State.RescuedHeroineIds == RescuedHeroines
            && State.Warehouse.OrderIndependentCompareEqual(Warehouse)
            && State.ExpeditionReceipts.Num() == ExpeditionReceipts && State.RescueObjectiveReceipts.Num() == RescueReceipts;
    }

    bool StartCheckpointRoundTrip(UWorld& World, UGirlSaviorExpeditionSessionSubsystem& Session,
        const UGirlSaviorCampaignSaveSubsystem& Campaign, AGirlSaviorCombatEncounter& Encounter,
        const AGirlSaviorPlayerController& Controller, FGuid RunId)
    {
        const auto* State = Campaign.GetCommittedCampaignState();
        const auto* Checkpoint = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
        const auto* Launch = Session.GetAdmittedLaunch(World, RunId);
        const bool bRuntimeRoute = Launch && Launch->AssemblyRecord && Launch->AssemblyRecord->RuntimePlan.IsValid();
        const int32 ExpectedVersion = bRuntimeRoute ? FGirlSaviorExpeditionCheckpoint::RuntimeRouteRecordVersion
            : FGirlSaviorExpeditionCheckpoint::CurrentRecordVersion;
        auto* Hero = Encounter.GetHero();
        if (!Checkpoint || !Checkpoint->IsStructurallyValid() || Checkpoint->RunId != RunId
            || Checkpoint->RecordVersion != ExpectedVersion
            || Checkpoint->Trigger != EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch
            || Checkpoint->Marker.MarkerId.IsNone() || Session.GetVerifiedCheckpoint(World) != Checkpoint
            || !Hero || Controller.GetPawn() != Hero || Campaign.GetGeneration() <= 0)
        {
            return Finish(false, TEXT("Fresh Table launch did not verify an initial checkpoint for the possessed hero."));
        }

        InitialCheckpoint = *Checkpoint;
        CheckpointCampaignId = Campaign.GetCampaignId();
        CheckpointGeneration = Campaign.GetGeneration();
        FreshExpedition = &World;
        FreshSpawn = Hero->GetActorLocation();
        if (!ReadCheckpointBanks(InitialBankA, InitialBankB) || !MoveWitnessOutOfShelter(World, Encounter, *Hero, FreshSpawn))
        {
            return Finish(false, TEXT("The witness could not read the initial bank and position the hero outside the entry shelter."));
        }
        CheckpointPhase = ECheckpointRoundTripPhase::PlayInEntry;
        return true;
    }

    bool TickCheckpointRoundTrip(UWorld& World, UGirlSaviorExpeditionSessionSubsystem& Session,
        const UGirlSaviorCampaignSaveSubsystem& Campaign, const FGirlSaviorCampaignState* State)
    {
        const auto* Checkpoint = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
        if (!Checkpoint || Campaign.GetCampaignId() != CheckpointCampaignId
            || Campaign.GetGeneration() != CheckpointGeneration || !Checkpoint->MatchesIntent(InitialCheckpoint))
        {
            return Finish(false, TEXT("The verified campaign or checkpoint changed during leave, restore or release."));
        }

        if (CheckpointPhase == ECheckpointRoundTripPhase::PlayInEntry)
        {
            if (&World != FreshExpedition.Get()) { return Finish(false, TEXT("The active-play witness lost its world.")); }
            auto* Controller = Cast<AGirlSaviorPlayerController>(World.GetFirstPlayerController());
            TActorIterator<AGirlSaviorCombatEncounter> Encounter(&World);
            if (!Encounter || !Controller) { return true; }
            if (Encounter->GetRunState() != EGirlSaviorRunState::Active) { return true; }
            auto* Hero = Encounter->GetHero();
            if (!Hero || !Hero->GetDamageReceiver()->TryRestoreExpeditionHealth(InitialCheckpoint.Hero.Health - 13.0)
                || !Encounter->TryOpenCheckpointPause() || !World.IsPaused() || Controller->GetGameplayInputAvailable())
            {
                return Finish(false, TEXT("The active encounter could not be paused with unsaved health loss."));
            }
            Encounter->ExitCheckpointToCamp();
            if (!Session.IsReturnPendingFrom(World)) { return Finish(false, TEXT("The checkpoint exit did not schedule Camp travel.")); }
            CheckpointPhase = ECheckpointRoundTripPhase::ReturnToCamp;
            return true;
        }

        if (CheckpointPhase == ECheckpointRoundTripPhase::ReturnToCamp)
        {
            if (&World == FreshExpedition.Get()) { return true; }
            auto* Camp = Cast<AGirlSaviorCampPlayerController>(World.GetFirstPlayerController());
            if (!MatchesMap(World, CampMap) || &World == OriginalCamp.Get() || !Camp)
            {
                return Finish(false, TEXT("Checkpoint exit did not arrive in a new Camp world."));
            }
            if (!Camp->GetPawn() || Camp->GetCurrentPage() != EGirlSaviorCampPage::Walking)
            {
                return true;
            }
            auto* Table = FindExpeditionTable(World);
            if (!Table) { return Finish(false, TEXT("The returned Camp has no Expedition Table.")); }
            Camp->SetAllowBackgroundViewportInputForTest(true);
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            if (!Camp->CanUseGameplayInput()) { return true; }
            Table->Interact(*Camp);
            if (Camp->GetCurrentPage() != EGirlSaviorCampPage::ContinueExpedition)
            {
                return Finish(false, TEXT("The returned Camp Table did not offer Continue."));
            }
            const auto* Catalog = Table->GetCatalog();
            auto* MissingCatalog = Catalog ? DuplicateObject(Catalog, GetTransientPackage()) : nullptr;
            if (!MissingCatalog) { return Finish(false, TEXT("The witness could not prepare the isolated missing-content request.")); }
            MissingCatalog->ExpeditionCatalog = nullptr;
            FText Error;
            TArray<uint8> BankA;
            TArray<uint8> BankB;
            bSawInvalidContentRejection = !Session.RequestResume(World, *MissingCatalog, CheckpointCampaignId,
                InitialCheckpoint.RunId, CheckpointGeneration, Error) && !Session.IsLaunchPendingFrom(World)
                && !Error.IsEmpty() && ReadCheckpointBanks(BankA, BankB) && BankA == InitialBankA && BankB == InitialBankB;
            if (!bSawInvalidContentRejection)
            {
                return Finish(false, TEXT("Missing resume content did not preserve the verified banks."));
            }
            Camp->RequestResume();
            if (!Session.IsLaunchPendingFrom(World))
            {
                return Finish(false, TEXT("Table Continue did not schedule trusted resume."));
            }
            CheckpointPhase = ECheckpointRoundTripPhase::Restore;
            return true;
        }

        if (MatchesMap(World, CampMap))
        {
            return CheckpointPhase == ECheckpointRoundTripPhase::Restore
                || Finish(false, TEXT("The restored expedition returned to Camp before the witness could finish."));
        }
        if (&World == FreshExpedition.Get()
            || !MatchesMap(World, *InitialCheckpoint.DestinationMap.GetLongPackageName()))
        {
            return Finish(false, TEXT("Resume did not travel to a new world at the committed destination."));
        }
        auto* Controller = Cast<AGirlSaviorPlayerController>(World.GetFirstPlayerController());
        AGirlSaviorCombatEncounter* Encounter = nullptr;
        for (TActorIterator<AGirlSaviorCombatEncounter> It(&World); It; ++It)
        {
            Encounter = *It;
            break;
        }
        if (!Controller || !Encounter) { return true; }
        if (Encounter->GetRunState() == EGirlSaviorRunState::Recovery)
        {
            return Finish(false, TEXT("Resumed checkpoint went to recovery."));
        }
        if (!Session.IsExpeditionActive(World, InitialCheckpoint.RunId)) { return true; }
        const auto* Hero = Encounter->GetHero();
        if (!Hero || Controller->GetPawn() != Hero || Session.GetActiveRunId(World) != InitialCheckpoint.RunId)
        {
            return Finish(false, TEXT("Resume did not bind the same run to the possessed hero."));
        }
        if (CheckpointPhase == ECheckpointRoundTripPhase::Restore)
        {
            ResumedExpedition = &World;
            HeldSpawn = Hero->GetActorLocation();
            HeldWorldSeconds = World.GetTimeSeconds();
            HoldStartedSeconds = FPlatformTime::Seconds();
            CheckpointPhase = ECheckpointRoundTripPhase::Hold;
            if (!HeldSpawn.Equals(FreshSpawn, 3.0)
                || Hero->GetDamageReceiver()->GetHealth() != InitialCheckpoint.Hero.Health)
            {
                return Finish(false, FString::Printf(TEXT("Restored spawn or health differs: fresh=%s restored=%s"),
                    *FreshSpawn.ToString(), *HeldSpawn.ToString()));
            }
        }
        if (&World != ResumedExpedition.Get())
        {
            return Finish(false, TEXT("Checkpoint witness lost the resumed world."));
        }
        if (CheckpointPhase == ECheckpointRoundTripPhase::Hold)
        {
            if (!World.IsPaused() || Controller->GetGameplayInputAvailable() || World.GetTimeSeconds() != HeldWorldSeconds
                || !Hero->GetActorLocation().Equals(HeldSpawn, KINDA_SMALL_NUMBER))
            {
                return Finish(false, TEXT("The restored hero, world time or input advanced while the checkpoint was held."));
            }
            ObservedHoldSeconds = FPlatformTime::Seconds() - HoldStartedSeconds;
            if (ObservedHoldSeconds < 1.0) { return true; }
            Encounter->ContinueCheckpointPause();
            if (World.IsPaused() || !Controller->GetGameplayInputAvailable())
            {
                return Finish(false, TEXT("Continue did not release world time and gameplay input."));
            }
            Encounter->ContinueCheckpointPause();
            CheckpointPhase = ECheckpointRoundTripPhase::Release;
            return true;
        }
        if (World.IsPaused() || !Controller->GetGameplayInputAvailable())
        {
            return Finish(false, TEXT("A duplicate Continue changed the released state."));
        }
        if (World.GetTimeSeconds() <= HeldWorldSeconds) { return true; }

        const FString Details = FString::Printf(
            TEXT("scenario=%s run=%s revision=%d generation=%lld marker=%s spawn=%s held=%.3fs health=%g invalidContentBankMatch=%d"),
            *Expected, *InitialCheckpoint.RunId.ToString(EGuidFormats::Digits), InitialCheckpoint.RecordVersion,
            CheckpointGeneration, *InitialCheckpoint.Marker.MarkerId.ToString(), *HeldSpawn.ToString(), ObservedHoldSeconds,
            Hero->GetDamageReceiver()->GetHealth(), bSawInvalidContentRejection);
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_17D_PASS %s"), *Details);
        return Finish(true, Details);
    }

    int32 CombatStep = 0;
    double PreviousCommit = -1;
    FName WitnessRoom;

    bool TickCombatWitness(AGirlSaviorCombatEncounter& Encounter, const FGirlSaviorExpeditionLayoutRecord& Record,
        const FGirlSaviorCampaignState& State)
    {
        auto* Hero = Encounter.GetHero();
        if (!Hero || !Record.RuntimePlan) { return Finish(false, TEXT("Missing combat witness hero or route")); }
        if (!CombatStep)
        {
            ++CombatStep;
            return MoveWitnessOutOfShelter(*Encounter.GetWorld(), Encounter, *Hero, Hero->GetActorLocation())
                || Finish(false, TEXT("Could not leave shelter for combat test"));
        }
        if (Encounter.GetRunState() != EGirlSaviorRunState::Active) { return true; }
        const auto& Plan = *Record.RuntimePlan;
        const bool bLesson = MissionId == TEXT("Rescue.Liora");
        const int32 IntroductionCount = bLesson ? 3 : 0;
        if (!WitnessRoom.IsNone())
        {
            if (!Encounter.GetCurrentRoom() || Encounter.GetCurrentRoom()->RoomId != WitnessRoom
                || Encounter.GetLastCommittedGroupTime() <= PreviousCommit) { return true; }
            if (CombatStep > IntroductionCount)
            {
                const bool bLearned = State.CompletedExpeditionTeachingMissionIds.Contains(MissionId);
                return Finish(!bLesson || bLearned, FString::Printf(TEXT("scenario=Combat room=%s lesson=%d"),
                    *WitnessRoom.ToString(), bLearned));
            }
            // Clear each lesson before moving on. Living pursuers share the next room's cap.
            for (TActorIterator<AGirlSaviorEnemyCharacter> It(Encounter.GetWorld()); It; ++It)
            {
                if (!It->GetDamageReceiver() || !It->GetDamageReceiver()->HasVitals()
                    || It->GetDamageReceiver()->GetHealth() <= 0) { continue; }
                FGirlSaviorDamageSpec Spec;
                Spec.Magical = 50000;
                Spec.SourceFaction = EGirlSaviorFaction::Hero;
                Spec.Delivery = EGirlSaviorDamageDelivery::FloorHazard;
                Spec.SourceId = TEXT("Teaching.Fixture");
                Spec.Cause = FText::FromString(TEXT("Development lesson check"));
                It->GetDamageReceiver()->ResolveDamage(Spec);
            }
            ++CombatStep;
            WitnessRoom = NAME_None;
            // Align with the next doorway even when the lesson turns at this room.
            FVector Center = Encounter.GetCurrentRoom()->GetActorLocation();
            Center.Z = Hero->GetActorLocation().Z;
            return Hero->SetActorLocation(Center, false, nullptr, ETeleportType::TeleportPhysics)
                || Finish(false, TEXT("Could not approach next lesson doorway"));
        }
        if (bLesson && CombatStep == IntroductionCount + 1)
        {
            const auto* Hearth = Record.Layout.Rooms.FindByPredicate([&](const auto& Row)
            {
                return Row.SlotId == Plan.PrimaryPath[CombatStep] && Row.RoleId == TEXT("QuietPassage");
            });
            if (!Hearth) { return Finish(false, TEXT("The teaching route is missing its separate hearth")); }
            ++CombatStep;
            const FVector Center(Hearth->GridCenter.X * Record.Layout.GridStepCm,
                Hearth->GridCenter.Y * Record.Layout.GridStepCm, Hero->GetActorLocation().Z);
            return Hero->SetActorLocation(Center, false, nullptr, ETeleportType::TeleportPhysics)
                || Finish(false, TEXT("Could not cross the hearth threshold"));
        }
        if (bLesson && !State.CompletedExpeditionTeachingMissionIds.Contains(MissionId) && CombatStep > IntroductionCount)
        {
            return true;
        }
        const auto* Target = Record.Layout.Rooms.FindByPredicate([&](const auto& Row)
        {
            return CombatStep <= IntroductionCount ? Row.SlotId == Plan.PrimaryPath[CombatStep]
                : !Row.FiniteEncounterRoles.IsEmpty() && Plan.PrimaryPath.Contains(Row.SlotId);
        });
        if (!Target) { return Finish(false, TEXT("Missing ordinary combat on the main path")); }
        WitnessRoom = Target->SlotId;
        PreviousCommit = Encounter.GetLastCommittedGroupTime();
        FVector Location(Target->GridCenter.X * Record.Layout.GridStepCm,
            Target->GridCenter.Y * Record.Layout.GridStepCm, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0);
        // Place the hero just inside the entry, leaving the far bank outside the view.
        const int32 Index = Plan.PrimaryPath.IndexOfByKey(WitnessRoom);
        const auto* Previous = Record.Layout.Rooms.FindByPredicate([&](const auto& Row)
        {
            return Index > 0 && Row.SlotId == Plan.PrimaryPath[Index - 1];
        });
        if (!Previous) { return Finish(false, TEXT("Missing combat approach")); }
        Location += FVector(Previous->GridCenter.X - Target->GridCenter.X,
            Previous->GridCenter.Y - Target->GridCenter.Y, 0).GetSafeNormal() * 850;
        return Hero->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics)
            || Finish(false, TEXT("Could not enter combat room"));
    }

    int32 NavigationStep = 0;
    bool TickWeaponNavigation(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route, bool bReplay)
    {
        using EKind = EGirlSaviorNavigationCueKind;
        auto* Hero = Encounter.GetHero();
        auto* World = Encounter.GetWorld();
        const auto Shows = [&](EKind Kind, bool bDestination, bool bAvailable)
        {
            for (TActorIterator<AGirlSaviorExpeditionNavigationCue> Cue(World); Cue; ++Cue)
            {
                if (Cue->GetOwner() == &Route && Cue->ShowsDestination(Kind, bDestination, bAvailable)) { return true; }
            }
            return false;
        };
        if (!Hero || !Route.WeaponPickup || !Route.GeneratedObjectiveGate) { return Finish(false, TEXT("Missing weapon route")); }
        if (NavigationStep == 0)
        {
            if (!Shows(EKind::EarlyExit, true, true) || !Shows(EKind::EarlyExit, false, true)
                || !Shows(EKind::WeaponFind, false, true) || !Shows(EKind::FinalExit, true, false)
                || Shows(EKind::WeaponFind, true, false) == bReplay)
            {
                return Finish(false, TEXT("Missing approach or locked destination cue"));
            }
            ++NavigationStep;
            return MoveWitnessOutOfShelter(*World, Encounter, *Hero, Hero->GetActorLocation())
                || Finish(false, TEXT("Could not leave shelter for navigation test"));
        }
        if (Encounter.GetRunState() != EGirlSaviorRunState::Active) { return true; }
        if (NavigationStep == 1)
        {
            TArray<AGirlSaviorEnemyCharacter*> Required;
            for (TActorIterator<AGirlSaviorEnemyCharacter> It(World); It; ++It)
            {
                if (Route.IsRequiredEnemy(**It)) { Required.Add(*It); }
            }
            if (Required.IsEmpty()) { return Finish(false, TEXT("Missing gate encounter")); }
            for (auto* Enemy : Required)
            {
                FGirlSaviorDamageSpec Spec;
                Spec.Magical = 50000;
                Spec.SourceFaction = EGirlSaviorFaction::Hero;
                Spec.Delivery = EGirlSaviorDamageDelivery::FloorHazard;
                Spec.SourceId = TEXT("Navigation.Fixture");
                Spec.Cause = FText::FromString(TEXT("Development route check"));
                if (!Enemy->GetDamageReceiver()->ResolveDamage(Spec).bKilled) { return Finish(false, TEXT("Gate did not clear")); }
            }
            ++NavigationStep;
            return true;
        }
        if (!Route.GeneratedObjectiveGate->IsOpen()) { return Finish(false, TEXT("Weapon gate stayed closed")); }
        if (!bReplay && NavigationStep == 2)
        {
            if (!Shows(EKind::WeaponFind, true, true) || !Shows(EKind::WeaponFind, false, true))
            {
                return Finish(false, TEXT("Missing pickup cue"));
            }
            FVector Location = Route.WeaponPickup->GetActorLocation();
            Location.Z = Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2;
            ++NavigationStep;
            return Hero->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics)
                || Finish(false, TEXT("Could not reach pickup"));
        }
        if (!bReplay && NavigationStep == 3)
        {
            FText Error;
            ++NavigationStep;
            return Route.TryInteract(*Hero, Error) || Finish(false, Error.ToString());
        }
        const bool bReady = Route.IsObjectiveComplete() && Shows(EKind::FinalExit, true, true)
            && Shows(EKind::FinalExit, false, true) && !Shows(EKind::WeaponFind, true, true)
            && !Shows(EKind::WeaponFind, false, true);
        return Finish(bReady, FString::Printf(TEXT("scenario=WeaponNavigation replay=%d final=%d"), bReplay, bReady));
    }

    bool bSideRunStarted = false;
    int32 SideIndex = 0;
    int32 SideStep = 0;
    int64 SideGeneration = -1;
    bool bMovedForAction = false;

    int32 GatheringStep = 0;
    FName ConfirmedUpgrade;
    int32 ChestCaptureIndex = 0;
    double ChestCaptureAt = 0;

    bool TickGathering(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero, const FGirlSaviorExpeditionCheckpoint& Checkpoint)
    {
        auto& Loot = Encounter.GetExpeditionLoot();
        const auto Fires = Route.GetCampfires();
        const auto* Run = Encounter.GetExpeditionUpgradeRun();
        auto* Puzzle = Route.FixedSidePuzzle.Get();
        if (!Run || Fires.IsEmpty() || !Puzzle || !Puzzle->RewardCache) { return Finish(false, TEXT("Missing gathering fixture")); }
        FText Error;
        if (GatheringStep >= 3 && ChestCaptureIndex < 4 && GatheringStep == 3 + (ChestCaptureIndex + 1) / 2
            && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorChestWitness")))
        {
            const bool bEarly = ChestCaptureIndex < 2;
            const bool bSpent = (ChestCaptureIndex % 2) != 0;
            if (bSpent && !bEarly && !Checkpoint.Objective.bCompleted) { return true; }
            const FName Id = bEarly ? Checkpoint.ResourceGatheringEarlyTargetCacheId : Checkpoint.ResourceGatheringSharedTargetCacheId;
            const auto* Found = Route.LootCaches.FindByPredicate([Id](const auto& Entry) { return Entry && Entry->CacheId == Id; });
            if (!Found || Loot.IsCacheOpened(Id) != bSpent) { return Finish(false, TEXT("Chest capture state mismatch")); }
            if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
            if (ChestCaptureAt == 0)
            {
                FVector Position = (*Found)->GetActorLocation() + (*Found)->GetActorForwardVector() * 185.;
                Position.Z = Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2;
                if (!Hero.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics))
                {
                    return Finish(false, TEXT("Chest approach staging failed"));
                }
                ChestCaptureAt = Hero.GetWorld()->GetTimeSeconds() + .65;
                return true;
            }
            if (Hero.GetWorld()->GetTimeSeconds() < ChestCaptureAt) { return true; }
            const FString Shot = FString::Printf(TEXT("Chest46%s%s.png"), bEarly ? TEXT("Early") : TEXT("Shared"),
                bSpent ? TEXT("Spent") : TEXT("Closed"));
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / Shot), true, false);
            ++ChestCaptureIndex;
            ChestCaptureAt = 0;
            return true;
        }
        if (GatheringStep == 1)
        {
            const auto* Offer = Run->GetPendingOffer();
            if (!Offer || !Hero.GetWorld()->IsPaused()) { return true; }
            if (Offer->CardIds.Num() != 3 || Offer->Source.InstanceId != Fires[0]->SourceId)
            {
                return Finish(false, TEXT("Wrong hearth offer"));
            }
            ConfirmedUpgrade = Offer->CardIds[0];
            const auto Source = Offer->Source;
            if (!Encounter.TryConfirmExpeditionUpgrade(*CastChecked<AGirlSaviorPlayerController>(Hero.GetController()),
                Checkpoint.RunId, Source, ConfirmedUpgrade, Error) || !Run->GetAcquiredCardIds().Contains(ConfirmedUpgrade))
            {
                return Finish(false, TEXT("Campfire choice not applied"));
            }
            // Set up the live primary unlock that is stored only on the puzzle row when serialized.
            Puzzle->ApplySolvedState(true);
            if (!Loot.TryUnlockPuzzleCache(Puzzle->RewardCache->CacheId)) { return Finish(false, TEXT("Missing primary unlock")); }
            ++GatheringStep;
            return true;
        }
        if (GatheringStep == 5)
        {
            if (!Checkpoint.Objective.bCompleted) { return true; }
            const auto Live = Loot.CaptureRunLoot();
            const auto Verified = Checkpoint.MakeLiveLootSnapshot();
            if (!Route.IsObjectiveComplete() || !Checkpoint.Upgrades.AcquiredCardIds.Contains(ConfirmedUpgrade)
                || !Loot.IsCacheOpened(Checkpoint.ResourceGatheringSharedTargetCacheId)
                || !FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&Live, &Verified, 0)
                || Checkpoint.Marker.RoomId != Route.FixedResourceGatheringRoute.SharedCacheRoomId)
            {
                return Finish(false, TEXT("Gathering reward or location mismatch"));
            }
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Gathering verified card=%s targets=2 room=%s"),
                *ConfirmedUpgrade.ToString(), *Checkpoint.Marker.RoomId.ToString());
            ++GatheringStep;
            return true;
        }
        AGirlSaviorExpeditionInteractionPoint* Point = Fires[0];
        if (GatheringStep == 2) { Point = Puzzle->RewardCache; }
        if (GatheringStep >= 3)
        {
            const FName Id = GatheringStep == 3 ? Checkpoint.ResourceGatheringEarlyTargetCacheId : Checkpoint.ResourceGatheringSharedTargetCacheId;
            const auto* Found = Route.LootCaches.FindByPredicate([Id](const auto& Cache) { return Cache && Cache->CacheId == Id; });
            if (!Found) { return Finish(false, TEXT("Missing objective cache")); }
            Point = Found->Get();
        }
        if (!bMovedForAction)
        {
            FVector Position = Point->GetActorLocation();
            Position.Z = Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2;
            bMovedForAction = Hero.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
            return bMovedForAction || Finish(false, TEXT("Gathering move failed"));
        }
        if (!Route.TryInteract(Hero, Error)) { return Finish(false, FString::Printf(TEXT("Gathering step %d: %s"), GatheringStep, *Error.ToString())); }
        bMovedForAction = false;
        ++GatheringStep;
        return true;
    }

    bool TickSideChallenges(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        const UGirlSaviorCampaignSaveSubsystem& Campaign, const FGirlSaviorExpeditionCheckpoint& Checkpoint)
    {
        auto* Hero = Encounter.GetHero();
        if (!Hero || Route.SideChallenges.IsEmpty()) { return Finish(false, TEXT("Missing side fixtures")); }
        if (!bSideRunStarted)
        {
            bSideRunStarted = MoveWitnessOutOfShelter(*Encounter.GetWorld(), Encounter, *Hero, Hero->GetActorLocation());
            return bSideRunStarted || Finish(false, TEXT("Could not leave shelter"));
        }
        if (Encounter.GetRunState() != EGirlSaviorRunState::Active) { return true; }
        if (!Route.SideChallenges.IsValidIndex(SideIndex))
        {
            if (GatheringStep < 6 && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWitnessGathering")))
            {
                return TickGathering(Encounter, Route, *Hero, Checkpoint);
            }
            return Finish(true, FString::Printf(TEXT("scenario=SideChallenges run=%s rooms=%d checked=%d generation=%lld marker=%s"),
                *Checkpoint.RunId.ToString(EGuidFormats::Digits), Checkpoint.Route.Rooms.Num(), SideIndex, Campaign.GetGeneration(), *Checkpoint.Marker.MarkerId.ToString()));
        }
        const auto& Row = Route.SideChallenges[SideIndex];
        if (Row.GalleryTier > 0)
        {
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Side checkpoint gallery uses dedicated Gallery54 witness"));
            ++SideIndex;
            return true;
        }
        if (SideGeneration >= 0)
        {
            if (Campaign.GetGeneration() == SideGeneration) { return true; }
            if (Checkpoint.Trigger != EGirlSaviorExpeditionCheckpointTrigger::SideChallengeUpdated
                || Checkpoint.Marker.RoomId != Row.RoomId || !Checkpoint.IsStructurallyValid())
            {
                return Finish(false, TEXT("A side action did not publish the matching durable marker"));
            }
            SideGeneration = -1;
            const auto* Chest = Checkpoint.Loot.Caches.Find(FGirlSaviorSideChallenge::Cache(Row.RoomId));
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Side checkpoint role=%s step=%d solved=%d claimed=%d generation=%lld"),
                *Row.Role.ToString(), SideStep, Row.bSolved, Chest && Chest->bOpened, Campaign.GetGeneration());
            if (!Chest || (Chest->bOpened && !Row.bSolved)) { return Finish(false, TEXT("Invalid reward")); }
            if (Row.Role == TEXT("SpurElite") && (!Chest->bOpened || !Row.Reward->IsHidden() || Row.Reward->GetActorEnableCollision()))
            {
                return Finish(false, TEXT("Elite did not auto-credit invisibly"));
            }
            if (Chest->bOpened)
            {
                ++SideIndex;
                SideStep = 0;
                return true;
            }
        }
        const bool bGuardian = Row.IsBattle() && !Row.bSolved;
        if (Row.bSolved && Row.ChestPresentation.IsValid() && Row.Reward.IsValid()
            && Row.ChestPresentation->IsComponentTickEnabled()) { return true; }
        int32 ActionIndex = SideStep;
        if (Row.Role == TEXT("MagicMirrors"))
        {
            if (Row.bSolved && !Row.IsRewardReady()) { return true; }
            if (Row.MirrorTier == 2) { ActionIndex = SideStep == 2 ? 1 : 0; }
            if (Row.MirrorTier == 3) { ActionIndex = SideStep == 1 ? 2 : 0; }
        }
        auto* Point = Row.bSolved ? static_cast<AGirlSaviorExpeditionInteractionPoint*>(Row.Reward.Get())
            : Row.Actions.IsValidIndex(ActionIndex) ? Row.Actions[ActionIndex].Get() : nullptr;
        if (!Point && !(bGuardian && Row.Guardian.IsValid())) { return Finish(false, TEXT("Missing live side action")); }
        if (!bMovedForAction)
        {
            FVector Position = Point ? Point->GetActorLocation() : Row.Guardian->GetActorLocation() + FVector(0, -450, 0);
            Position.Z = Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2;
            bMovedForAction = Hero->SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
            return bMovedForAction || Finish(false, TEXT("Failed side fixture move"));
        }
        FText Error;
        SideGeneration = Campaign.GetGeneration();
        if (bGuardian)
        {
            FGirlSaviorDamageSpec Spec;
            Spec.Magical = 50000;
            Spec.SourceFaction = EGirlSaviorFaction::Hero;
            Spec.Delivery = EGirlSaviorDamageDelivery::FloorHazard;
            Spec.SourceId = TEXT("Side.Fixture");
            Spec.Cause = FText::FromString(TEXT("Development side encounter"));
            if (!Row.Guardian->GetDamageReceiver()->ResolveDamage(Spec).bKilled || !Row.bSolved)
            {
                return Finish(false, TEXT("Optional guardian defeat not credited"));
            }
        }
        else if (!Route.TryInteract(*Hero, Error))
        {
            return Finish(false, FString::Printf(TEXT("Action %s step %d failed: %s"), *Row.Role.ToString(), SideStep, *Error.ToString()));
        }
        ++SideStep;
        bMovedForAction = false;
        return true;
    }

    bool Tick()
    {
        if (!Instance.IsValid() || FPlatformTime::Seconds() >= DeadlineSeconds)
        {
            if (MagicMirrors53) { return MagicMirrors53->Verdict(false, TEXT("timed out")); }
            if (Gallery54) { return Gallery54->Verdict(false, TEXT("timed out")); }
            if (MusicalPlates52) { return MusicalPlates52->Verdict(false, TEXT("timed out")); }
            return ThreeChests51 ? ThreeChests51->FinishWitness(false, TEXT("timed out"))
                : Finish(false, FString::Printf(TEXT("scenario=%s timed out"), *Expected));
        }
        auto* World = Instance->GetWorld();
        if (!World || !World->GetFirstPlayerController())
        {
            return true;
        }
        auto* Session = Instance->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
        auto* Profile = Instance->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
        auto* Campaign = Profile ? Profile->GetCampaignSave() : nullptr;
        if (!Session || !Campaign || Campaign->GetPendingExpeditionResult())
        {
            return Finish(false, TEXT("Missing session/campaign or an unexpected settlement."));
        }
        const auto* State = Campaign->GetCommittedCampaignState();
        if (State && !CampaignProgressMatches(*State))
        {
            return Finish(false, TEXT("Setup changed the committed warehouse, roster, unlocks or receipt counts."));
        }
        if (CheckpointPhase != ECheckpointRoundTripPhase::FreshLaunch)
        {
            return TickCheckpointRoundTrip(*World, *Session, *Campaign, State);
        }
        if (Expected == TEXT("Reject"))
        {
            if (FPlatformTime::Seconds() < RejectCheckSeconds) { return true; }
            const auto* Controller = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
            return Finish(World == OriginalCamp.Get() && Controller && Controller->GetCurrentPage() == EGirlSaviorCampPage::Preparation
                && State && Controller->GetDraft().GetMissionId() == MissionId && Controller->GetModalWidget()
                && Algo::Compare(DraftAbilities, Controller->GetDraft().GetAbilityIds())
                && !Session->IsLaunchPendingFrom(*World), TEXT("preflight rejection and retained preparation draft"));
        }
        if (MatchesMap(*World, CampMap))
        {
            return bSawRecovery && State ? Finish(true, TEXT("ready failure returned to Camp with no settlement")) : true;
        }

        const bool bGateWitness = Expected == TEXT("PuzzleFallback");
        const bool bSideWitness = Expected == TEXT("PuzzleSideWitness");
        const bool bExpectedGenerated = !bGateWitness && !bSideWitness;
        const TCHAR* ExpectedMap = bGateWitness ? PuzzleGateMap : bSideWitness ? PuzzleSideMap : GeneratedMap;
        if (MissionId == ReconMission)
        {
            ExpectedMap = bExpectedGenerated ? TEXT("/Game/Maps/TestMaps/ReconnaissanceBorderlandGenerated")
                : TEXT("/Game/Maps/TestMaps/ReconnaissanceBorderland");
        }
        if (!ExpectedDestination.IsEmpty())
        {
            ExpectedMap = *ExpectedDestination;
        }
        if (!MatchesMap(*World, ExpectedMap))
        {
            return Finish(false, TEXT("Destination does not match the test scenario."));
        }
        auto* Controller = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
        bSawInitialHold |= bExpectedGenerated && Controller && !Controller->GetGameplayInputAvailable();
        if (bSawInitialHold && GeneratedHoldSinceSeconds == 0.0)
        {
            GeneratedHoldSinceSeconds = FPlatformTime::Seconds();
        }
        AGirlSaviorCombatEncounter* Encounter = nullptr;
        for (TActorIterator<AGirlSaviorCombatEncounter> It(World); It; ++It)
        {
            Encounter = *It;
            break;
        }
        if (!Encounter || !Controller)
        {
            return true;
        }
        const FGuid RunId = Session->GetActiveRunId(*World);
        if (Expected == TEXT("Recovery") || Expected == TEXT("Timeout"))
        {
            if (RunId.IsValid() && Session->IsExpeditionActive(*World, RunId))
            {
                return Finish(false, TEXT("The failing fixture admitted gameplay."));
            }
            if (Encounter->GetRunState() != EGirlSaviorRunState::Recovery) { return true; }
            if (Controller->GetGameplayInputAvailable() || !Encounter->Rooms.IsEmpty() || bSawRecovery)
            {
                return Finish(false, TEXT("Recovery left generated gameplay or partial rooms active."));
            }
            const double HeldSeconds = FPlatformTime::Seconds() - GeneratedHoldSinceSeconds;
            if (Expected == TEXT("Timeout") && (!bSawInitialHold || HeldSeconds < 9.0 || HeldSeconds >= 15.0))
            {
                return Finish(false, FString::Printf(TEXT("Expected the local readiness deadline, held %.3f seconds."), HeldSeconds));
            }
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Scenario=%s held input %.3f seconds before recovery."), *Expected, HeldSeconds);
            FText Error;
            bSawRecovery = Encounter->ReturnToCamp(Error);
            return bSawRecovery || Finish(false, Error.ToString());
        }

        if (Encounter->GetRunState() == EGirlSaviorRunState::Recovery)
        {
            return Finish(false, TEXT("The claimant reached setup recovery instead of gameplay."));
        }
        if (!RunId.IsValid() || !Session->IsExpeditionActive(*World, RunId)) { return true; }
        if (Expected == TEXT("InitialWrite") && !bRetriedInitialWrite)
        {
            const auto* Launch = Session->GetAdmittedLaunch(*World, RunId);
            const auto* Route = Encounter->GetBoundExpeditionRoute();
            TArray<uint8> BankA;
            TArray<uint8> BankB;
            if (!State || !Launch || !Launch->AssemblyRecord || !Launch->AssemblyRecord->RuntimePlan.IsValid()
                || !Route || !Route->GeneratedRoomLayout || Encounter->Rooms.IsEmpty()
                || !World->IsPaused() || Controller->GetGameplayInputAvailable()
                || Campaign->GetCampaignId() != CheckpointCampaignId || Campaign->GetGeneration() != CheckpointGeneration
                || State->GetActiveExpeditionCheckpoint() || State->LatestGeneratedDepartures != InitialDepartureHistory
                || !ReadCheckpointBanks(BankA, BankB) || BankA != InitialBankA || BankB != InitialBankB)
            {
                return Finish(false, TEXT("Initial write failure did not retain the bank, history and held generated route."));
            }
            if (!SetInitialWriteFault(*Campaign, CheckpointCampaignId, false))
            {
                return Finish(false, TEXT("Could not clear the isolated initial write fault for retry."));
            }
            bInitialWriteFaultArmed = false;
            UE_LOG(LogGeneratedExpeditionProbe, Display,
                TEXT("GIRLSAVIOR_40_INITIAL_WRITE_HELD run=%s generation=%lld rooms=%d banksUnchanged=1 historyUnchanged=1"),
                *RunId.ToString(EGuidFormats::Digits), CheckpointGeneration, Encounter->Rooms.Num());
            bRetriedInitialWrite = true;
            Encounter->RetryCheckpointPause();
            return true;
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWitnessPermanentBuild")))
        {
            const auto* Hero = Encounter->GetHero();
            const auto* Vitals = Hero ? Hero->GetDamageReceiver() : nullptr;
            if (!Vitals || !Vitals->HasVitals())
            {
                return Finish(false, TEXT("The settled launch has no bound hero vitals."));
            }
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_16D_LAUNCH run=%s health=%.4f maxHealth=%.4f"),
                *RunId.ToString(EGuidFormats::Digits), Vitals->GetHealth(), Vitals->GetMaxHealth());
        }

        auto* Route = Encounter->GetBoundExpeditionRoute();
        if (!ManualPuzzle.IsNone())
        {
            return !Route || !Controller->GetGameplayInputAvailable() || TickManualPuzzle(*Encounter, *Route);
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWitnessCombatCheckpointCapture")))
        {
            FGirlSaviorExpeditionCheckpoint Checkpoint;
            FText CheckpointError;
            if (!Encounter->StageRouteCheckpoint(EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch, nullptr, Checkpoint, CheckpointError)
                || !Encounter->StageCombatCheckpoint(Checkpoint, CheckpointError))
            {
                return Finish(false, FString::Printf(TEXT("Combat checkpoint capture failed: %s"), *CheckpointError.ToString()));
            }
            UE_LOG(LogGeneratedExpeditionProbe, Display,
                TEXT("GIRLSAVIOR_17C_CAPTURE run=%s revision=%d health=%.2f weapons=%d support=%d enemies=%d"),
                *RunId.ToString(EGuidFormats::Digits), Checkpoint.RecordVersion, Checkpoint.Hero.Health,
                Checkpoint.Hero.WeaponSlots.Num(), Checkpoint.SupportSlots.Num(), Checkpoint.Combat.Enemies.Num());
        }
        const auto* Launch = Session->GetAdmittedLaunch(*World, RunId);
        const auto* AdmittedRoute = Launch ? Launch->AssemblyRecord.Get() : nullptr;
        const bool bRuntimeRoute = AdmittedRoute && AdmittedRoute->RuntimePlan.IsValid();
        const auto* Checkpoint = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
        if (MagicMirrors53 && MagicMirrors53->Step != FMagicMirrors53Witness::EStep::LeaveShelter)
        {
            return Route && Checkpoint && Session->GetVerifiedCheckpoint(*World) == Checkpoint
                ? MagicMirrors53->Tick(*Encounter, *Route, *Checkpoint, Campaign->GetGeneration())
                : MagicMirrors53->Verdict(false, TEXT("lost admitted route or checkpoint"));
        }
        if (Gallery54 && Gallery54->Step != FGallery54Witness::EStep::LeaveShelter)
        {
            return Route && Checkpoint && Session->GetVerifiedCheckpoint(*World) == Checkpoint
                ? Gallery54->Tick(*Encounter, *Route, *Checkpoint, Campaign->GetGeneration())
                : Gallery54->Verdict(false, TEXT("lost admitted route or checkpoint"));
        }
        if (MusicalPlates52 && MusicalPlates52->Step != FMusicalPlates52Witness::EStep::LeaveShelter)
        {
            return Route && Checkpoint && Session->GetVerifiedCheckpoint(*World) == Checkpoint
                ? MusicalPlates52->Tick(*Encounter, *Route, *Checkpoint, Campaign->GetGeneration())
                : MusicalPlates52->Verdict(false, TEXT("lost admitted route or checkpoint"));
        }
        if (ThreeChests51 && ThreeChests51->Step != FThreeChests51Witness::EStep::LeaveShelter)
        {
            return Route && Checkpoint && Session->GetVerifiedCheckpoint(*World) == Checkpoint
                ? ThreeChests51->Tick(*Encounter, *Route, *Checkpoint, Campaign->GetGeneration())
                : ThreeChests51->FinishWitness(false, TEXT("lost admitted route or checkpoint"));
        }
        if (SmallCampfire && SmallCampfire->Step != FSmallCampfireWitness::EStep::Stage && Route && Checkpoint)
        {
            return SmallCampfire->Tick(*Encounter, *Route, *Controller, *Checkpoint, Campaign->GetGeneration());
        }
        if (CombatStep && bRuntimeRoute && State) { return TickCombatWitness(*Encounter, *AdmittedRoute, *State); }
        if (NavigationStep && Route && Launch) { return TickWeaponNavigation(*Encounter, *Route, Launch->bReplayForResources); }
        if (bSideRunStarted && Route && Checkpoint)
        {
            return TickSideChallenges(*Encounter, *Route, *Campaign, *Checkpoint);
        }
        if (!Route || !Route->GetEntryRoom() || !Controller->GetGameplayInputAvailable()
            || (bExpectedGenerated && !bSawInitialHold)
            || !AdmittedRoute || (bExpectedGenerated && !bRuntimeRoute)
            || (bRuntimeRoute && (!Checkpoint || Checkpoint->Trigger != EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch
                || !MatchesLiveRuntimeRoute(*AdmittedRoute, *Checkpoint, *Route, true))))
        {
            return Finish(false, TEXT("Missing admitted route, input release or initial checkpoint."));
        }
        const auto& Record = *AdmittedRoute;
        int32 SmallRooms = 0;
        if (bCheckSmallReturns && (!bRuntimeRoute || !CheckLiveSmallReturnRooms(Record, *Route, SmallRooms)))
        {
            return Finish(false, FString::Printf(TEXT("The live Table route has incorrect return footprints or physical map size. small=%d"), SmallRooms));
        }
        if (Expected == TEXT("InitialWrite"))
        {
            const auto* Departure = bRuntimeRoute && State
                ? State->FindLatestGeneratedDeparture(MissionId, Record.RuntimePlan->RegionId) : nullptr;
            if (!bRuntimeRoute || !bRetriedInitialWrite || World->IsPaused() || Campaign->GetGeneration() != CheckpointGeneration + 1
                || !Departure || Departure->RunId != RunId || !Departure->Geometry.IsValid())
            {
                return Finish(false, TEXT("Initial write retry did not publish exactly one generation with the run's route history."));
            }
            Encounter->RetryCheckpointPause();
            if (Campaign->GetGeneration() != CheckpointGeneration + 1)
            {
                return Finish(false, TEXT("A duplicate initial write retry advanced the campaign generation."));
            }
        }
        const auto PuzzleRole = Record.Layout.Puzzle.IsSet() ? Record.Layout.Puzzle->Role : EGirlSaviorExpeditionPuzzleRole::None;
        const FString PuzzleRoleName = StaticEnum<EGirlSaviorExpeditionPuzzleRole>()->GetNameStringByValue(int64(PuzzleRole));
        const bool bRecordMatches = Record.RunId == RunId && Record.EntryRoomId == Route->GetEntryRoom()->RoomId
            && Record.Layout.Rooms.Num() == Encounter->Rooms.Num() && Record.bFixedPuzzleFixture != bExpectedGenerated
            && (ExpectedPathLength == 0 || Record.Layout.PathLength == ExpectedPathLength)
            && (ExpectedPuzzleRole.IsEmpty() || ExpectedPuzzleRole == PuzzleRoleName)
            && (!bGateWitness || (PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Blocking && IsValid(Route->FixedPuzzle.Get())))
            && (!bSideWitness || (PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Side && IsValid(Route->FixedSidePuzzle.Get())));
        if (MagicMirrors53)
        {
            return bRecordMatches && bRuntimeRoute && Checkpoint && Session->GetVerifiedCheckpoint(*World) == Checkpoint
                ? MagicMirrors53->Tick(*Encounter, *Route, *Checkpoint, Campaign->GetGeneration())
                : MagicMirrors53->Verdict(false, TEXT("requires an admitted generated route"));
        }
        if (Gallery54)
        {
            return bRecordMatches && bRuntimeRoute && Checkpoint && Session->GetVerifiedCheckpoint(*World) == Checkpoint
                ? Gallery54->Tick(*Encounter, *Route, *Checkpoint, Campaign->GetGeneration())
                : Gallery54->Verdict(false, TEXT("requires an admitted generated route"));
        }
        if (MusicalPlates52)
        {
            return bRecordMatches && bRuntimeRoute && Checkpoint && Session->GetVerifiedCheckpoint(*World) == Checkpoint
                ? MusicalPlates52->Tick(*Encounter, *Route, *Checkpoint, Campaign->GetGeneration())
                : MusicalPlates52->Verdict(false, TEXT("requires an admitted generated route"));
        }
        if (ThreeChests51)
        {
            return bRecordMatches && bRuntimeRoute && Checkpoint && Session->GetVerifiedCheckpoint(*World) == Checkpoint
                ? ThreeChests51->Tick(*Encounter, *Route, *Checkpoint, Campaign->GetGeneration())
                : ThreeChests51->FinishWitness(false, TEXT("requires an admitted generated route"));
        }
        if (SmallCampfire)
        {
            if (!bRecordMatches || !bRuntimeRoute || !Checkpoint)
            {
                return Finish(false, TEXT("SmallCampfire witness requires an admitted generated route."));
            }
            return SmallCampfire->Tick(*Encounter, *Route, *Controller, *Checkpoint, Campaign->GetGeneration());
        }
        if (bRecordMatches && bRuntimeRoute && Campaign->UsesIsolatedCampaignStorage()
            && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWitnessCombat")))
        {
            return TickCombatWitness(*Encounter, Record, *State);
        }
        if (bRecordMatches && bRuntimeRoute && Campaign->UsesIsolatedCampaignStorage()
            && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWitnessWeaponNavigation")))
        {
            return TickWeaponNavigation(*Encounter, *Route, Launch->bReplayForResources);
        }
        if (bRecordMatches && bRuntimeRoute && Campaign->UsesIsolatedCampaignStorage()
            && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWitnessSideChallenges")))
        {
            return TickSideChallenges(*Encounter, *Route, *Campaign, *Checkpoint);
        }
        if (bRecordMatches && bCheckpointRoundTrip)
        {
            return StartCheckpointRoundTrip(*World, *Session, *Campaign, *Encounter, *Controller, RunId);
        }
        return Finish(bRecordMatches, FString::Printf(TEXT("scenario=%s mission=%s run=%s revision=%d generation=%lld marker=%s path=%d rooms=%d heldBeforeCommit=%d currentWeapons=%d puzzle=%s profileRevision=%d smallRoomsChecked=%d replay=%d"),
            *Expected, *MissionId.ToString(), *RunId.ToString(EGuidFormats::Digits), Checkpoint ? Checkpoint->RecordVersion : 0,
            Campaign->GetGeneration(), Checkpoint ? *Checkpoint->Marker.MarkerId.ToString() : TEXT("None"),
            Record.Layout.PathLength, Record.Layout.Rooms.Num(), bSawInitialHold,
            Profile->GetUnlockedWeaponIds().Num(), *PuzzleRoleName, bRuntimeRoute ? Record.RuntimePlan->ProfileRevision : 0,
            SmallRooms, Launch && Launch->bReplayForResources));
    }
};

void StartTableProbe(const TArray<FString>& Args, UWorld* World)
{
    auto* Camp = World ? Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController()) : nullptr;
    auto* Instance = World ? World->GetGameInstance() : nullptr;
    auto* Profile = Instance ? Instance->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>() : nullptr;
    auto* Campaign = Profile ? Profile->GetCampaignSave() : nullptr;
    auto* Table = World ? FindExpeditionTable(*World) : nullptr;
    if (!Camp || !Table || !Campaign || !Campaign->UsesIsolatedCampaignStorage() || Campaign->GetPendingExpeditionResult()
        || !MatchesMap(*World, CampMap))
    {
        Finish(false, TEXT("Start in an isolated Camp with the actor and campaign ready."));
        return;
    }
    Table->Interact(*Camp);
    FText Error;
    const FName MissionId = GetProbeMission();
    if ((MissionId == TEXT("ResourceGathering.Borderland") && !Camp->TrySelectExpeditionRegion(TEXT("Abyss.Borderland")))
        || !Camp->TrySelectExpeditionMission(MissionId, Error))
    {
        Finish(false, FString::Printf(TEXT("Cannot select the saved expedition card %s. %s"), *MissionId.ToString(), *Error.ToString()));
        return;
    }
    Camp->OpenPreparationPage();
    const auto* State = Campaign->GetCommittedCampaignState();
    if (Camp->GetCurrentPage() != EGirlSaviorCampPage::Preparation || !State)
    {
        Finish(false, TEXT("The saved expedition card did not reach Table preparation."));
        return;
    }
    auto Probe = MakeShared<FTableLaunchProbe>();
    FString CampfireMode;
    if (FParse::Value(FCommandLine::Get(), SmallCampfireWitnessFlag, CampfireMode))
    {
        if (CampfireMode != TEXT("Live") && CampfireMode != TEXT("Manual")
            && CampfireMode != TEXT("SaveBurning") && CampfireMode != TEXT("SaveSpent"))
        {
            Finish(false, TEXT("Use Manual, Live, SaveBurning or SaveSpent for a new SmallCampfire departure."));
            return;
        }
        Probe->SmallCampfire = MakeUnique<FSmallCampfireWitness>();
        Probe->SmallCampfire->Mode = CampfireMode;
        FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorSmallCampfireCaptureDir="), Probe->SmallCampfire->CaptureDirectory);
    }
    FString ManualPuzzle;
    if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorManualPuzzle="), ManualPuzzle))
    {
        Probe->ManualPuzzle = FName(*ManualPuzzle);
    }
    Probe->MissionId = MissionId;
    Probe->Instance = Instance;
    Probe->OriginalCamp = World;
    Probe->DraftAbilities.Append(Camp->GetDraft().GetAbilityIds().GetData(), Camp->GetDraft().GetAbilityIds().Num());
    Probe->UnlockedWeapons = State->UnlockedWeaponIds;
    Probe->RescuedHeroines = State->RescuedHeroineIds;
    Probe->Warehouse = State->Warehouse;
    Probe->ExpeditionReceipts = State->ExpeditionReceipts.Num();
    Probe->RescueReceipts = State->RescueObjectiveReceipts.Num();
    Probe->Expected = Args.IsEmpty() ? TEXT("Generated") : Args[0];
    Probe->ExpectedPathLength = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : 0;
    FString ThreeChests51Mode;
    if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWitnessThreeChests51="), ThreeChests51Mode))
    {
        Probe->ThreeChests51 = MakeUnique<FThreeChests51Witness>();
        auto& Witness = *Probe->ThreeChests51;
        Witness.Mode = ThreeChests51Mode;
        if (Probe->Expected != TEXT("Generated") || MissionId != TEXT("ResourceGathering.Weapon")
            || Probe->SmallCampfire || !Probe->ManualPuzzle.IsNone()
            || (Witness.Mode != TEXT("Live") && Witness.Mode != TEXT("SealFirst") && Witness.Mode != TEXT("SaveWrong")
                && Witness.Mode != TEXT("SaveSolved") && Witness.Mode != TEXT("SaveClaimed")))
        {
            Witness.FinishWitness(false, TEXT("use Live, SealFirst, SaveWrong, SaveSolved or SaveClaimed with Generated ResourceGathering.Weapon"));
            return;
        }
        Witness.CaptureDirectory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("ThreeChests51") / Witness.Mode);
        FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorThreeChests51CaptureDir="), Witness.CaptureDirectory);
        if (!IFileManager::Get().MakeDirectory(*Witness.CaptureDirectory, true))
        {
            Witness.FinishWitness(false, TEXT("could not create capture directory"));
            return;
        }
    }
    FString MusicalPlatesMode;
    if (FParse::Value(FCommandLine::Get(), MusicalPlatesWitnessFlag, MusicalPlatesMode))
    {
        if (Probe->Expected != TEXT("Generated") || Probe->ThreeChests51 || Probe->SmallCampfire || !Probe->ManualPuzzle.IsNone()
            || (MusicalPlatesMode != TEXT("Full") && MusicalPlatesMode != TEXT("SaveHinted")
                && MusicalPlatesMode != TEXT("SaveClosed") && MusicalPlatesMode != TEXT("SaveClaimed")))
        {
            Finish(false, TEXT("MusicalPlates52 requires Generated and one of Full, SaveHinted, SaveClosed, SaveClaimed"));
            return;
        }
        Probe->MusicalPlates52 = MakeUnique<FMusicalPlates52Witness>();
        auto& Witness = *Probe->MusicalPlates52;
        Witness.Mode = MusicalPlatesMode;
        Witness.CaptureWriter.Mode = MusicalPlatesMode;
        Witness.CaptureWriter.CaptureDirectory = FPaths::ProjectSavedDir() / TEXT("MusicalPlates52") / MusicalPlatesMode;
        FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorMusicalPlates52CaptureDir="), Witness.CaptureWriter.CaptureDirectory);
        Witness.CaptureWriter.CaptureDirectory = FPaths::ConvertRelativePathToFull(Witness.CaptureWriter.CaptureDirectory);
        if (!IFileManager::Get().MakeDirectory(*Witness.CaptureWriter.CaptureDirectory, true))
        {
            Witness.Verdict(false, TEXT("cannot create capture directory"));
            return;
        }
    }
    FString MirrorsMode;
    if (FParse::Value(FCommandLine::Get(), MirrorsWitnessFlag, MirrorsMode))
    {
        Probe->MagicMirrors53 = MakeUnique<FMagicMirrors53Witness>();
        auto& Witness = *Probe->MagicMirrors53;
        Witness.Mode = MirrorsMode;
        if (Probe->Expected != TEXT("Generated") || Probe->ThreeChests51 || Probe->MusicalPlates52
            || Probe->SmallCampfire || !Probe->ManualPuzzle.IsNone()
            || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorMagicMirrors53Tier="), Witness.Tier)
            || Witness.Tier < 1 || Witness.Tier > 3
            || (MirrorsMode != TEXT("Full") && MirrorsMode != TEXT("SavePartial")
                && MirrorsMode != TEXT("SaveClosed") && MirrorsMode != TEXT("SaveClaimed")))
        {
            Witness.Verdict(false, TEXT("requires Generated, tier 1-3 and Full, SavePartial, SaveClosed or SaveClaimed"));
            return;
        }
        auto& Writer = Witness.CaptureWriter;
        Writer.Mode = MirrorsMode;
        Writer.CaptureDirectory = FPaths::ProjectSavedDir() / TEXT("Mirrors53")
            / FString::Printf(TEXT("Tier%d"), Witness.Tier) / MirrorsMode;
        FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorMagicMirrors53CaptureDir="), Writer.CaptureDirectory);
        Writer.CaptureDirectory = FPaths::ConvertRelativePathToFull(Writer.CaptureDirectory);
        if (!IFileManager::Get().MakeDirectory(*Writer.CaptureDirectory, true))
        {
            Witness.Verdict(false, TEXT("cannot create capture directory"));
            return;
        }
    }
    FString GalleryMode;
    if (FParse::Value(FCommandLine::Get(), GalleryWitnessFlag, GalleryMode))
    {
        Probe->Gallery54 = MakeUnique<FGallery54Witness>();
        auto& Witness = *Probe->Gallery54;
        Witness.Mode = GalleryMode;
        if (Probe->Expected != TEXT("Generated") || Probe->ThreeChests51 || Probe->MusicalPlates52
            || Probe->MagicMirrors53 || Probe->SmallCampfire || !Probe->ManualPuzzle.IsNone()
            || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGallery54Tier="), Witness.Tier)
            || Witness.Tier < 1 || Witness.Tier > 3
            || (GalleryMode != TEXT("Full") && GalleryMode != TEXT("SavePartial")
                && GalleryMode != TEXT("SaveClosed") && GalleryMode != TEXT("SaveClaimed")))
        {
            Witness.Verdict(false, TEXT("requires Generated, tier 1-3 and Full, SavePartial, SaveClosed or SaveClaimed"));
            return;
        }
        FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGallery54WeaponSlot="), Witness.WeaponSlot);
        if (Witness.WeaponSlot < 1 || Witness.WeaponSlot > FGirlSaviorWeaponLoadout::SlotCount)
        {
            Witness.Verdict(false, TEXT("weapon slot must be 1 through 3"));
            return;
        }
        auto& Writer = Witness.CaptureWriter;
        Writer.Mode = GalleryMode;
        Writer.CaptureDirectory = FPaths::ProjectSavedDir() / TEXT("Gallery54")
            / FString::Printf(TEXT("Tier%d"), Witness.Tier) / GalleryMode;
        FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGallery54CaptureDir="), Writer.CaptureDirectory);
        Writer.CaptureDirectory = FPaths::ConvertRelativePathToFull(Writer.CaptureDirectory);
        if (!IFileManager::Get().MakeDirectory(*Writer.CaptureDirectory, true))
        {
            Witness.Verdict(false, TEXT("cannot create capture directory"));
            return;
        }
    }
    Probe->bCheckpointRoundTrip = FParse::Param(FCommandLine::Get(), CheckpointRoundTripFlag)
        || Args.Contains(TEXT("CheckpointRoundTrip"));
    if (Probe->bCheckpointRoundTrip && Probe->Expected != TEXT("Generated"))
    {
        Finish(false, TEXT("Checkpoint round trip requires the Generated Table scenario."));
        return;
    }
    FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbePuzzle="), Probe->ExpectedPuzzleRole);
    FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbeMap="), Probe->ExpectedDestination);
    Probe->bCheckSmallReturns = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorProbeSmallReturns"));
    const bool bCombatWitness = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWitnessCombat"));
    Probe->DeadlineSeconds = FPlatformTime::Seconds() + (Probe->SmallCampfire || Probe->ThreeChests51 || Probe->MusicalPlates52 || Probe->MagicMirrors53 || Probe->Gallery54 ? 180.0
        : Probe->bCheckpointRoundTrip || bCombatWitness ? 70.0 : 35.0);
    Probe->RejectCheckSeconds = FPlatformTime::Seconds() + 0.25;
    if (Probe->Expected == TEXT("InitialWrite"))
    {
        Probe->CheckpointCampaignId = Campaign->GetCampaignId();
        Probe->CheckpointGeneration = Campaign->GetGeneration();
        Probe->InitialDepartureHistory = State->LatestGeneratedDepartures;
        if (State->GetActiveExpeditionCheckpoint() || !ReadCheckpointBanks(Probe->InitialBankA, Probe->InitialBankB)
            || !SetInitialWriteFault(*Campaign, Probe->CheckpointCampaignId, true))
        {
            Finish(false, TEXT("Initial write fault requires a clean isolated departure with at least one saved campaign bank."));
            return;
        }
        Probe->bInitialWriteFaultArmed = true;
    }
    Camp->RequestLaunch();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
}

FAutoConsoleCommandWithWorldAndArgs TestGeneratedExpedition(
    TEXT("GirlSavior.TestGeneratedExpedition"),
    TEXT("Check an isolated Table launch. Usage: [scenario] [path length] [CheckpointRoundTrip]."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StartTableProbe));

struct FRuntimeContinueProbe
{
    bool CheckGalleryRestore(const AGirlSaviorExpeditionRoute& Route, const UGirlSaviorExpeditionLootComponent& Loot) const
    {
        FString Mode;
        if (!FParse::Value(FCommandLine::Get(), GalleryWitnessFlag, Mode)) { return true; }
        int32 Tier = 0;
        if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGallery54Tier="), Tier) || Tier < 1 || Tier > 3
            || (Mode != TEXT("SavePartial") && Mode != TEXT("SaveClosed") && Mode != TEXT("SaveClaimed") && Mode != TEXT("Full")))
        {
            return false;
        }
        const auto* Row = Route.SideChallenges.FindByPredicate([this](const auto& Entry)
            { return Entry.RoomId == Saved.Marker.RoomId && Entry.Role == TEXT("MagicShootingGallery"); });
        if (!Row || Row->GalleryTier != Tier || !Row->GalleryBoard.IsValid() || !Row->Reward.IsValid()
            || Row->Actions.Num() != 1 || !Row->Actions[0].IsValid())
        {
            return false;
        }
        const auto* Puzzle = Saved.Route.Runtime.Puzzles.FindByPredicate([Row](const auto& Entry) { return Entry.RoomId == Row->RoomId; });
        const auto* Cache = Saved.Loot.Caches.Find(Row->Reward->CacheId);
        const bool bSolved = Mode != TEXT("SavePartial");
        const bool bClaimed = Mode == TEXT("SaveClaimed") || Mode == TEXT("Full");
        const auto View = Row->GalleryBoard->GetView();
        const auto SavedBag = Saved.MakeLiveLootSnapshot().Bag;
        const auto& LiveBag = Loot.GetBagState();
        if (!Puzzle || !Cache || Puzzle->Tier != Tier || Puzzle->SwitchMask != 0 || Puzzle->bSolved != bSolved
            || Puzzle->Awards.IsEmpty() || Puzzle->Awards != Cache->ResolvedAwards
            || Row->bSolved != bSolved || Row->Reward->IsHidden() == bSolved
            || View.Phase != (bSolved ? GirlSavior::Gallery::EPhase::Solved : GirlSavior::Gallery::EPhase::Ready)
            || View.CurtainOpen != 0. || (View.FinaleAge >= 0. && View.FinaleAge < GirlSavior::Gallery::FinaleSeconds)
            || View.Score != (bSolved ? GirlSavior::Gallery::Total(Tier) : 0) || View.bClaimed != bClaimed
            || (!bClaimed && Row->IsRewardReady() != bSolved) || Loot.IsPuzzleCacheUnlocked(Row->Reward->CacheId) != bSolved
            || Loot.IsCacheOpened(Row->Reward->CacheId) != bClaimed || Cache->bOpened != bClaimed
            || !LiveBag.MaterialCounts.OrderIndependentCompareEqual(SavedBag.MaterialCounts)
            || LiveBag.IndividualFinds != SavedBag.IndividualFinds)
        {
            return false;
        }
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Gallery54 restored tier=%d mask=0 solved=%d claimed=%d"), Tier, bSolved, bClaimed);
        return true;
    }

    bool CheckMirrorsRestore(const AGirlSaviorExpeditionRoute& Route, const UGirlSaviorExpeditionLootComponent& Loot) const
    {
        FString Mode;
        if (!FParse::Value(FCommandLine::Get(), MirrorsWitnessFlag, Mode)) { return true; }
        int32 Tier = 0;
        if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorMagicMirrors53Tier="), Tier) || Tier < 1 || Tier > 3
            || (Mode != TEXT("SavePartial") && Mode != TEXT("SaveClosed") && Mode != TEXT("SaveClaimed") && Mode != TEXT("Full")))
        {
            return false;
        }
        const auto* Row = Route.SideChallenges.FindByPredicate([this](const auto& Entry)
            { return Entry.RoomId == Saved.Marker.RoomId && Entry.Role == TEXT("MagicMirrors"); });
        if (!Row || Row->MirrorTier != Tier || !Row->Reward.IsValid() || Row->Actions.Num() != (Tier == 3 ? 4 : 3))
        {
            return false;
        }
        const auto* Puzzle = Saved.Route.Runtime.Puzzles.FindByPredicate([Row](const auto& Entry) { return Entry.RoomId == Row->RoomId; });
        const auto* Cache = Saved.Loot.Caches.Find(Row->Reward->CacheId);
        const auto Turns = FMagicMirrors53Witness::GetTurns(Tier);
        const bool bSolved = Mode != TEXT("SavePartial");
        const bool bClaimed = Mode == TEXT("SaveClaimed") || Mode == TEXT("Full");
        const uint8 Mask = Turns[Turns.Num() - (bSolved ? 1 : 2)].Mask;
        const auto SavedBag = Saved.MakeLiveLootSnapshot().Bag;
        const auto& LiveBag = Loot.GetBagState();
        if (!Puzzle || !Cache || Puzzle->Tier != Tier || Puzzle->SwitchMask != Mask || Puzzle->bSolved != bSolved
            || Puzzle->Awards.IsEmpty() || Puzzle->Awards != Cache->ResolvedAwards
            || Row->SwitchMask != Mask || Row->bSolved != bSolved || Row->Reward->IsHidden() == bSolved
            || (!bClaimed && Row->IsRewardReady() != bSolved) || Loot.IsPuzzleCacheUnlocked(Row->Reward->CacheId) != bSolved
            || Loot.IsCacheOpened(Row->Reward->CacheId) != bClaimed || Cache->bOpened != bClaimed
            || !LiveBag.MaterialCounts.OrderIndependentCompareEqual(SavedBag.MaterialCounts)
            || LiveBag.IndividualFinds != SavedBag.IndividualFinds)
        {
            return false;
        }
        for (int32 Index = 0; Index < Row->Actions.Num(); ++Index)
        {
            if (!Row->Actions[Index].IsValid() || Row->ActionIndex(Row->Actions[Index].Get()) != (bSolved ? INDEX_NONE : Index))
            {
                return false;
            }
        }
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("MagicMirrors53 restored tier=%d mask=%u solved=%d claimed=%d"),
            Tier, uint32(Mask), bSolved, bClaimed);
        return true;
    }

    bool CheckMusicalPlatesRestore(const AGirlSaviorExpeditionRoute& Route, const UGirlSaviorExpeditionLootComponent& Loot) const
    {
        FString Mode;
        if (!FParse::Value(FCommandLine::Get(), MusicalPlatesWitnessFlag, Mode)) { return true; }
        if (Mode != TEXT("RestoreHinted") && Mode != TEXT("RestoreClosed") && Mode != TEXT("RestoreClaimed")) { return false; }
        const auto* Puzzle = Route.FixedSidePuzzle.Get();
        if (!IsValid(Puzzle) || !IsValid(Puzzle->RewardCache)) { return false; }
        const auto* Row = Saved.Route.Runtime.Puzzles.FindByPredicate([Puzzle](const auto& Entry) { return Entry.RoomId == Puzzle->RoomId; });
        const auto* Cache = Saved.Loot.Caches.Find(Puzzle->RewardCache->CacheId);
        const bool bSolved = Mode != TEXT("RestoreHinted");
        const bool bClaimed = Mode == TEXT("RestoreClaimed");
        const auto Phase = bSolved ? EGirlSaviorMusicalPlatesPhase::Solved : EGirlSaviorMusicalPlatesPhase::AwaitShow;
        if (!Row || !Cache || !Row->bHintRevealed || !Row->bHintUnlocked || Row->ErrorCount != 2
            || Row->bSolved != bSolved || Cache->bOpened != bClaimed || Cache->ResolvedAwards != Row->Awards
            || Puzzle->GetPhase() != Phase || Puzzle->GetEnteredCount() != 0 || Puzzle->IsActorTickEnabled()
            || (bSolved && !FMusicalPlates52Witness::HasSolvedPlates(*Puzzle))
            || !FMusicalPlates52Witness::VerifyMusicalSlots(*Puzzle, Route, TEXT("Restore"))
            || !Puzzle->IsHintAvailable() || !Puzzle->IsHintRevealed() || Puzzle->GetErrorCount() != 2
            || Puzzle->RewardCache->IsHidden() == bSolved || Loot.IsCacheOpened(Puzzle->RewardCache->CacheId) != bClaimed
            || Loot.IsPuzzleCacheUnlocked(Puzzle->RewardCache->CacheId) != bSolved)
        {
            return false;
        }
        const auto SavedBag = Saved.MakeLiveLootSnapshot().Bag;
        const auto& LiveBag = Loot.GetBagState();
        const auto* Lid = FindObjectFast<USceneComponent>(Puzzle->RewardCache.Get(), TEXT("LidHinge"));
        const bool bPassed = Lid && Lid->GetRelativeRotation().Quaternion().Equals(FRotator(bClaimed ? 105 : 0, 0, 0).Quaternion(), .001)
            && SavedBag.MaterialCounts.OrderIndependentCompareEqual(LiveBag.MaterialCounts)
            && SavedBag.IndividualFinds == LiveBag.IndividualFinds;
        UE_LOG(LogGeneratedExpeditionProbe, Display,
            TEXT("MusicalPlates52 restored mode=%s pass=%d tier=%d seed=%d yaw=%.0f errors=2 hint=1 solved=%d claimed=%d"),
            *Mode, bPassed, Row->Tier, Saved.Route.Assembly.Seed, Puzzle->GetActorRotation().Yaw, bSolved, bClaimed);
        return bPassed;
    }

    bool CheckChestRestore(const AGirlSaviorExpeditionRoute& Route, const UGirlSaviorExpeditionLootComponent& Loot,
        const FVector& RoomCenter) const
    {
        using namespace GirlSavior::ThreeChests;
        const auto* Row = Route.SideChallenges.FindByPredicate([this](const auto& Entry)
            { return Entry.RoomId == Saved.Marker.RoomId && Entry.Role == TEXT("ThreeChests"); });
        if (!Row) { return true; }
        const auto* Puzzle = Saved.Route.Runtime.Puzzles.FindByPredicate([Row](const auto& Entry)
            { return Entry.RoomId == Row->RoomId; });
        const auto* Cache = Saved.Loot.Caches.Find(FGirlSaviorSideChallenge::Cache(Row->RoomId));
        if (!Puzzle || !Cache || !Row->ChestPresentation.IsValid() || !Row->Reward.IsValid()
            || Row->Actions.Num() != 3 || Row->Indicators.Num() != 3 || Row->SwitchMask != Puzzle->SwitchMask
            || Row->Errors != Puzzle->ErrorCount || Row->bSolved != Puzzle->bSolved
            || Row->Reward->IsHidden() == Row->bSolved || Loot.IsCacheOpened(Row->Reward->CacheId) != Cache->bOpened
            || !Loot.GetBagState().MaterialCounts.OrderIndependentCompareEqual(Saved.MakeLiveLootSnapshot().Bag.MaterialCounts))
        {
            return false;
        }
        const FLayout Layout(RoomCenter,Saved.Route.Assembly.Seed);
        const auto HasPose = [](AActor* Actor, double Pitch)
        {
            const auto* Pivot = Actor ? FindObjectFast<USceneComponent>(Actor,TEXT("LidHinge")) : nullptr;
            return Pivot && Pivot->GetRelativeRotation().Quaternion().Equals(FRotator(Pitch,0,0).Quaternion(),.001);
        };
        for (int32 Role = 0; Role < 3; ++Role)
        {
            const bool bOpened = Role == Seal ? Row->bSolved : !!(Row->SwitchMask & (1 << Role));
            auto* Choice = Row->Indicators[Role].Get();
            if (!HasPose(Choice,bOpened ? (Role == Mimic ? 13 : 105) : 0)
                || !Choice->GetActorTransform().Equals(Layout.Choice(Role),.01)
                || Row->ActionIndex(Row->Actions[Role].Get()) != (bOpened || Row->bSolved ? INDEX_NONE : Role))
            {
                return false;
            }
        }
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("ThreeChests51 restored mask=%u solved=%d claimed=%d"),
            uint32(Row->SwitchMask),Row->bSolved,Cache->bOpened);
        return HasPose(Row->Reward.Get(),Cache->bOpened ? 105 : 0)
            && Row->Reward->GetActorTransform().Equals(Layout.Reward,.01);
    }

    TWeakObjectPtr<UGameInstance> Instance;
    TWeakObjectPtr<UWorld> Origin;
    TArray<uint8> BankA;
    TArray<uint8> BankB;
    FGirlSaviorExpeditionCheckpoint Saved;
    FGuid CampaignId;
    int64 Generation = 0;
    double DeadlineSeconds = 0.0;
    double HeldSinceSeconds = 0.0;
    double HeldWorldSeconds = 0.0;
    FVector HeldLocation = FVector::ZeroVector;
    bool bMenu = false;
    FString CampfireMode;
    FString CampfireCapture;
    FString PendingCampfireCapture;
    TWeakObjectPtr<AGirlSaviorExpeditionCampfire> RestoredHearth;
    bool bCampfireCaptureRequested = false;
    bool bReleased = false;

    bool Start(UWorld& World, UGirlSaviorExpeditionSessionSubsystem& Session,
        const UGirlSaviorCampaignSaveSubsystem& Campaign, const FGirlSaviorExpeditionCheckpoint& Checkpoint)
    {
        if (!Campaign.UsesIsolatedCampaignStorage() || !Checkpoint.IsStructurallyValid() || !Checkpoint.Route.IsRuntimeGenerated()
            || Checkpoint.MissionId != GetProbeMission() || !ReadCheckpointBanks(BankA, BankB))
        {
            return Finish(false, TEXT("Read-only Continue requires a copied v11 bank in the selected isolated profile."));
        }
        Saved = Checkpoint;
        CampaignId = Campaign.GetCampaignId();
        Generation = Campaign.GetGeneration();
        Origin = &World;
        if (bMenu)
        {
            for (TObjectIterator<UGirlSaviorSessionMenuWidget> It; It; ++It)
            {
                if (It->GetWorld() == &World && It->IsInViewport())
                {
                    It->OnContinue.ExecuteIfBound();
                    break;
                }
            }
        }
        else
        {
            auto* Camp = Cast<AGirlSaviorCampPlayerController>(World.GetFirstPlayerController());
            auto* Table = FindExpeditionTable(World);
            if (!Camp || !Table) { return Finish(false, TEXT("Cold Continue did not find the Camp Table.")); }
            Table->Interact(*Camp);
            if (Camp->GetCurrentPage() != EGirlSaviorCampPage::ContinueExpedition)
            {
                return Finish(false, TEXT("The Camp Table did not offer Continue."));
            }
            Camp->RequestResume();
        }
        return Session.IsLaunchPendingFrom(World) || Finish(false, TEXT("Continue did not schedule trusted travel."));
    }

    bool Tick()
    {
        if (FPlatformTime::Seconds() >= DeadlineSeconds || !Instance.IsValid())
        {
            return Finish(false, TEXT("Cold read-only Continue timed out."));
        }
        auto* World = Instance->GetWorld();
        auto* Session = Instance->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
        const auto* Profile = Instance->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
        const auto* Campaign = Profile ? Profile->GetCampaignSave() : nullptr;
        const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
        const auto* Checkpoint = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
        if (!World || !Session || !Campaign || !Checkpoint) { return true; }
        if (!Saved.RunId.IsValid()) { return Start(*World, *Session, *Campaign, *Checkpoint); }
        if (Campaign->GetCampaignId() != CampaignId || Campaign->GetGeneration() != Generation || !Checkpoint->MatchesIntent(Saved))
        {
            return Finish(false, TEXT("Continue changed the committed campaign or the checkpoint."));
        }
        if (World == Origin.Get() || !Session->IsExpeditionActive(*World, Saved.RunId)) { return true; }
        const auto* Controller = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
        const auto* Launch = Session->GetAdmittedLaunch(*World, Saved.RunId);
        auto Encounter = TActorIterator<AGirlSaviorCombatEncounter>(World);
        auto* Hero = Encounter ? Encounter->GetHero() : nullptr;
        const auto* Route = Encounter ? Encounter->GetBoundExpeditionRoute() : nullptr;
        if (!Controller || !Launch || !Launch->AssemblyRecord || !Hero || !Route
            || !MatchesMap(*World, *Saved.DestinationMap.GetLongPackageName())
            || !MatchesLiveRuntimeRoute(*Launch->AssemblyRecord, Saved, *Route, HeldSinceSeconds == 0.0))
        {
            return Finish(false, TEXT("Continue did not reconstruct the exact recorded live route."));
        }
        const auto* MarkerRoom = Encounter->Rooms.FindByPredicate([this](const auto& Room)
            { return IsValid(Room.Get()) && Room->RoomId == Saved.Marker.RoomId; });
        if (!MarkerRoom || (!bCampfireCaptureRequested && !(*MarkerRoom)->ContainsPoint(Hero->GetActorLocation()))
            || !FMath::IsNearlyEqual(Hero->GetDamageReceiver()->GetHealth(), Saved.Hero.Health))
        {
            return Finish(false, TEXT("Continue did not place the hero at the recorded room with the recorded health."));
        }
        if (HeldSinceSeconds == 0.0)
        {
            HeldSinceSeconds = FPlatformTime::Seconds();
            HeldWorldSeconds = World->GetTimeSeconds();
            HeldLocation = Hero->GetActorLocation();
        }
        if (!bReleased)
        {
            if (!World->IsPaused() || Controller->GetGameplayInputAvailable() || World->GetTimeSeconds() != HeldWorldSeconds
                || !Hero->GetActorLocation().Equals(HeldLocation))
            {
                return Finish(false, TEXT("Continue did not hold the restored world at the recorded arrival."));
            }
            if (FPlatformTime::Seconds() - HeldSinceSeconds < 0.5) { return true; }
            if (!CampfireMode.IsEmpty())
            {
                const bool bBurning = CampfireMode == TEXT("ResumeBurning");
                const auto Phase = bBurning ? EGirlSaviorCampfirePhase::Burning : EGirlSaviorCampfirePhase::Spent;
                const auto* Fire = Saved.Campfires.FindByPredicate([Phase](const auto& Row) { return Row.Phase == Phase; });
                RestoredHearth = Fire ? Route->FindCampfireBySource(Fire->SourceId) : nullptr;
                const auto* LiveUpgrades = Encounter->GetExpeditionUpgradeRun();
                if (!RestoredHearth.IsValid() || RestoredHearth->GetCampfirePhase() != Phase
                    || !RestoredHearth->Boundary || RestoredHearth->Boundary->IsProtectionActive() != bBurning
                    || RestoredHearth->HearthLight->IsVisible() != bBurning
                    || !FMath::IsNearlyEqual(RestoredHearth->GetRemainingBurnSeconds(), Fire->BurnRemainingSeconds, 0.04)
                    || (LiveUpgrades ? !Algo::Compare(LiveUpgrades->GetAcquiredCardIds(), Saved.Upgrades.AcquiredCardIds)
                        : !Saved.Upgrades.AcquiredCardIds.IsEmpty()))
                {
                    return Finish(false, TEXT("Cold Continue did not restore the expected hearth state, timer or upgrades."));
                }
                UE_LOG(LogGeneratedExpeditionProbe, Display,
                    TEXT("GIRLSAVIOR_48_RESTORE phase=%s run=%s source=%s generation=%lld marker=%s remaining=%.4f upgrades=%d held=1"),
                    *CampfireMode, *Saved.RunId.ToString(EGuidFormats::Digits), *Fire->SourceId.ToString(), Generation,
                    *Saved.Marker.MarkerId.ToString(), Fire->BurnRemainingSeconds, Saved.Upgrades.AcquiredCardIds.Num());
            }
            if (!CheckChestRestore(*Route,Encounter->GetExpeditionLoot(),(*MarkerRoom)->GetActorLocation()))
            {
                return Finish(false, TEXT("Cold Continue changed a chest pose, action, mask or award."));
            }
            if (!CheckGalleryRestore(*Route, Encounter->GetExpeditionLoot()))
            {
                return Finish(false, TEXT("Cold Continue changed Gallery54 round, reward or loot"));
            }
            if (!CheckMirrorsRestore(*Route, Encounter->GetExpeditionLoot()))
            {
                return Finish(false, TEXT("Cold Continue changed Magic Mirrors pose, actions, reward or loot"));
            }
            if (!CheckMusicalPlatesRestore(*Route, Encounter->GetExpeditionLoot()))
            {
                return Finish(false, TEXT("Cold Continue changed Musical Plates phase, hint, errors, chest pose or loot"));
            }
            Encounter->ContinueCheckpointPause();
            bReleased = true;
            return true;
        }
        TArray<uint8> CurrentBankA;
        TArray<uint8> CurrentBankB;
        if (!ReadCheckpointBanks(CurrentBankA, CurrentBankB) || CurrentBankA != BankA || CurrentBankB != BankB
            || World->IsPaused() || !Controller->GetGameplayInputAvailable())
        {
            return Finish(false, TEXT("Continue changed a bank or failed to release gameplay."));
        }
        if (!CampfireMode.IsEmpty() && !RestoredHearth.IsValid())
        {
            return Finish(false, TEXT("Restored hearth disappeared before verification."));
        }
        if (RestoredHearth.IsValid())
        {
            if (!bCampfireCaptureRequested)
            {
                if (!World->GetGameViewport() || !World->GetGameViewport()->Viewport)
                {
                    return Finish(false, TEXT("Cold hearth capture requires a rendered game viewport."));
                }
                FVector Position = RestoredHearth->GetActorLocation();
                if (!RestoredHearth->EgressAnchors.IsEmpty() && IsValid(RestoredHearth->EgressAnchors[0]))
                {
                    Position += (RestoredHearth->EgressAnchors[0]->GetActorLocation() - Position).GetSafeNormal2D() * 105.0;
                }
                if (!FSmallCampfireWitness::MoveHero(*Hero, Position))
                {
                    return Finish(false, TEXT("Could not stage camera at restored hearth."));
                }
                FString CaptureDirectory;
                FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorSmallCampfireCaptureDir="), CaptureDirectory);
                if (CaptureDirectory.IsEmpty()) { CaptureDirectory = FPaths::ProjectSavedDir() / TEXT("SmallCampfireWitness"); }
                CaptureDirectory = FPaths::ConvertRelativePathToFull(CaptureDirectory);
                IFileManager::Get().MakeDirectory(*CaptureDirectory, true);
                CampfireCapture = CaptureDirectory / (TEXT("48-") + CampfireMode + TEXT(".png"));
                if (IFileManager::Get().FileExists(*CampfireCapture))
                {
                    return Finish(false, FString::Printf(TEXT("Use a fresh capture directory: %s"), *CampfireCapture));
                }
                bCampfireCaptureRequested = true;
                HeldSinceSeconds = FPlatformTime::Seconds();
                return true;
            }
            if (FPlatformTime::Seconds() - HeldSinceSeconds < 0.65) { return true; }
            const auto Interaction = Route->GetInteractionView(*Hero);
            if (RestoredHearth->CanIgnite(**Encounter) || (CampfireMode == TEXT("ResumeSpent") && !Interaction.bCampfireSpentNearby))
            {
                return Finish(false, TEXT("Cold Continue did not restore the hearth interaction state."));
            }
            if (!CampfireCapture.IsEmpty())
            {
                if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
                FScreenshotRequest::RequestScreenshot(CampfireCapture, true, false);
                PendingCampfireCapture = MoveTemp(CampfireCapture);
                CampfireCapture.Reset();
                return true;
            }
            if (IFileManager::Get().FileSize(*PendingCampfireCapture) <= 0) { return true; }
            return Finish(true, FString::Printf(TEXT("scenario=SmallCampfire mode=%s banksUnchanged=1"), *CampfireMode));
        }
        return Finish(true, FString::Printf(TEXT("scenario=%s mission=%s run=%s revision=%d generation=%lld marker=%s rooms=%d connections=%d banksUnchanged=1"),
            bMenu ? TEXT("ResumeMenu") : TEXT("ResumeTable"), *Saved.MissionId.ToString(), *Saved.RunId.ToString(EGuidFormats::Digits),
            Saved.RecordVersion, Generation, *Saved.Marker.MarkerId.ToString(), Saved.Route.Rooms.Num(), Saved.Route.Connections.Num()));
    }
};

const FDelegateHandle StartPackagedTableProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    FString Scenario;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbe="), Scenario))
    {
        return;
    }
    const bool bColdResume = Scenario == TEXT("ResumeTable") || Scenario == TEXT("ResumeMenu");
    FString CampfireMode;
    if (bColdResume && FParse::Value(FCommandLine::Get(), SmallCampfireWitnessFlag, CampfireMode)
        && CampfireMode != TEXT("ResumeBurning") && CampfireMode != TEXT("ResumeSpent"))
    {
        Finish(false, TEXT("Use ResumeBurning or ResumeSpent for SmallCampfire Continue."));
        return;
    }
    if (!bColdResume && Scenario != TEXT("Generated")
        && Scenario != TEXT("PuzzleFallback") && Scenario != TEXT("PuzzleSideWitness")
        && Scenario != TEXT("Reject") && Scenario != TEXT("Recovery") && Scenario != TEXT("Timeout")
        && Scenario != TEXT("InitialWrite"))
    {
        Finish(false, FString::Printf(TEXT("Unknown generated Table scenario: %s"), *Scenario));
        return;
    }
    FString PathLength;
    FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbePath="), PathLength);
    const double Deadline = FPlatformTime::Seconds() + 35.0;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Scenario, PathLength, Deadline, bColdResume, CampfireMode](float)
    {
        if (FPlatformTime::Seconds() >= Deadline)
        {
            return Finish(false, TEXT("Timed out waiting for the saved Camp Table and local controller."));
        }
        if (!GEngine)
        {
            return true;
        }
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            auto* World = Context.World();
            if (!World || !World->IsGameWorld() || World->GetTimeSeconds() < 0.5)
            {
                continue;
            }
            if (bColdResume && Scenario == TEXT("ResumeMenu") && GirlSavior::MainMenu::IsMenuWorld(*World))
            {
                auto Probe = MakeShared<FRuntimeContinueProbe>();
                Probe->Instance = World->GetGameInstance();
                Probe->DeadlineSeconds = Deadline + 35.0;
                Probe->bMenu = true;
                Probe->CampfireMode = CampfireMode;
                FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
                return false;
            }
            if (!MatchesMap(*World, CampMap)) { continue; }
            auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
            if (Camp && Camp->GetPawn() && Camp->GetCurrentPage() == EGirlSaviorCampPage::Walking)
            {
                Camp->SetAllowBackgroundViewportInputForTest(true);
                UWidgetBlueprintLibrary::SetFocusToGameViewport();
                if (Camp->CanUseGameplayInput())
                {
                    if (bColdResume && Scenario == TEXT("ResumeTable"))
                    {
                        auto Probe = MakeShared<FRuntimeContinueProbe>();
                        Probe->Instance = World->GetGameInstance();
                        Probe->DeadlineSeconds = Deadline + 35.0;
                        Probe->CampfireMode = CampfireMode;
                        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
                    }
                    else if (!bColdResume)
                    {
                        StartTableProbe({Scenario, PathLength}, World);
                    }
                    else { continue; }
                    return false;
                }
            }
        }
        return true;
    }));
});

enum class EColdCheckpointPhase : uint8
{
    Camp,
    Launch,
    Hold,
    Release,
    Settle,
    Acknowledge
};

struct FColdCheckpointProbe
{
    FString Scenario;
    FString Profile;
    FGuid CampaignId;
    FGuid RunId;
    int64 Generation = 0;
    FName MarkerId;
    double DeadlineSeconds = 0.0;
    EColdCheckpointPhase Phase = EColdCheckpointPhase::Camp;
    TWeakObjectPtr<UGameInstance> Instance;
    TWeakObjectPtr<UWorld> CampWorld;
    TWeakObjectPtr<UWorld> HeldWorld;
    FGirlSaviorExpeditionCheckpoint SavedCheckpoint;
    FVector HeldLocation = FVector::ZeroVector;
    double HoldStartedSeconds = 0.0;
    double HeldWorldSeconds = 0.0;
    bool bPositionedOutsideEntryShelter = false;

    bool FinishColdProbe(uint8 ExitCode, const FString& Details) const
    {
        UE_LOG(LogGeneratedExpeditionProbe, Display,
            TEXT("GIRLSAVIOR_17E_%s scenario=%s profile=%s campaign=%s run=%s generation=%lld marker=%s phase=%d status=%d %s"),
            ExitCode == 0 ? TEXT("PASS") : TEXT("FAIL"), *Scenario, *Profile,
            *CampaignId.ToString(EGuidFormats::Digits), *RunId.ToString(EGuidFormats::Digits),
            Generation, *MarkerId.ToString(), int32(Phase), ExitCode, *Details);
        FPlatformMisc::RequestExitWithStatus(false, ExitCode);
        return false;
    }

    bool ReadExpectedIdentity()
    {
        FGuid ProfileId;
        FString ConflictingScenario;
        if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Profile)
            || !FGuid::ParseExact(Profile, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid()
            || FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbe="), ConflictingScenario))
        {
            return false;
        }
        if (Scenario == TEXT("Seed")) { return true; }
        FString CampaignText, RunText, GenerationText, MarkerText;
        if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorColdCheckpointCampaign="), CampaignText)
            || !FGuid::ParseExact(CampaignText, EGuidFormats::Digits, CampaignId) || !CampaignId.IsValid()
            || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorColdCheckpointRun="), RunText)
            || !FGuid::ParseExact(RunText, EGuidFormats::Digits, RunId) || !RunId.IsValid()
            || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorColdCheckpointGeneration="), GenerationText)
            || !LexTryParseString(Generation, *GenerationText) || Generation <= 0)
        {
            return false;
        }
        if (Scenario != TEXT("ResumeExtract"))
        {
            return Scenario == TEXT("ReadResult") || Scenario == TEXT("AcknowledgeResult")
                || Scenario == TEXT("ReadAcknowledged");
        }
        if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorColdCheckpointMarker="), MarkerText)) { return false; }
        MarkerId = FName(*MarkerText);
        return !MarkerId.IsNone();
    }

    bool TickCamp(UWorld& World, AGirlSaviorCampPlayerController& Camp,
        UGirlSaviorExpeditionSessionSubsystem& Session, const UGirlSaviorCampaignSaveSubsystem& Campaign,
        const FGirlSaviorCampaignState& State)
    {
        if (Camp.GetCurrentPage() == EGirlSaviorCampPage::CampEntryRecovery
            || Camp.GetCurrentPage() == EGirlSaviorCampPage::CampEntryStatus)
        {
            return FinishColdProbe(21, TEXT("reason=CampEntryFailed"));
        }
        const auto* Checkpoint = State.GetActiveExpeditionCheckpoint();
        const auto* Result = Campaign.GetPendingExpeditionResult();
        if (Scenario == TEXT("Seed") || Scenario == TEXT("ResumeExtract"))
        {
            if (Camp.GetCurrentPage() != EGirlSaviorCampPage::Walking || Result)
            {
                return FinishColdProbe(21, TEXT("reason=CampCannotUseTable"));
            }
            auto* Table = FindExpeditionTable(World);
            if (!Table) { return FinishColdProbe(21, TEXT("reason=MissingTable")); }
            Camp.SetAllowBackgroundViewportInputForTest(true);
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            if (!Camp.CanUseGameplayInput()) { return true; }
            if (Scenario == TEXT("Seed"))
            {
                if (Checkpoint || !State.ExpeditionReceipts.IsEmpty() || !State.RescueObjectiveReceipts.IsEmpty())
                {
                    return FinishColdProbe(22, TEXT("reason=SeedRequiresFreshProfile"));
                }
                CampaignId = Campaign.GetCampaignId();
                Generation = Campaign.GetGeneration();
                Table->Interact(Camp);
                FText Error;
                if (!Camp.TrySelectExpeditionMission(TEXT("Rescue.Liora"), Error))
                {
                    return FinishColdProbe(22, FString::Printf(TEXT("reason=LioraSelectionFailed detail=%s"), *Error.ToString()));
                }
                Camp.OpenPreparationPage();
                if (Camp.GetCurrentPage() != EGirlSaviorCampPage::Preparation)
                {
                    return FinishColdProbe(22, TEXT("reason=TablePreparationFailed"));
                }
                Camp.RequestLaunch();
            }
            else
            {
                if (!Checkpoint || !Checkpoint->IsStructurallyValid() || Checkpoint->RunId != RunId
                    || Checkpoint->Marker.MarkerId != MarkerId || Campaign.GetCampaignId() != CampaignId
                    || Campaign.GetGeneration() != Generation || Checkpoint->MissionId != TEXT("Rescue.Liora"))
                {
                    return FinishColdProbe(23, TEXT("reason=ColdCheckpointIdentityMismatch"));
                }
                SavedCheckpoint = *Checkpoint;
                Table->Interact(Camp);
                if (Camp.GetCurrentPage() != EGirlSaviorCampPage::ContinueExpedition || !Camp.GetModalWidget())
                {
                    return FinishColdProbe(23, TEXT("reason=TableContinueMissing"));
                }
                Camp.RequestResume();
            }
            if (!Session.IsLaunchPendingFrom(World))
            {
                return FinishColdProbe(23, TEXT("reason=TableTravelDidNotStart"));
            }
            CampWorld = &World;
            Phase = EColdCheckpointPhase::Launch;
            return true;
        }

        const auto* Receipt = FindSingleEarlyExit(State);
        if (!Receipt || Campaign.GetCampaignId() != CampaignId || Campaign.GetGeneration() != Generation)
        {
            return FinishColdProbe(26, TEXT("reason=ColdResultIdentityMismatch"));
        }
        if (Scenario == TEXT("ReadAcknowledged"))
        {
            if (Result || State.PendingExpeditionResultRunId.IsValid() || Camp.GetCurrentPage() != EGirlSaviorCampPage::Walking)
            {
                return FinishColdProbe(26, TEXT("reason=AcknowledgedResultReappeared"));
            }
            return FinishColdProbe(0, TEXT("checkpoint=0 receipts=1 unread=0 page=Walking"));
        }
        auto* Results = Cast<UGirlSaviorExpeditionResultsWidget>(Camp.GetModalWidget());
        if (Result != Receipt || Camp.GetCurrentPage() != EGirlSaviorCampPage::Results || !Results)
        {
            return FinishColdProbe(26, TEXT("reason=UnreadResultScreenMissing"));
        }
        if (Scenario == TEXT("ReadResult"))
        {
            return FinishColdProbe(0, TEXT("checkpoint=0 receipts=1 unread=1 page=Results"));
        }
        if (!Results->OnAcknowledge.ExecuteIfBound())
        {
            return FinishColdProbe(26, TEXT("reason=UnreadResultActionMissing"));
        }
        Phase = EColdCheckpointPhase::Acknowledge;
        return true;
    }

    const FGirlSaviorExpeditionReceipt* FindSingleEarlyExit(const FGirlSaviorCampaignState& State) const
    {
        if (State.GetActiveExpeditionCheckpoint() || State.ResumeDestination != EGirlSaviorResumeDestination::Camp
            || State.ExpeditionReceipts.Num() != 1)
        {
            return nullptr;
        }
        const auto& Receipt = State.ExpeditionReceipts[0];
        return Receipt.RunId == RunId && Receipt.MissionId == TEXT("Rescue.Liora") && Receipt.bHasFullReport
            && Receipt.Outcome == EGirlSaviorExpeditionOutcome::Extracted && Receipt.Report.Request.RunId == RunId
            && Receipt.Report.Request.Ending == EGirlSaviorExpeditionEnding::EarlyExit ? &Receipt : nullptr;
    }

    bool TickExpedition(UWorld& World, UGirlSaviorExpeditionSessionSubsystem& Session,
        const UGirlSaviorCampaignSaveSubsystem& Campaign, const FGirlSaviorCampaignState& State)
    {
        auto* Controller = Cast<AGirlSaviorPlayerController>(World.GetFirstPlayerController());
        TActorIterator<AGirlSaviorCombatEncounter> Encounter(&World);
        if (!Encounter || !Controller) { return true; }
        if (Encounter->GetRunState() == EGirlSaviorRunState::Recovery)
        {
            return FinishColdProbe(23, TEXT("reason=ExpeditionRecovery"));
        }
        const FGuid ActiveRun = Session.GetActiveRunId(World);
        if (!ActiveRun.IsValid() || !Session.IsExpeditionActive(World, ActiveRun)) { return true; }
        auto* Hero = Encounter->GetHero();
        auto* Vitals = Hero ? Hero->GetDamageReceiver() : nullptr;
        const auto* Checkpoint = State.GetActiveExpeditionCheckpoint();
        auto* Route = Encounter->GetBoundExpeditionRoute();
        if (!Checkpoint || Session.GetVerifiedCheckpoint(World) != Checkpoint || Campaign.GetCampaignId() != CampaignId
            || Checkpoint->RunId != ActiveRun || !MatchesMap(World, *Checkpoint->DestinationMap.GetLongPackageName())
            || !Vitals || Controller->GetPawn() != Hero || !Route)
        {
            return FinishColdProbe(24, TEXT("reason=VerifiedCheckpointOrPawnMismatch"));
        }
        if (Scenario == TEXT("Seed"))
        {
            if (Encounter->GetRunState() != EGirlSaviorRunState::Active) { return StageLiveGameplay(World, **Encounter, *Hero); }
            if (!Checkpoint->IsStructurallyValid() || Checkpoint->MissionId != TEXT("Rescue.Liora")
                || Checkpoint->Trigger != EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch
                || Campaign.GetGeneration() <= Generation || !Controller->GetGameplayInputAvailable()
                || !FMath::IsNearlyEqual(Vitals->GetHealth(), Checkpoint->Hero.Health))
            {
                return FinishColdProbe(24, TEXT("reason=FreshCheckpointNotPlayable"));
            }
            RunId = ActiveRun;
            Generation = Campaign.GetGeneration();
            MarkerId = Checkpoint->Marker.MarkerId;
            const double SavedHealth = Checkpoint->Hero.Health;
            const double UnsavedHealth = SavedHealth * 0.75;
            TArray<uint8> BankA, BankB, PausedBankA, PausedBankB;
            if (!ReadCheckpointBanks(BankA, BankB) || !Vitals->TryRestoreExpeditionHealth(UnsavedHealth)
                || !FMath::IsNearlyEqual(Vitals->GetHealth(), UnsavedHealth)
                || !Encounter->TryOpenCheckpointPause() || !World.IsPaused() || Controller->GetGameplayInputAvailable()
                || Campaign.GetGeneration() != Generation || !ReadCheckpointBanks(PausedBankA, PausedBankB)
                || BankA != PausedBankA || BankB != PausedBankB)
            {
                return FinishColdProbe(24, TEXT("reason=UnsavedHealthOrPauseFailed"));
            }
            return FinishColdProbe(0, FString::Printf(
                TEXT("map=%s room=%s connection=%s opening=%s savedHealth=%.6f quittingHealth=%.6f bankA=%d bankB=%d quit=DevelopmentHarness"),
                *Checkpoint->DestinationMap.GetLongPackageName(), *Checkpoint->Marker.RoomId.ToString(),
                *Checkpoint->Marker.ConnectionId.ToString(), *Checkpoint->Marker.OpeningId.ToString(),
                SavedHealth, Vitals->GetHealth(), BankA.Num(), BankB.Num()));
        }

        if (ActiveRun != RunId || Campaign.GetGeneration() != Generation || !Checkpoint->MatchesIntent(SavedCheckpoint))
        {
            return FinishColdProbe(24, TEXT("reason=ResumedCheckpointChanged"));
        }
        if (Phase == EColdCheckpointPhase::Launch)
        {
            const auto* EntryRoom = Route->GetEntryRoom();
            if (!EntryRoom || EntryRoom->RoomId != Checkpoint->Marker.RoomId || !EntryRoom->ContainsPoint(Hero->GetActorLocation())
                || !FMath::IsNearlyEqual(Vitals->GetHealth(), Checkpoint->Hero.Health))
            {
                return FinishColdProbe(24, TEXT("reason=RestoredRoomOrHealthMismatch"));
            }
            HeldWorld = &World;
            HeldLocation = Hero->GetActorLocation();
            HoldStartedSeconds = FPlatformTime::Seconds();
            HeldWorldSeconds = World.GetTimeSeconds();
            Phase = EColdCheckpointPhase::Hold;
        }
        if (Phase == EColdCheckpointPhase::Hold)
        {
            if (HeldWorld.Get() != &World || !World.IsPaused() || Controller->GetGameplayInputAvailable()
                || World.GetTimeSeconds() != HeldWorldSeconds || !Hero->GetActorLocation().Equals(HeldLocation)
                || !FMath::IsNearlyEqual(Vitals->GetHealth(), Checkpoint->Hero.Health))
            {
                return FinishColdProbe(24, TEXT("reason=HeldGameplayAdvanced"));
            }
            const double HoldSeconds = FPlatformTime::Seconds() - HoldStartedSeconds;
            if (HoldSeconds < 1.0) { return true; }
            Encounter->ContinueCheckpointPause();
            if (World.IsPaused() || !Controller->GetGameplayInputAvailable())
            {
                return FinishColdProbe(24, TEXT("reason=ContinueDidNotReleaseGameplay"));
            }
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_17E_RESUMED run=%s generation=%lld marker=%s held=%.3f health=%.6f spawn=%s"),
                *RunId.ToString(EGuidFormats::Digits), Generation, *MarkerId.ToString(), HoldSeconds,
                Vitals->GetHealth(), *HeldLocation.ToString());
            Phase = EColdCheckpointPhase::Release;
            return true;
        }
        if (World.GetTimeSeconds() <= HeldWorldSeconds) { return true; }
        if (Encounter->GetRunState() != EGirlSaviorRunState::Active) { return StageLiveGameplay(World, **Encounter, *Hero); }
        return RequestEarlyExtraction(World, *Hero, *Route);
    }

    bool StageLiveGameplay(UWorld& World, AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero)
    {
        if (bPositionedOutsideEntryShelter) { return true; }
        if (World.IsPaused() || Encounter.GetRunState() != EGirlSaviorRunState::Waiting
            || !MoveWitnessOutOfShelter(World, Encounter, Hero, Hero.GetActorLocation()))
        {
            return FinishColdProbe(24, TEXT("reason=CouldNotEnterLiveGameplay"));
        }
        bPositionedOutsideEntryShelter = true;
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_17E_STAGING purpose=LeaveEntryShelter location=%s"),
            *Hero.GetActorLocation().ToString());
        return true;
    }

    bool RequestEarlyExtraction(UWorld& World, AGirlSaviorCharacter& Hero, AGirlSaviorExpeditionRoute& Route)
    {
        auto* Exit = Route.EarlyExtraction.Get();
        if (!Exit || !Exit->InteractionVolume)
        {
            return FinishColdProbe(25, TEXT("reason=MissingEarlyExit"));
        }
        if (!Exit->IsPawnInReach(Hero))
        {
            const FVector Destination = Exit->InteractionVolume->GetComponentLocation();
            if (!Hero.SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics)
                || !Exit->IsPawnInReach(Hero))
            {
                return FinishColdProbe(25, TEXT("reason=EarlyExitOutOfReach"));
            }
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("GIRLSAVIOR_17E_STAGING purpose=ReachEarlyExtraction location=%s"),
                *Destination.ToString());
        }
        FText Error;
        if (World.IsPaused() || !Route.TryInteract(Hero, Error))
        {
            return FinishColdProbe(25, FString::Printf(TEXT("reason=EarlyExitInteractionFailed detail=%s"), *Error.ToString()));
        }
        Phase = EColdCheckpointPhase::Settle;
        return true;
    }

    bool Tick()
    {
        if (FPlatformTime::Seconds() >= DeadlineSeconds)
        {
            return FinishColdProbe(20, TEXT("reason=Timeout"));
        }
        if (!Instance.IsValid() && GEngine)
        {
            for (const FWorldContext& Context : GEngine->GetWorldContexts())
            {
                auto* World = Context.World();
                if (World && World->IsGameWorld() && MatchesMap(*World, CampMap))
                {
                    Instance = World->GetGameInstance();
                    break;
                }
            }
        }
        auto* World = Instance.IsValid() ? Instance->GetWorld() : nullptr;
        if (!World || !World->GetFirstPlayerController()) { return true; }
        auto* Session = Instance->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
        auto* ProfileSubsystem = Instance->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
        const auto* Campaign = ProfileSubsystem ? ProfileSubsystem->GetCampaignSave() : nullptr;
        if (!Session || !Campaign || !Campaign->UsesIsolatedCampaignStorage())
        {
            return FinishColdProbe(21, TEXT("reason=IsolatedCampaignRequired"));
        }
        const auto* State = Campaign->GetCommittedCampaignState();
        if (Phase == EColdCheckpointPhase::Camp)
        {
            auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
            if (!Camp || !Camp->GetPawn() || World->GetTimeSeconds() < 0.5) { return true; }
            if (!State) { return true; }
            return TickCamp(*World, *Camp, *Session, *Campaign, *State);
        }
        if (!State) { return FinishColdProbe(21, TEXT("reason=CampaignStateLost")); }
        if (Phase == EColdCheckpointPhase::Acknowledge)
        {
            auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
            if (!Camp || !FindSingleEarlyExit(*State) || Campaign->GetCampaignId() != CampaignId
                || Campaign->GetGeneration() != Generation + 1 || Campaign->GetPendingExpeditionResult()
                || State->PendingExpeditionResultRunId.IsValid() || Camp->GetCurrentPage() != EGirlSaviorCampPage::Walking)
            {
                return FinishColdProbe(26, TEXT("reason=ResultAcknowledgmentFailed"));
            }
            Generation = Campaign->GetGeneration();
            return FinishColdProbe(0, TEXT("checkpoint=0 receipts=1 unread=0 page=Walking"));
        }
        if (Phase == EColdCheckpointPhase::Settle)
        {
            const auto* Pending = Campaign->GetPendingExpeditionResult();
            if (!Pending) { return true; }
            if (Pending != FindSingleEarlyExit(*State) || Campaign->GetCampaignId() != CampaignId
                || Campaign->GetGeneration() <= Generation)
            {
                return FinishColdProbe(25, TEXT("reason=EarlyExitSettlementMismatch"));
            }
            Generation = Campaign->GetGeneration();
            return FinishColdProbe(0, TEXT("checkpoint=0 receipts=1 unread=1 ending=EarlyExit"));
        }
        if (World == CampWorld.Get()) { return true; }
        return TickExpedition(*World, *Session, *Campaign, *State);
    }

};

const FDelegateHandle StartColdCheckpointProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    FString Scenario;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorColdCheckpointProbe="), Scenario)) { return; }
    auto Probe = MakeShared<FColdCheckpointProbe>();
    Probe->Scenario = Scenario;
    if (!Probe->ReadExpectedIdentity())
    {
        Probe->FinishColdProbe(19, TEXT("reason=InvalidProbeArguments"));
        return;
    }
    Probe->DeadlineSeconds = FPlatformTime::Seconds() + 80.0;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
});
}

#endif
