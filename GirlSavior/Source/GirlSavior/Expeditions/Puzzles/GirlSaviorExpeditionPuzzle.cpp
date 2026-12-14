#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/PointLightComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWaveSpatial.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzleDefinition.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleCheckpoint.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzlePropRecipes.h"
#include "ProceduralMeshComponent.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionPuzzle"

AGirlSaviorExpeditionPuzzle::AGirlSaviorExpeditionPuzzle()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("PuzzleAnchor")));
    FloorGuide = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FloorGuide"));
    FloorGuide->SetupAttachment(GetRootComponent());
    FloorGuide->SetCollisionProfileName(TEXT("NoCollision"));
    FloorGuide->SetCanEverAffectNavigation(false);
    FloorGuide->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    FloorGuide->SetStaticMesh(Cube.Object);
}

void AGirlSaviorExpeditionPuzzle::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    if (IsRunawayKey() && !IsValid(PierBlocker))
    {
        PierBlocker = NewObject<UBoxComponent>(this, NAME_None, RF_Transient);
        PierBlocker->SetupAttachment(GetRootComponent());
        PierBlocker->SetRelativeLocation(GirlSavior::RunawayKey::Pier + FVector(0, 0, 47.5));
        PierBlocker->InitBoxExtent(FVector(70, 70, 47.5));
        PierBlocker->SetCollisionProfileName(TEXT("BlockAll"));
        PierBlocker->SetCanEverAffectNavigation(true);
        PierBlocker->RegisterComponent();
    }
    if (IsValid(StatuePoint) && !IsValid(StatueBlocker))
    {
        StatueBlocker = NewObject<UBoxComponent>(this, NAME_None, RF_Transient);
        StatueBlocker->SetupAttachment(GetRootComponent());
        StatueBlocker->SetRelativeLocation(GetActorTransform().InverseTransformPosition(StatuePoint->GetFloorCueLocation())
            + FVector(0., 0., 75.));
        StatueBlocker->InitBoxExtent(FVector(53., 49., 75.));
        StatueBlocker->SetCollisionProfileName(TEXT("BlockAll"));
        StatueBlocker->SetCanEverAffectNavigation(true);
        StatueBlocker->RegisterComponent();
    }
    RefreshFloorGuide();
}

bool AGirlSaviorExpeditionPuzzle::BindPuzzle(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCombatRoom& Room,
    AGirlSaviorCombatDoor& Gate, FText& OutError)
{
    if (!IsValid(Definition))
    {
        OutError = LOCTEXT("MissingDefinition", "У загадки нет описания просьбы.");
        return false;
    }
    if (!Definition->IsValidDefinition(OutError))
    {
        return false;
    }

    auto* Secondary = GetSecondaryPoint();
    const auto IsApproachPoint = [this, &Room](const AActor* Point)
    {
        return IsValid(Point) && Point->GetWorld() == GetWorld() && Room.ContainsPoint(Point->GetActorLocation());
    };
    if (PuzzleId.IsNone() || GateConnectionId.IsNone() || RoomId.IsNone() || RoomId != Room.RoomId
        || Encounter.GetWorld() != GetWorld() || Room.GetWorld() != GetWorld() || Gate.GetWorld() != GetWorld()
        || !IsValid(Room.Volume) || Room.bAllowsReinforcements || Room.Profile || !Room.Entrances.IsEmpty()
        || !IsApproachPoint(RequestPoint) || !IsApproachPoint(Secondary) || !IsApproachPoint(RewardCache))
    {
        OutError = LOCTEXT("InvalidPuzzleRoom", "Точки загадки должны находиться в её комнате без подкреплений.");
        return false;
    }

    constexpr auto PuzzleAction = EGirlSaviorExpeditionInteractionKind::PuzzleAction;
    if (RequestPoint == Secondary || RequestPoint->InteractionKind != PuzzleAction || Secondary->InteractionKind != PuzzleAction
        || RequestPoint->SourceId != Definition->GetPrimarySourceId()
        || Secondary->SourceId != (IsStatueRequest() ? GirlSavior::CapriciousDoor::StatueSourceId : Definition->GetSecondarySourceId())
        || (IsStatueRequest() && (IsRunawayKey() || VasePoint || !IsValid(StatueBlocker) || !StatueBlocker->IsRegistered()
            || Definition->StatueRequest.IsEmptyOrWhitespace() || Definition->StatueHint.IsEmptyOrWhitespace()))
        || RequestPoint->bMarkedVase || Secondary->bMarkedVase != (!IsRunawayKey() && !IsStatueRequest()))
    {
        OutError = LOCTEXT("InvalidPuzzlePoints", "Просьба и отмеченная ваза должны соответствовать описанию загадки.");
        return false;
    }
    if (RewardCache->CacheId.IsNone() || RewardCache->RequiredRoomId != RoomId || RewardCache->bRequiresObjective
        || !IsValid(RewardCache->CacheDefinition)
        || RewardCache->InteractionKind != EGirlSaviorExpeditionInteractionKind::LootCache)
    {
        OutError = LOCTEXT("InvalidPuzzleCache", "Сундук загадки должен быть отдельной наградой в её комнате.");
        return false;
    }

    int32 LinkedGateCount = 0;
    for (const FGirlSaviorRoomLink& Link : Room.Neighbors)
    {
        if (Link.Door == &Gate && IsValid(Link.Room) && Link.Room != &Room && Link.Room->GetWorld() == GetWorld())
        {
            ++LinkedGateCount;
        }
    }
    if (LinkedGateCount != 1 || Gate.IsOpen() || Gate.bStartsOpen || !IsValid(Gate.Bounds)
        || !Gate.Bounds->IsQueryCollisionEnabled() || Gate.Bounds->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block
        || Gate.Bounds->GetCollisionResponseToChannel(GirlSaviorCombatChannels::Occluder) != ECR_Block)
    {
        OutError = LOCTEXT("InvalidPuzzleGate", "Загадке нужна одна закрытая дверь на связке с соседней комнатой.");
        return false;
    }

    StatueArt.Reset();
    if (IsStatueRequest())
    {
        const FTransform LocalToWorld = GetActorTransform();
        const FVector Centre = StatuePoint->GetFloorCueLocation();
        const uint32 Seed = GirlSavior::PuzzleArt::CosmeticSeed(PuzzleId, Centre, 50, Encounter.GetCampRunId());
        if (!StatueArt.Install(*this, LocalToWorld.InverseTransformPosition(Centre),
            LocalToWorld.InverseTransformPosition(RequestPoint->GetFloorCueLocation()), Seed, Lap.Direction))
        {
            StatueArt.Reset();
            OutError = LOCTEXT("StatueSetup", "Не удалось подготовить статую и кольцо следов.");
            return false;
        }
        // The hero's Torch passes behind the head for half the lap. Keep the carved expression legible.
        if (!IsValid(PortraitLight))
        {
            PortraitLight = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
            PortraitLight->SetupAttachment(GetRootComponent());
            PortraitLight->SetMobility(EComponentMobility::Movable);
            PortraitLight->SetIntensityUnits(ELightUnits::Lumens);
            PortraitLight->SetIntensity(90.f);
            PortraitLight->SetAttenuationRadius(205.f);
            PortraitLight->SetLightColor(FLinearColor(1.f, .72f, .46f));
            PortraitLight->SetSourceRadius(28.f);
            PortraitLight->SetSpecularScale(.32f);
            PortraitLight->SetIndirectLightingIntensity(0.f);
            PortraitLight->SetVolumetricScatteringIntensity(0.f);
            PortraitLight->SetCastShadows(false);
            PortraitLight->RegisterComponent();
        }
        PortraitLight->SetRelativeLocation(LocalToWorld.InverseTransformPosition(Centre) + FVector(-94, -66, 207));
    }
    BoundEncounter = &Encounter;
    BoundRoom = &Room;
    BoundGate = &Gate;
    bSolved = false;
    bReadRequest = false;
    bThreatPreview = false;
    NextThreatPreviewSeconds = 0.0;
    const FGuid RunId = Encounter.GetCampRunId();
    if (IsRunawayKey())
    {
        if (!InstallRunawayKey(RunId))
        {
            OutError = LOCTEXT("KeySetup", "Не удалось подготовить решётку и площадку для ключа.");
            return false;
        }
        RewardCache->SetActorHiddenInGame(true);
        OutError = FText::GetEmpty();
        return true;
    }
    Gate.InstallCapriciousDoorFace(GateConnectionId, RunId);
    ResetDoorAttempt();
    bRewardClaimed = false;
    if (IsStatueRequest()) { ProjectRing(); }
    else
    {
        RequestPoint->InstallPuzzleArt(RunId);
        VasePoint->InstallPuzzleArt(RunId);
        RequestPoint->ApplyPuzzleVisual(false);
        VasePoint->ApplyPuzzleVisual(false);
    }
    SetActorTickEnabled(true);
    RewardCache->SetActorHiddenInGame(true);
    RefreshFloorGuide();
    OutError = FText::GetEmpty();
    return true;
}

bool AGirlSaviorExpeditionPuzzle::OwnsPoint(const AGirlSaviorExpeditionInteractionPoint& Point) const
{
    return &Point == RequestPoint.Get() || &Point == GetSecondaryPoint();
}

FText AGirlSaviorExpeditionPuzzle::GetActionPrompt(const AGirlSaviorExpeditionInteractionPoint& Point) const
{
    if (!BoundEncounter.IsValid() || bSolved || !OwnsPoint(Point))
    {
        return FText::GetEmpty();
    }
    if (IsRunawayKey())
    {
        if (&Point == RequestPoint.Get())
        {
            return HasCapturedKey() ? LOCTEXT("InsertKey", "Вставить ключ") : LOCTEXT("ReadLock", "Осмотреть замок");
        }
        return CanCatchKey() ? LOCTEXT("CatchKey", "Поймать ключ") : FText::GetEmpty();
    }
    if (IsStatueRequest() && &Point != RequestPoint.Get()) { return FText::GetEmpty(); }
    return &Point == RequestPoint.Get()
        ? LOCTEXT("ReadRequest", "Прочесть просьбу")
        : LOCTEXT("TipVase", "Опрокинуть вазу");
}

FText AGirlSaviorExpeditionPuzzle::GetRequestAndHint() const
{
    return FText::Format(LOCTEXT("RequestWithHint", "{0}\n{1}"),
        IsStatueRequest() ? Definition->StatueRequest : Definition->RequestText,
        IsStatueRequest() ? Definition->StatueHint : Definition->DirectHint);
}

FText AGirlSaviorExpeditionPuzzle::GetActionStatus(const AGirlSaviorExpeditionInteractionPoint& Point,
    const AGirlSaviorCharacter& Hero) const
{
    if (!CanUsePuzzle(Hero) || !OwnsPoint(Point) || !Point.IsPawnInReach(Hero))
    {
        return FText::GetEmpty();
    }
    if (IsRunawayKey())
    {
        if (bThreatPreview) { return LOCTEXT("KeyThreat", "Сначала разберитесь с врагами"); }
        return &Point == RequestPoint.Get() && !HasCapturedKey() ? GetKeyHint() : FText::GetEmpty();
    }
    if (&Point == RequestPoint.Get())
    {
        if (bThreatPreview) { return LOCTEXT("ThreatAtVase", "Сначала разберитесь с врагами"); }
        return bReadRequest ? GetRequestAndHint() : (IsStatueRequest() ? Definition->StatueRequest : Definition->RequestText);
    }

    constexpr double ThreatPreviewIntervalSeconds = 0.25;
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now >= NextThreatPreviewSeconds)
    {
        bThreatPreview = HasThreatAtPuzzle(*BoundEncounter.Get(), Hero);
        NextThreatPreviewSeconds = Now + ThreatPreviewIntervalSeconds;
    }
    return bThreatPreview ? LOCTEXT("ThreatAtVase", "Сначала разберитесь с врагами") : FText::GetEmpty();
}

bool AGirlSaviorExpeditionPuzzle::CanUsePuzzle(const AGirlSaviorCharacter& Hero) const
{
    const auto* Encounter = BoundEncounter.Get();
    const auto* Room = BoundRoom.Get();
    const auto* Gate = BoundGate.Get();
    return !bSolved && Encounter && Encounter->GetRunState() == EGirlSaviorRunState::Active
        && Encounter->GetHero() == &Hero && Hero.GetDamageReceiver()->IsAlive()
        && Room && IsValid(Room->Volume) && Room->ContainsPoint(Hero.GetActorLocation())
        && Gate && IsValid(Gate->Bounds) && !Gate->IsOpen() && Gate->Bounds->IsQueryCollisionEnabled()
        && Gate->Bounds->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block
        && Gate->Bounds->GetCollisionResponseToChannel(GirlSaviorCombatChannels::Occluder) == ECR_Block
        && IsValid(Definition) && IsValid(RequestPoint) && IsValid(GetSecondaryPoint()) && IsValid(RewardCache);
}

bool AGirlSaviorExpeditionPuzzle::HasThreatAtPuzzle(const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorCharacter& Hero)
{
    const auto Doors = Encounter.GetRouteDoors();
    const FVector HeroCenter = Hero.GetActorLocation();
    constexpr float NavProjectionToleranceCm = 30.f;
    TArray<FVector> Path;
    double PathLengthCm = 0.0;
    for (const auto* Enemy : Encounter.GetLivingEnemies())
    {
        if (!IsValid(Enemy) || !IsValid(Enemy->Definition) || !Enemy->GetDamageReceiver()->IsAlive()
            || !Encounter.CanEnemyEngage(*Enemy))
        {
            continue;
        }

        const FVector EnemyCenter = Enemy->GetActorLocation();
        const auto* EnemyCapsule = Enemy->GetCapsuleComponent();
        const auto* HeroCapsule = Hero.GetCapsuleComponent();
        const float HalfHeight = EnemyCapsule->GetScaledCapsuleHalfHeight();
        const float HeroHalfHeight = HeroCapsule->GetScaledCapsuleHalfHeight();
        const auto* Attack = Enemy->GetAttackComponent();
        if (Enemy->Definition->Role == EGirlSaviorEnemyRole::Pursuer)
        {
            // Pursuers use melee reach. Their controller only queries ranged geometry for heavy roles.
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(PuzzleMeleeThreat), false, Enemy);
            if (Attack->ShouldHoldPosition(Hero) && FMath::Abs(HeroCenter.Z - EnemyCenter.Z) <= HalfHeight + HeroHalfHeight
                && GirlSaviorWaveSpatial::IsSegmentOpen(Encounter, Doors, EnemyCenter, HeroCenter, 0.f)
                && !Encounter.GetWorld()->LineTraceTestByChannel(EnemyCenter, HeroCenter, GirlSaviorCombatChannels::Occluder, Query))
            {
                return true;
            }
        }
        else if (Attack->CanThreatenFrom(EnemyCenter, Hero))
        {
            return true;
        }
        if (GirlSaviorWaveSpatial::FindApproachPath(Encounter, Doors, *Enemy, EnemyCenter, HeroCenter,
            NavProjectionToleranceCm, Path, PathLengthCm))
        {
            const float Radius = EnemyCapsule->GetScaledCapsuleRadius();
            const FVector TargetCenter = HeroCenter + FVector(0, 0, HalfHeight - HeroHalfHeight);
            if (GirlSaviorWaveSpatial::IsSegmentOpen(Encounter, Doors, Path.Last(), TargetCenter, Radius, HalfHeight))
            {
                return true;
            }
        }
    }
    return false;
}

bool AGirlSaviorExpeditionPuzzle::TryUsePuzzleAction(FName SourceId, AGirlSaviorCharacter& Hero,
    UGirlSaviorExpeditionLootComponent& Loot, FText& OutStatus)
{
    if (!CanUsePuzzle(Hero) || &Loot != &BoundEncounter->GetExpeditionLoot())
    {
        OutStatus = LOCTEXT("Unavailable", "Загадка сейчас недоступна.");
        return false;
    }
    const AGirlSaviorPuzzleInteractionPoint* Point = nullptr;
    if (SourceId == Definition->GetPrimarySourceId() && SourceId == RequestPoint->SourceId)
    {
        Point = RequestPoint;
    }
    else if (!IsStatueRequest() && SourceId == Definition->GetSecondarySourceId() && SourceId == GetSecondaryPoint()->SourceId)
    {
        Point = GetSecondaryPoint();
    }
    if (!Point || !Point->IsPawnInReach(Hero))
    {
        OutStatus = LOCTEXT("OutOfReach", "Подойдите к нужному предмету.");
        return false;
    }
    if (IsRunawayKey())
    {
        if (HasThreatAtPuzzle(*BoundEncounter.Get(), Hero))
        {
            Chase.ResetUncaught();
            bThreatPreview = true;
            ProjectKeyState();
            OutStatus = LOCTEXT("KeyThreat", "Сначала разберитесь с врагами");
            return false;
        }
        if (Point != RequestPoint.Get() || !HasCapturedKey())
        {
            return TryUseKeyAction(Point == RequestPoint.Get(), OutStatus);
        }
    }
    else if (Point == RequestPoint.Get())
    {
        bReadRequest = true;
        SetReadingBrow(true);
        OutStatus = GetRequestAndHint();
        return true;
    }
    if (!IsRunawayKey() && HasThreatAtPuzzle(*BoundEncounter.Get(), Hero))
    {
        OutStatus = LOCTEXT("ThreatAtVase", "Сначала разберитесь с врагами");
        return false;
    }
    return TryUnlockPassage(Loot, OutStatus);
}

bool AGirlSaviorExpeditionPuzzle::TryUnlockPassage(UGirlSaviorExpeditionLootComponent& Loot, FText& OutStatus)
{
    const int32 FirstPrint = IsStatueRequest() ? Lap.Start : INDEX_NONE;
    if (!Loot.TryUnlockPuzzleCache(RewardCache->CacheId))
    {
        OutStatus = LOCTEXT("CacheUnavailable", "Сундук загадки сейчас недоступен.");
        return false;
    }

    ApplySolvedState(true);
    if (FirstPrint != INDEX_NONE)
    {
        SuccessFirstPrint = FirstPrint;
        SuccessStartedSeconds = GetWorld()->GetTimeSeconds();
        SetActorTickEnabled(StatueArt.UpdateSuccessWave(FirstPrint, 0.));
    }
    if (!IsRunawayKey() && !IsStatueRequest()) { VasePoint->PlayVaseTip(); }
    if (IsValid(Definition->SolveSound))
    {
        UGameplayStatics::PlaySoundAtLocation(this, Definition->SolveSound, BoundGate->GetActorLocation(), 0.65f);
    }
    OutStatus = LOCTEXT("Solved", "Проход открыт. Сбоку появился сундук.");
    OnPuzzleSolved();
    return true;
}

void AGirlSaviorExpeditionPuzzle::ApplySolvedState(bool bNewSolved)
{
    if (bSolved == bNewSolved || !BoundGate.IsValid() || !IsValid(GetSecondaryPoint())
        || !IsValid(RequestPoint) || !IsValid(RewardCache))
    {
        return;
    }
    bSolved = bNewSolved;
    if (IsRunawayKey())
    {
        Chase = {};
        if (bSolved) { Chase.Phase = GirlSavior::RunawayKey::EPhase::Inserted; }
        GateLift = 0.f;
        SetActorTickEnabled(true);
    }
    else
    {
        ResetDoorAttempt();
        SetActorTickEnabled(!bSolved);
    }
    if (!bSolved)
    {
        bReadRequest = false;
        bRewardClaimed = false;
    }
    ProjectSolvedPresentation();
}

bool AGirlSaviorExpeditionPuzzle::TryBuildCheckpointAssignment(FName FamilyId, FName VariantId,
    TConstArrayView<FGirlSaviorMaterialAward> AdmittedAwards, FGirlSaviorExpeditionCheckpointPuzzle& OutPuzzle) const
{
    if (!BoundEncounter.IsValid() || !BoundRoom.IsValid() || !BoundGate.IsValid() || !IsValid(Definition)
        || !IsValid(RequestPoint) || !IsValid(GetSecondaryPoint()) || !IsValid(RewardCache)
        || FamilyId.IsNone() || IsRunawayKey() != (FamilyId == GirlSavior::RunawayKey::FamilyId)
        || VariantId.IsNone() || AdmittedAwards.IsEmpty())
    {
        return false;
    }
    OutPuzzle.RoomId = RoomId;
    OutPuzzle.PuzzleId = PuzzleId;
    OutPuzzle.FamilyId = FamilyId;
    OutPuzzle.VariantId = VariantId;
    OutPuzzle.GateConnectionId = GateConnectionId;
    OutPuzzle.CacheId = RewardCache->CacheId;
    OutPuzzle.Role = EGirlSaviorExpeditionPuzzleRole::Blocking;
    OutPuzzle.Tier = 1;
    OutPuzzle.Definition = FSoftObjectPath(Definition.Get());
    OutPuzzle.InputOrder = {Definition->GetPrimarySourceId(),
        IsStatueRequest() ? GirlSavior::CapriciousDoor::StatueSourceId : Definition->GetSecondarySourceId()};
    OutPuzzle.Awards.Append(AdmittedAwards.GetData(), AdmittedAwards.Num());
    return true;
}

bool AGirlSaviorExpeditionPuzzle::TryCaptureCheckpoint(const FGirlSaviorRunLootSnapshot& Loot, FName FamilyId,
    FName VariantId, TConstArrayView<FGirlSaviorMaterialAward> AdmittedAwards, FGirlSaviorExpeditionCheckpointPuzzle& OutPuzzle) const
{
    OutPuzzle = {};
    FGirlSaviorExpeditionCheckpointPuzzle Puzzle;
    if (!TryBuildCheckpointAssignment(FamilyId, VariantId, AdmittedAwards, Puzzle) || BoundGate->IsOpen() != bSolved)
    {
        return false;
    }
    Puzzle.bSolved = bSolved;
    Puzzle.bRequestRead = bReadRequest;
    if (IsRunawayKey()) { Puzzle.SwitchMask = uint8(HasCapturedKey()); }
    if (!GirlSavior::Puzzles::MatchesCheckpointLoot(Puzzle, Loot))
    {
        return false;
    }
    OutPuzzle = MoveTemp(Puzzle);
    return true;
}

bool AGirlSaviorExpeditionPuzzle::CanRestoreCheckpoint(const FGirlSaviorExpeditionCheckpointPuzzle& SavedPuzzle,
    const FGirlSaviorRunLootSnapshot& SavedLoot, FName FamilyId, FName VariantId,
    TConstArrayView<FGirlSaviorMaterialAward> AdmittedAwards, bool bSavedGateOpen) const
{
    FGirlSaviorExpeditionCheckpointPuzzle Admitted;
    return TryBuildCheckpointAssignment(FamilyId, VariantId, AdmittedAwards, Admitted)
        && GirlSavior::Puzzles::MatchesCheckpointAssignment(SavedPuzzle, Admitted)
        && (IsRunawayKey() ? SavedPuzzle.SwitchMask <= 1 && (!SavedPuzzle.bSolved || SavedPuzzle.SwitchMask == 1)
            : SavedPuzzle.SwitchMask == 0)
        && SavedPuzzle.ErrorCount == 0 && !SavedPuzzle.bHintUnlocked && !SavedPuzzle.bHintRevealed
        && SavedPuzzle.bSolved == bSavedGateOpen && GirlSavior::Puzzles::MatchesCheckpointLoot(SavedPuzzle, SavedLoot);
}

void AGirlSaviorExpeditionPuzzle::ApplyCheckpoint(const FGirlSaviorExpeditionCheckpointPuzzle& SavedPuzzle)
{
    bSolved = SavedPuzzle.bSolved;
    bReadRequest = SavedPuzzle.bRequestRead;
    if (IsRunawayKey())
    {
        using GirlSavior::RunawayKey::EPhase;
        Chase = {};
        Chase.AttemptSeed = BoundEncounter.IsValid() ? GetTypeHash(BoundEncounter->GetCampRunId()) : 0;
        Chase.Phase = bSolved ? EPhase::Inserted : (SavedPuzzle.SwitchMask ? EPhase::Captured : EPhase::Perched);
        GateLift = bSolved ? 1.f : 0.f;
        SetActorTickEnabled(!bSolved);
    }
    else
    {
        ResetDoorAttempt();
        SetActorTickEnabled(!bSolved);
        bRewardClaimed = BoundEncounter->GetExpeditionLoot().IsCacheOpened(RewardCache->CacheId);
    }
    bThreatPreview = false;
    NextThreatPreviewSeconds = 0.0;
    ProjectSolvedPresentation();
}

void AGirlSaviorExpeditionPuzzle::ProjectSolvedPresentation()
{
    if (IsRunawayKey()) { ProjectKeyState(); }
    else if (IsStatueRequest()) { ProjectRing(); }
    else
    {
        VasePoint->ApplyPuzzleVisual(bSolved);
        RequestPoint->ApplyPuzzleVisual(bSolved);
    }
    RewardCache->SetActorHiddenInGame(!bSolved);
    RefreshFloorGuide();
    BoundGate->SetOpen(bSolved);
}

void AGirlSaviorExpeditionPuzzle::RefreshFloorGuide()
{
    FloorGuide->ClearInstances();
    if (IsValid(DoorInlay)) { DoorInlay->SetVisibility(false); }
    if (IsRunawayKey() || !IsValid(RequestPoint) || !IsValid(GetSecondaryPoint()) || bRewardClaimed)
    {
        return;
    }

    const FVector RequestFloor = RequestPoint->GetFloorCueLocation();
    FVector TargetFloor = GetSecondaryPoint()->GetFloorCueLocation();
    TArray<FVector> Path;
    if (bSolved && IsValid(RewardCache) && BoundGate.IsValid())
    {
        const FVector GateFloor(BoundGate->GetActorLocation().X, BoundGate->GetActorLocation().Y, TargetFloor.Z);
        const FVector ToGate = (GateFloor - TargetFloor).GetSafeNormal2D();
        if (IsStatueRequest()) { TargetFloor += ToGate * GirlSavior::CapriciousDoor::RadiusCm; }
        const FVector Turn = GateFloor - ToGate * 125.;
        Path = {TargetFloor, Turn, RewardCache->GetActorLocation()};
    }
    else if (!IsStatueRequest())
    {
        Path = {RequestFloor, TargetFloor};
    }
    if (Path.IsEmpty()) { return; }
    if (BoundEncounter.IsValid())
    {
        using namespace GirlSavior::PuzzleArt;
        if (!IsValid(DoorInlay))
        {
            DoorInlay = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
            DoorInlay->SetupAttachment(GetRootComponent());
            Configure(*DoorInlay);
            DoorInlay->SetCastShadow(false);
            DoorInlay->RegisterComponent();
        }
        TArray<FVector> LocalPath;
        for (const FVector& Point : Path) { LocalPath.Add(GetActorTransform().InverseTransformPosition(Point)); }
        const uint32 Seed = CosmeticSeed(PuzzleId, TargetFloor, 51, BoundEncounter->GetCampRunId());
        if (InstallDoorGuide(*DoorInlay, LocalPath, Seed))
        {
            DoorInlay->SetVisibility(true);
            return;
        }
    }
    for (int32 Index = 1; Index < Path.Num(); ++Index) { AddFloorGuide(Path[Index - 1], Path[Index]); }
}

void AGirlSaviorExpeditionPuzzle::AddFloorGuide(const FVector& Start, const FVector& End)
{
    const FVector Direction = End - Start;
    constexpr double GuideSpacingCm = 55.0;
    const int32 Divisions = FMath::Clamp(FMath::FloorToInt(Direction.Size2D() / GuideSpacingCm), 1, 10);
    const FRotator Rotation = Direction.GetSafeNormal2D().Rotation();
    for (int32 Step = 1; Step < Divisions; ++Step)
    {
        const FVector Center = FMath::Lerp(Start, End, double(Step) / Divisions) + FVector(0, 0, 1.5);
        FloorGuide->AddInstance(FTransform(Rotation, Center, FVector(0.24, 0.09, 0.025)), true);
    }
}

#undef LOCTEXT_NAMESPACE
