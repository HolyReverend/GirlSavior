#include "Expeditions/Puzzles/GirlSaviorMusicalPlates.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/PointLightComponent.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Expeditions/Puzzles/Presentation/MusicalPuzzleArt.h"
#include "Expeditions/Puzzles/Presentation/ThreeChestsArt.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDisplay.h"
#include "Expeditions/Puzzles/MusicalPlateTiming.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleCheckpoint.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "GirlSaviorMusicalPlates"

namespace
{
const FName ShowSourceId(TEXT("MusicalPlates.Show"));
const FName HintSourceId(TEXT("MusicalPlates.Hint"));
constexpr double ThreatCheckIntervalSeconds = 0.25;
constexpr float RewardSlideDurationSeconds = 0.85f;
constexpr double RewardSlideDistanceCm = 95.;
}

void FGirlSaviorMusicalPlatesAttempt::StartShow(const UGirlSaviorMusicalPlatesDefinition& Definition, double GameSeconds)
{
    if (Phase == EGirlSaviorMusicalPlatesPhase::Recovering || Phase == EGirlSaviorMusicalPlatesPhase::Solved) { return; }
    ResetAttempt();
    Phase = EGirlSaviorMusicalPlatesPhase::Showing;
    ShowIndex = 0;
    bShowingSignal = true;
    ShowSegmentEndSeconds = GameSeconds + Definition.SignalSeconds;
}

bool FGirlSaviorMusicalPlatesAttempt::AdvanceShow(const UGirlSaviorMusicalPlatesDefinition& Definition, double GameSeconds)
{
    if (Phase != EGirlSaviorMusicalPlatesPhase::Showing || GameSeconds < ShowSegmentEndSeconds)
    {
        return false;
    }

    // Keep each cue visible for its full segment after a long frame or pause.
    if (!bShowingSignal)
    {
        ++ShowIndex;
        bShowingSignal = true;
        ShowSegmentEndSeconds = GameSeconds + Definition.SignalSeconds;
    }
    else
    {
        bShowingSignal = false;
        if (ShowIndex == Definition.Sequence.Num() - 1)
        {
            Phase = EGirlSaviorMusicalPlatesPhase::AcceptingInput;
            ShowIndex = INDEX_NONE;
            ShowSegmentEndSeconds = 0.0;
        }
        else
        {
            const bool bAtPhraseBreak = ShowIndex + 1 == Definition.FirstPhraseLength;
            ShowSegmentEndSeconds = GameSeconds + (bAtPhraseBreak ? Definition.BetweenPhrasesSeconds : Definition.BetweenSignalsSeconds);
        }
    }
    return true;
}

bool FGirlSaviorMusicalPlatesAttempt::SampleGroundedEntry(TOptional<EGirlSaviorMusicalPlateSymbol> OccupiedPlate, bool bGrounded)
{
    const bool bEnteredFromBypass = bWasOnGroundedBypass && bGrounded && OccupiedPlate.IsSet();
    bWasOnGroundedBypass = bGrounded && !OccupiedPlate.IsSet();
    return Phase == EGirlSaviorMusicalPlatesPhase::AcceptingInput && bEnteredFromBypass;
}

EGirlSaviorMusicalPlatesStep FGirlSaviorMusicalPlatesAttempt::EnterPlate(
    const UGirlSaviorMusicalPlatesDefinition& Definition, EGirlSaviorMusicalPlateSymbol Symbol, double GameSeconds)
{
    if (Phase != EGirlSaviorMusicalPlatesPhase::AcceptingInput || !Definition.Sequence.IsValidIndex(EnteredCount))
    {
        return EGirlSaviorMusicalPlatesStep::Ignored;
    }
    if (Definition.Sequence[EnteredCount] != Symbol)
    {
        ErrorStep = EnteredCount;
        Phase = EGirlSaviorMusicalPlatesPhase::Recovering;
        RecoveryEndSeconds = GameSeconds + GirlSavior::MusicalPlates::RecoverySeconds;
        EnteredCount = 0;
        if (ErrorCount < MAX_int32)
        {
            ++ErrorCount;
        }
        return EGirlSaviorMusicalPlatesStep::Wrong;
    }

    ++EnteredCount;
    return EnteredCount == Definition.Sequence.Num() ? EGirlSaviorMusicalPlatesStep::Complete : EGirlSaviorMusicalPlatesStep::Correct;
}

bool FGirlSaviorMusicalPlatesAttempt::FinishRecoveryIfDue(double GameSeconds)
{
    if (Phase != EGirlSaviorMusicalPlatesPhase::Recovering || GameSeconds < RecoveryEndSeconds)
    {
        return false;
    }
    // Preserve the last feet sample. Standing across the deadline is never another step.
    Phase = EGirlSaviorMusicalPlatesPhase::AcceptingInput;
    RecoveryEndSeconds = 0.;
    ErrorStep = INDEX_NONE;
    return true;
}

bool FGirlSaviorMusicalPlatesAttempt::TryRevealHint()
{
    if (Phase == EGirlSaviorMusicalPlatesPhase::Solved || Phase == EGirlSaviorMusicalPlatesPhase::Recovering
        || bHintRevealed || !IsHintAvailable())
    {
        return false;
    }
    bHintRevealed = true;
    return true;
}

void FGirlSaviorMusicalPlatesAttempt::ResetAttempt()
{
    Phase = EGirlSaviorMusicalPlatesPhase::AwaitShow;
    RecoveryEndSeconds = 0.;
    ShowSegmentEndSeconds = 0.0;
    ShowIndex = INDEX_NONE;
    EnteredCount = 0;
    ErrorStep = INDEX_NONE;
    bShowingSignal = false;
    bWasOnGroundedBypass = false;
}

void FGirlSaviorMusicalPlatesAttempt::ApplySolvedState(bool bSolved)
{
    ResetAttempt();
    if (bSolved)
    {
        Phase = EGirlSaviorMusicalPlatesPhase::Solved;
    }
}

void FGirlSaviorMusicalPlatesAttempt::RestoreCheckpointProgress(int32 SavedErrorCount, bool bSavedHintRevealed, bool bSolved)
{
    ErrorCount = SavedErrorCount;
    bHintRevealed = bSavedHintRevealed;
    ApplySolvedState(bSolved);
}

AGirlSaviorMusicalPlates::AGirlSaviorMusicalPlates()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("PuzzleAnchor")));
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;

    RewardGuide = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("RewardGuide"));
    RewardGuide->SetupAttachment(GetRootComponent());
    RewardGuide->SetCollisionProfileName(TEXT("NoCollision"));
    RewardGuide->SetCanEverAffectNavigation(false);
    RewardGuide->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    RewardGuide->SetStaticMesh(Cube.Object);
    RewardGuide->SetMaterial(0, GirlSavior::PuzzleArt::MusicalCueMaterial());

    RewardNiche = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RewardNiche"));
    RewardNiche->SetupAttachment(GetRootComponent());
    GirlSavior::PuzzleArt::Configure(*RewardNiche);
    RewardLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("RewardLight"));
    RewardLight->SetupAttachment(RewardNiche);
    RewardLight->SetRelativeLocation(FVector(40, 0, 130));
    ChoirLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ChoirLight"));
    ChoirLight->SetupAttachment(GetRootComponent());
    SecondChoirLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("SecondChoirLight"));
    SecondChoirLight->SetupAttachment(GetRootComponent());
    for (UPointLightComponent* Light : {RewardLight.Get(), ChoirLight.Get(), SecondChoirLight.Get()})
    {
        Light->SetIntensityUnits(ELightUnits::Lumens);
        Light->SetLightColor(FLinearColor(1.f, .68f, .35f));
        Light->SetSourceRadius(32.f);
        Light->SetCastShadows(false);
        Light->SetSpecularScale(0.f);
        Light->SetIndirectLightingIntensity(0.f);
        Light->SetVolumetricScatteringIntensity(0.f);
        Light->SetVisibility(false);
    }
    RewardLight->SetAttenuationRadius(255.f);
    RewardLight->SetIntensity(125.f);
    for (UPointLightComponent* Light : {ChoirLight.Get(), SecondChoirLight.Get()})
    {
        Light->SetAttenuationRadius(198.f);
        Light->SetIntensity(49.f);
    }
}

bool AGirlSaviorMusicalPlates::BindPuzzle(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCombatRoom& Room,
    const UGirlSaviorMusicalPlatesDefinition& Definition, FText& OutError)
{
    if (!Definition.IsValidDefinition(OutError))
    {
        return false;
    }

    const auto IsInPuzzleRoom = [this, &Room](const AActor* Actor)
    {
        return IsValid(Actor) && Actor->GetWorld() == GetWorld() && Room.ContainsPoint(Actor->GetActorLocation());
    };
    if (PuzzleId.IsNone() || RoomId.IsNone() || Room.RoomId != RoomId
        || Encounter.GetWorld() != GetWorld() || Room.GetWorld() != GetWorld()
        || !IsValid(Room.Volume) || Room.bAllowsReinforcements || Room.Profile || !Room.Entrances.IsEmpty()
        || !IsInPuzzleRoom(ShowPoint) || !IsInPuzzleRoom(HintPoint) || !IsInPuzzleRoom(RewardCache) || !IsInPuzzleRoom(Display))
    {
        OutError = LOCTEXT("BadRoomBinding", "Резонатор, подсказка, табло и сундук должны находиться в комнате загадки без подкреплений.");
        return false;
    }
    constexpr auto PuzzleAction = EGirlSaviorExpeditionInteractionKind::PuzzleAction;
    if (ShowPoint == HintPoint || ShowPoint->InteractionKind != PuzzleAction || HintPoint->InteractionKind != PuzzleAction
        || ShowPoint->SourceId != ShowSourceId || HintPoint->SourceId != HintSourceId)
    {
        OutError = LOCTEXT("BadPointBinding", "У резонатора и подсказки музыкальных плит должны быть разные действия.");
        return false;
    }
    if (RewardCache->CacheId.IsNone() || RewardCache->RequiredRoomId != RoomId || RewardCache->bRequiresObjective
        || !IsValid(RewardCache->CacheDefinition)
        || RewardCache->InteractionKind != EGirlSaviorExpeditionInteractionKind::LootCache)
    {
        OutError = LOCTEXT("BadCacheBinding", "Сундук музыкальных плит должен быть отдельной наградой в её комнате.");
        return false;
    }
    if (Plates.Num() != UGirlSaviorMusicalPlatesDefinition::SymbolCount)
    {
        OutError = LOCTEXT("MissingPlates", "В комнате музыкальных плит нужно поставить четыре плиты.");
        return false;
    }
    TSet<EGirlSaviorMusicalPlateSymbol> Symbols;
    for (int32 Index = 0; Index < Plates.Num(); ++Index)
    {
        const auto* Plate = Plates[Index].Get();
        if (!IsInPuzzleRoom(Plate) || !UGirlSaviorMusicalPlatesDefinition::IsKnownSymbol(Plate->Symbol) || Symbols.Contains(Plate->Symbol))
        {
            OutError = LOCTEXT("BadPlateBinding", "У каждой плиты в комнате должен быть свой известный знак.");
            return false;
        }
        for (int32 Previous = 0; Previous < Index; ++Previous)
        {
            if (Plate->HasOverlappingFootprint(*Plates[Previous]))
            {
                OutError = LOCTEXT("OverlappingPlates", "Плиты должны стоять отдельно друг от друга.");
                return false;
            }
        }
        Symbols.Add(Plate->Symbol);
    }

    const FTransform& Organ = Display->GetActorTransform();
    const FVector ShowLocation = Organ.TransformPosition(FVector(0, 88, 90));
    const FVector HintLocation = Organ.TransformPosition(
        AGirlSaviorMusicalPlatesDisplay::HintOrnamentLocalCm(Definition.Sequence.Num()) + FVector(0, 0, 90));
    if (!Room.ContainsPoint(ShowLocation) || !Room.ContainsPoint(HintLocation)
        || !IsValid(ShowPoint->InteractionVolume) || !IsValid(HintPoint->InteractionVolume)
        || !IsValid(GirlSavior::PuzzleArt::MusicalCueMaterial()) || !IsValid(GirlSavior::PuzzleArt::MusicalSurfaceMaterial()))
    {
        OutError = LOCTEXT("BadOrganBinding", "Не удалось подготовить клавиатуру музыкальных плит.");
        return false;
    }
    const FTransform OldShowTransform = ShowPoint->GetActorTransform();
    if (!ShowPoint->SetActorLocationAndRotation(ShowLocation, Organ.GetRotation())
        || !HintPoint->SetActorLocationAndRotation(HintLocation, Organ.GetRotation()))
    {
        ShowPoint->SetActorTransform(OldShowTransform);
        OutError = LOCTEXT("BadHintAnchor", "Не удалось привязать действия к резонатору.");
        return false;
    }
    const double HalfKeyboardWidth = Definition.Sequence.Num() * GirlSavior::PuzzleArt::MusicalSlotPitchCm * .5;
    ShowPoint->InteractionVolume->SetBoxExtent(FVector(HalfKeyboardWidth, 85., 100.));
    HintPoint->InteractionVolume->SetBoxExtent(FVector(38., 42., 100.));

    ReleaseDemonstrationCamera();
    StopShowSound();
    AcceptedNoteEndSeconds = 0.;
    AttemptHero.Reset();
    SetActorTickEnabled(false);
    BoundEncounter = &Encounter;
    BoundRoom = &Room;
    BoundDefinition = &Definition;
    Attempt = {};
    NextThreatCheckSeconds = 0.0;
    bThreatAtPuzzle = false;
    bCacheUnavailable = false;
    if (bSlidingReward) { SetRewardSlideProgress(1.f); }
    RewardHome = RewardCache->GetActorLocation();
    bRewardClaimed = false;
    InstallRewardNiche();
    RewardCache->SetActorHiddenInGame(true);
    RewardLight->SetVisibility(false);
    // Centre a short-range fill on each bank. One light between two banks misses the outer singers.
    const bool bSplit = Definition.FirstPhraseLength < Definition.Sequence.Num();
    const double BankOffset = bSplit ? .5 * (Definition.FirstPhraseLength * GirlSavior::PuzzleArt::MusicalSlotPitchCm
        + GirlSavior::PuzzleArt::MusicalPhraseGapCm) : 0.;
    ChoirLight->SetWorldLocation(Organ.TransformPosition(FVector(-BankOffset, 40, 133)));
    ChoirLight->SetVisibility(true);
    SecondChoirLight->SetWorldLocation(Organ.TransformPosition(FVector(BankOffset, 40, 133)));
    SecondChoirLight->SetVisibility(bSplit);
    ShowPoint->SetPickupCollected(true);
    HintPoint->SetPickupCollected(true);
    Display->SetCosmeticRunId(Encounter.GetCampRunId());
    Display->ResetErrorReaction();
    for (AGirlSaviorMusicalPlate* Plate : Plates)
    {
        Plate->ConfigurePlateArt(Definition.Tier, Encounter.GetCampRunId());
    }
    RefreshPresentation(true);
    RefreshRewardGuide();
    OutError = FText::GetEmpty();
    return true;
}

bool AGirlSaviorMusicalPlates::OwnsPoint(const AGirlSaviorExpeditionInteractionPoint& Point) const
{
    return &Point == ShowPoint.Get() || &Point == HintPoint.Get();
}

FText AGirlSaviorMusicalPlates::GetActionPrompt(const AGirlSaviorExpeditionInteractionPoint& Point) const
{
    if (!BoundEncounter.IsValid() || IsSolved() || Attempt.GetPhase() == EGirlSaviorMusicalPlatesPhase::Recovering)
    {
        return FText::GetEmpty();
    }
    if (&Point == ShowPoint.Get() && Attempt.GetPhase() != EGirlSaviorMusicalPlatesPhase::Showing)
    {
        return LOCTEXT("ShowPrompt", "Показать порядок");
    }
    if (&Point == HintPoint.Get() && Attempt.IsHintAvailable() && !Attempt.IsHintRevealed())
    {
        return LOCTEXT("HintPrompt", "Показать подсказку");
    }
    return FText::GetEmpty();
}

FText AGirlSaviorMusicalPlates::GetActionStatus(const AGirlSaviorExpeditionInteractionPoint& Point,
    const AGirlSaviorCharacter& Hero) const
{
    return OwnsPoint(Point) && Point.IsPawnInReach(Hero) ? GetRoomStatus(Hero) : FText::GetEmpty();
}

FText AGirlSaviorMusicalPlates::GetRoomStatus(const AGirlSaviorCharacter& Hero) const
{
    if (!IsActiveHeroInRoom(Hero) || !HasBoundPresentation())
    {
        return FText::GetEmpty();
    }
    if (IsSolved())
    {
        return BoundEncounter->GetExpeditionLoot().IsCacheOpened(RewardCache->CacheId)
            ? LOCTEXT("RewardClaimed", "Мелодия сыграна. Сундук открыт.")
            : LOCTEXT("RewardReady", "Мелодия сыграна. В нише появился сундук.");
    }
    if (CheckThreat(Hero, false))
    {
        return LOCTEXT("Threat", "Сначала разберитесь с врагами");
    }
    if (bCacheUnavailable)
    {
        return LOCTEXT("CacheUnavailable", "Сундук загадки сейчас недоступен.");
    }

    const FText TotalSteps = FText::AsNumber(BoundDefinition->Sequence.Num());
    switch (Attempt.GetPhase())
    {
    case EGirlSaviorMusicalPlatesPhase::Showing:
        return LOCTEXT("Showing", "Запомните порядок плит.");
    case EGirlSaviorMusicalPlatesPhase::Recovering:
        return LOCTEXT("Recovering", "Промах. Дождитесь, пока плиты затихнут.");
    case EGirlSaviorMusicalPlatesPhase::AcceptingInput:
        if (Attempt.IsHintAvailable() && !Attempt.IsHintRevealed() && Attempt.GetEnteredCount() == 0)
        {
            return LOCTEXT("HintAtOrgan", "Повторите порядок. Подсказка у инструмента.");
        }
        return FText::Format(LOCTEXT("InputProgress", "Повторите порядок. {0} из {1}"),
            FText::AsNumber(Attempt.GetEnteredCount()), TotalSteps);
    default:
        return ShowPoint->IsPawnInReach(Hero)
            ? LOCTEXT("ReadyAtOrgan", "Запомните порядок плит.")
            : LOCTEXT("AwaitShow", "Подойдите к инструменту и запомните порядок плит.");
    }
}

bool AGirlSaviorMusicalPlates::TryUsePuzzleAction(FName SourceId, AGirlSaviorCharacter& Hero,
    UGirlSaviorExpeditionLootComponent& Loot, FText& OutStatus)
{
    if (IsSolved() || !IsActiveHeroInRoom(Hero) || !HasBoundPresentation() || &Loot != &BoundEncounter->GetExpeditionLoot())
    {
        OutStatus = LOCTEXT("Unavailable", "Загадка сейчас недоступна.");
        return false;
    }
    const AGirlSaviorExpeditionInteractionPoint* Point = nullptr;
    if (SourceId == ShowSourceId && ShowPoint->SourceId == SourceId)
    {
        Point = ShowPoint;
    }
    else if (SourceId == HintSourceId && HintPoint->SourceId == SourceId)
    {
        Point = HintPoint;
    }
    if (!Point || !Point->IsPawnInReach(Hero))
    {
        OutStatus = LOCTEXT("OutOfReach", "Подойдите к нужному предмету.");
        return false;
    }
    if (CheckThreat(Hero, true))
    {
        CancelAttempt();
        OutStatus = LOCTEXT("Threat", "Сначала разберитесь с врагами");
        return false;
    }
    if (Attempt.GetPhase() == EGirlSaviorMusicalPlatesPhase::Recovering)
    {
        OutStatus = GetRoomStatus(Hero);
        return false;
    }
    if (Point == HintPoint.Get())
    {
        if (!Attempt.TryRevealHint())
        {
            OutStatus = LOCTEXT("HintLocked", "Подсказка открывается после двух промахов.");
            return false;
        }
        RefreshPresentation();
        OutStatus = Attempt.GetPhase() == EGirlSaviorMusicalPlatesPhase::AcceptingInput
            ? LOCTEXT("HintPinned", "Подсказка закреплена на табло.")
            : LOCTEXT("HintReady", "Подсказка появится на табло, когда начнётся ввод.");
        return true;
    }

    if (Attempt.GetPhase() == EGirlSaviorMusicalPlatesPhase::Showing)
    {
        OutStatus = LOCTEXT("Showing", "Запомните порядок плит.");
        return false;
    }

    bCacheUnavailable = false;
    AcceptedNoteEndSeconds = 0.;
    AttemptHero = &Hero;
    Display->ResetErrorReaction();
    Attempt.StartShow(*BoundDefinition, GetWorld()->GetTimeSeconds());
    if (const auto* Controller = Cast<APlayerController>(Hero.GetController()))
    {
        if (auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager))
        {
            FVector Centre = FVector::ZeroVector;
            for (const auto& Plate : Plates) { Centre += Plate->GetActorLocation(); }
            Camera->BeginPuzzleDemonstration(*this, Hero, Centre / Plates.Num());
            DemonstrationCamera = Camera;
        }
    }
    SetActorTickEnabled(true);
    RefreshPresentation();
    UpdateShowSound();
    OutStatus = LOCTEXT("Showing", "Запомните порядок плит.");
    return true;
}

void AGirlSaviorMusicalPlates::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const double Now = GetWorld()->GetTimeSeconds();
    UpdateAcceptedNote(Now);
    if (bSlidingReward)
    {
        RewardSlideSeconds += DeltaSeconds;
        SetRewardSlideProgress(FMath::Min(1.f, RewardSlideSeconds / RewardSlideDurationSeconds));
        return;
    }
    if (IsSolved())
    {
        SetActorTickEnabled(AcceptedNoteEndSeconds > 0.);
        return;
    }
    AGirlSaviorCharacter* Hero = AttemptHero.Get();
    if (!Hero || !IsActiveHeroInRoom(*Hero) || !HasBoundPresentation() || CheckThreat(*Hero, false))
    {
        CancelAttempt();
        return;
    }

    if (Attempt.FinishRecoveryIfDue(Now))
    {
        RefreshPresentation();
    }
    AGirlSaviorMusicalPlate* Plate = FindOccupiedPlate(*Hero);
    TOptional<EGirlSaviorMusicalPlateSymbol> OccupiedSymbol;
    if (Plate)
    {
        OccupiedSymbol = Plate->Symbol;
    }
    // Sample before advancing the show so a footstep on its last frame is still a show-time entry.
    if (Attempt.SampleGroundedEntry(OccupiedSymbol, Hero->GetCharacterMovement()->IsMovingOnGround()))
    {
        if (CheckThreat(*Hero, true))
        {
            CancelAttempt();
            return;
        }
        ProcessPlateEntry(*Plate, BoundEncounter->GetExpeditionLoot());
    }
    else if (Attempt.AdvanceShow(*BoundDefinition, Now))
    {
        if (Attempt.GetPhase() != EGirlSaviorMusicalPlatesPhase::Showing) { ReleaseDemonstrationCamera(); }
        RefreshPresentation();
        UpdateShowSound();
    }
}

void AGirlSaviorMusicalPlates::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ReleaseDemonstrationCamera();
    StopShowSound();
    if (bSlidingReward) { SetRewardSlideProgress(1.f); }
    if (IsValid(Display)) { Display->ResetErrorReaction(); }
    if (EndPlayReason == EEndPlayReason::Destroyed && IsValid(BoundDefinition))
    {
        // A placed fixture may keep its separately owned plates when only the controller is removed.
        Attempt = {};
        AcceptedNoteEndSeconds = 0.;
        RefreshPresentation(true);
    }
    Super::EndPlay(EndPlayReason);
}

bool AGirlSaviorMusicalPlates::IsActiveHeroInRoom(const AGirlSaviorCharacter& Hero) const
{
    const AGirlSaviorCombatEncounter* Encounter = BoundEncounter.Get();
    const AGirlSaviorCombatRoom* Room = BoundRoom.Get();
    return Encounter && Encounter->GetRunState() == EGirlSaviorRunState::Active
        && Encounter->GetHero() == &Hero && Hero.GetDamageReceiver()->IsAlive()
        && Room && IsValid(Room->Volume) && Room->ContainsPoint(Hero.GetActorLocation());
}

bool AGirlSaviorMusicalPlates::HasBoundPresentation() const
{
    return IsValid(BoundDefinition) && IsValid(ShowPoint) && IsValid(HintPoint) && IsValid(Display) && IsValid(RewardCache)
        && Plates.Num() == UGirlSaviorMusicalPlatesDefinition::SymbolCount
        && !Plates.ContainsByPredicate([](const TObjectPtr<AGirlSaviorMusicalPlate>& Plate) { return !IsValid(Plate); });
}

bool AGirlSaviorMusicalPlates::CheckThreat(const AGirlSaviorCharacter& Hero, bool bForceRefresh) const
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (bForceRefresh || Now >= NextThreatCheckSeconds)
    {
        bThreatAtPuzzle = AGirlSaviorExpeditionPuzzle::HasThreatAtPuzzle(*BoundEncounter, Hero);
        NextThreatCheckSeconds = Now + ThreatCheckIntervalSeconds;
    }
    return bThreatAtPuzzle;
}

AGirlSaviorMusicalPlate* AGirlSaviorMusicalPlates::FindOccupiedPlate(const AGirlSaviorCharacter& Hero) const
{
    for (AGirlSaviorMusicalPlate* Plate : Plates)
    {
        if (Plate->ContainsHeroAtFloor(Hero))
        {
            return Plate;
        }
    }
    return nullptr;
}

AGirlSaviorMusicalPlate* AGirlSaviorMusicalPlates::FindPlate(EGirlSaviorMusicalPlateSymbol Symbol) const
{
    for (AGirlSaviorMusicalPlate* Plate : Plates)
    {
        if (IsValid(Plate) && Plate->Symbol == Symbol)
        {
            return Plate;
        }
    }
    return nullptr;
}

void AGirlSaviorMusicalPlates::ProcessPlateEntry(AGirlSaviorMusicalPlate& Plate, UGirlSaviorExpeditionLootComponent& Loot)
{
    const double Now = GetWorld()->GetTimeSeconds();
    const EGirlSaviorMusicalPlatesStep Step = Attempt.EnterPlate(*BoundDefinition, Plate.Symbol, Now);
    switch (Step)
    {
    case EGirlSaviorMusicalPlatesStep::Complete:
        if (!Loot.TryUnlockPuzzleCache(RewardCache->CacheId))
        {
            bCacheUnavailable = true;
            CancelAttempt();
            return;
        }
        Attempt.ApplySolvedState(true);
        ProjectSolvedPresentation(true);
        StartRewardSlide();
        UGameplayStatics::PlaySoundAtLocation(this, BoundDefinition->GetNoteSound(Plate.Symbol), Plate.GetActorLocation());
        UGameplayStatics::PlaySoundAtLocation(this, BoundDefinition->SolveSound, RewardCache->GetActorLocation());
        OnPuzzleSolved();
        break;
    case EGirlSaviorMusicalPlatesStep::Correct:
        AcceptedNoteEndSeconds = Now + BoundDefinition->SignalSeconds;
        RefreshPresentation();
        UGameplayStatics::PlaySoundAtLocation(this, BoundDefinition->GetNoteSound(Plate.Symbol), Plate.GetActorLocation());
        break;
    case EGirlSaviorMusicalPlatesStep::Wrong:
        AcceptedNoteEndSeconds = 0.;
        RefreshPresentation();
        if (Attempt.GetErrorCount() == 1)
        {
            UGameplayStatics::PlaySoundAtLocation(this, BoundDefinition->FirstErrorSound, Display->GetActorLocation());
            Display->PlayFirstErrorReaction();
            OnFirstWrongPlate();
        }
        else
        {
            UGameplayStatics::PlaySoundAtLocation(this, BoundDefinition->ErrorSound, Plate.GetActorLocation());
        }
        break;
    default:
        break;
    }
}

void AGirlSaviorMusicalPlates::ApplySolvedState(bool bSolved)
{
    if (!BoundEncounter.IsValid() || !HasBoundPresentation())
    {
        return;
    }
    Attempt.ApplySolvedState(bSolved);
    ProjectSolvedPresentation();
}

bool AGirlSaviorMusicalPlates::TryBuildCheckpointAssignment(FName FamilyId, FName VariantId,
    TConstArrayView<FGirlSaviorMaterialAward> AdmittedAwards, FGirlSaviorExpeditionCheckpointPuzzle& OutPuzzle) const
{
    if (!BoundEncounter.IsValid() || !BoundRoom.IsValid() || !HasBoundPresentation()
        || FamilyId.IsNone() || VariantId.IsNone() || AdmittedAwards.IsEmpty())
    {
        return false;
    }
    OutPuzzle.RoomId = RoomId;
    OutPuzzle.PuzzleId = PuzzleId;
    OutPuzzle.FamilyId = FamilyId;
    OutPuzzle.VariantId = VariantId;
    OutPuzzle.CacheId = RewardCache->CacheId;
    OutPuzzle.Role = EGirlSaviorExpeditionPuzzleRole::Side;
    OutPuzzle.Tier = BoundDefinition->Tier;
    OutPuzzle.Definition = FSoftObjectPath(BoundDefinition.Get());
    for (const auto Symbol : BoundDefinition->Sequence)
    {
        OutPuzzle.InputOrder.Add(FName(*StaticEnum<EGirlSaviorMusicalPlateSymbol>()->GetNameStringByValue(int64(Symbol))));
    }
    OutPuzzle.Awards.Append(AdmittedAwards.GetData(), AdmittedAwards.Num());
    return true;
}

bool AGirlSaviorMusicalPlates::TryCaptureCheckpoint(const FGirlSaviorRunLootSnapshot& Loot, FName FamilyId,
    FName VariantId, TConstArrayView<FGirlSaviorMaterialAward> AdmittedAwards, FGirlSaviorExpeditionCheckpointPuzzle& OutPuzzle) const
{
    OutPuzzle = {};
    FGirlSaviorExpeditionCheckpointPuzzle Puzzle;
    if (!TryBuildCheckpointAssignment(FamilyId, VariantId, AdmittedAwards, Puzzle))
    {
        return false;
    }
    Puzzle.bSolved = IsSolved();
    Puzzle.ErrorCount = Attempt.GetErrorCount();
    Puzzle.bHintUnlocked = Attempt.IsHintAvailable();
    Puzzle.bHintRevealed = Attempt.IsHintRevealed();
    if (!GirlSavior::Puzzles::MatchesCheckpointLoot(Puzzle, Loot))
    {
        return false;
    }
    OutPuzzle = MoveTemp(Puzzle);
    return true;
}

bool AGirlSaviorMusicalPlates::CanRestoreCheckpoint(const FGirlSaviorExpeditionCheckpointPuzzle& SavedPuzzle,
    const FGirlSaviorRunLootSnapshot& SavedLoot, FName FamilyId, FName VariantId,
    TConstArrayView<FGirlSaviorMaterialAward> AdmittedAwards, bool bSavedGateOpen) const
{
    FGirlSaviorExpeditionCheckpointPuzzle Admitted;
    return TryBuildCheckpointAssignment(FamilyId, VariantId, AdmittedAwards, Admitted)
        && GirlSavior::Puzzles::MatchesCheckpointAssignment(SavedPuzzle, Admitted)
        && !bSavedGateOpen && !SavedPuzzle.bRequestRead && SavedPuzzle.ErrorCount >= 0
        && SavedPuzzle.bHintUnlocked == (SavedPuzzle.ErrorCount >= FGirlSaviorMusicalPlatesAttempt::HintUnlockErrorCount)
        && (!SavedPuzzle.bHintRevealed || SavedPuzzle.bHintUnlocked)
        && GirlSavior::Puzzles::MatchesCheckpointLoot(SavedPuzzle, SavedLoot);
}

void AGirlSaviorMusicalPlates::ApplyCheckpoint(const FGirlSaviorExpeditionCheckpointPuzzle& SavedPuzzle)
{
    if (!BoundEncounter.IsValid() || !HasBoundPresentation()) { return; }
    Attempt.RestoreCheckpointProgress(SavedPuzzle.ErrorCount, SavedPuzzle.bHintRevealed, SavedPuzzle.bSolved);
    NextThreatCheckSeconds = 0.0;
    bThreatAtPuzzle = false;
    ProjectSolvedPresentation();
}

void AGirlSaviorMusicalPlates::ProjectSolvedPresentation(bool bLiveSolve)
{
    ReleaseDemonstrationCamera();
    StopShowSound();
    AttemptHero.Reset();
    SetActorTickEnabled(false);
    bCacheUnavailable = false;
    Display->ResetErrorReaction();
    AcceptedNoteEndSeconds = 0.;
    SetRewardSlideProgress(1.f);
    RewardCache->SetActorHiddenInGame(!IsSolved());
    bRewardClaimed = IsSolved() && BoundEncounter.IsValid()
        && BoundEncounter->GetExpeditionLoot().IsCacheOpened(RewardCache->CacheId);
    AcceptedNoteEndSeconds = bLiveSolve ? GetWorld()->GetTimeSeconds() + BoundDefinition->SignalSeconds : 0.;
    RefreshPresentation(!bLiveSolve);
    SetRewardClaimed(bRewardClaimed);
}

void AGirlSaviorMusicalPlates::ReleaseDemonstrationCamera()
{
    if (auto* Camera = DemonstrationCamera.Get()) { Camera->EndPuzzleDemonstration(*this); }
    DemonstrationCamera.Reset();
}

void AGirlSaviorMusicalPlates::CancelAttempt()
{
    ReleaseDemonstrationCamera();
    AcceptedNoteEndSeconds = 0.;
    StopShowSound();
    AttemptHero.Reset();
    SetActorTickEnabled(false);
    if (IsValid(Display)) { Display->ResetErrorReaction(); }
    Attempt.ResetAttempt();
    RefreshPresentation();
}

void AGirlSaviorMusicalPlates::UpdateShowSound()
{
    StopShowSound();
    const int32 ActiveIndex = Attempt.GetActiveShowIndex();
    if (BoundDefinition->Sequence.IsValidIndex(ActiveIndex))
    {
        const auto Symbol = BoundDefinition->Sequence[ActiveIndex];
        const auto* Plate = FindPlate(Symbol);
        if (USoundBase* Note = BoundDefinition->GetNoteSound(Symbol); IsValid(Note) && Plate)
        {
            ActiveShowSound = UGameplayStatics::SpawnSoundAtLocation(this, Note, Plate->GetActorLocation());
        }
    }
}

void AGirlSaviorMusicalPlates::StopShowSound()
{
    if (UAudioComponent* Sound = ActiveShowSound.Get())
    {
        Sound->Stop();
    }
    ActiveShowSound.Reset();
}

void AGirlSaviorMusicalPlates::UpdateAcceptedNote(double GameSeconds)
{
    if (AcceptedNoteEndSeconds > 0. && GameSeconds >= AcceptedNoteEndSeconds)
    {
        AcceptedNoteEndSeconds = 0.;
        RefreshPresentation();
    }
}

void AGirlSaviorMusicalPlates::RefreshPresentation(bool bInstant)
{
    if (!IsValid(BoundDefinition))
    {
        return;
    }
    const auto& Sequence = BoundDefinition->Sequence;
    const int32 ActiveIndex = Attempt.GetActiveShowIndex();
    const int32 EnteredCount = IsSolved() ? Sequence.Num() : Attempt.GetEnteredCount();
    const bool bRecovering = Attempt.GetPhase() == EGirlSaviorMusicalPlatesPhase::Recovering;
    const int32 AcceptedIndex = AcceptedNoteEndSeconds > 0. ? EnteredCount - 1 : INDEX_NONE;
    for (AGirlSaviorMusicalPlate* Plate : Plates)
    {
        if (!IsValid(Plate))
        {
            continue;
        }
        auto Visual = EGirlSaviorMusicalPlateVisual::Idle;
        if (IsSolved())
        {
            Visual = EGirlSaviorMusicalPlateVisual::Solved;
        }
        else if (bRecovering)
        {
            Visual = EGirlSaviorMusicalPlateVisual::Wrong;
        }
        else if (Sequence.IsValidIndex(ActiveIndex) && Sequence[ActiveIndex] == Plate->Symbol)
        {
            Visual = EGirlSaviorMusicalPlateVisual::Showing;
        }
        else if (MakeArrayView(Sequence).Left(EnteredCount).Contains(Plate->Symbol))
        {
            Visual = EGirlSaviorMusicalPlateVisual::Correct;
        }
        Plate->SetPlateVisual(Visual, bInstant);
    }
    if (IsValid(Display))
    {

        const bool bPinnedHint = (Attempt.GetPhase() == EGirlSaviorMusicalPlatesPhase::AcceptingInput || bRecovering)
            && Attempt.IsHintRevealed();
        Display->ShowSequence(Sequence, AcceptedIndex != INDEX_NONE ? AcceptedIndex : ActiveIndex,
            EnteredCount, Attempt.GetErrorStep(), bPinnedHint || IsSolved(), IsSolved(),
            BoundDefinition->FirstPhraseLength, bInstant, bRecovering);
        Display->SetHintOrnamentVisible(!IsSolved() && !bRecovering && Attempt.IsHintAvailable() && !Attempt.IsHintRevealed(),
            bInstant);
    }
}

void AGirlSaviorMusicalPlates::InstallRewardNiche()
{
    using namespace GirlSavior::PuzzleArt;
    // Older anchors predate the solid arch back. Open toward the fixed camera,
    // or along the nearest wall if a diagonal arch would extend through it.
    const FVector Clearance = BoundRoom->Volume->Bounds.GetBox().Max - RewardHome;
    constexpr double DiagonalArchAndWallCm = 225.;
    const double OpeningYaw = Clearance.X < DiagonalArchAndWallCm ? -90.
        : Clearance.Y < DiagonalArchAndWallCm ? 180. : -135.;
    RewardCache->SetActorRotation(FRotator(0, OpeningYaw, 0));
    RewardNiche->SetWorldTransform(RewardCache->GetActorTransform());
    const uint32 Seed = CosmeticSeed(TEXT("MusicalNiche"), RewardHome, 0, BoundEncounter->GetCampRunId());
    FMesh Arch;
    BuildRewardNiche(Arch, Seed);
    RewardNiche->SetVisibility(InstallMusicalSurface(*RewardNiche, Arch, Seed));
    UMaterialInterface* Cue = MusicalCueMaterial();
    auto* Material = Cast<UMaterialInstanceDynamic>(RewardGuide->GetMaterial(0));
    if (!Material || Material->Parent != Cue)
    {
        Material = RewardGuide->CreateDynamicMaterialInstance(0, Cue);
    }
    if (Material)
    {
        Material->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.f, .77f, .34f));
    }
}

void AGirlSaviorMusicalPlates::StartRewardSlide()
{
    RewardSlideSeconds = 0.f;
    SetRewardSlideProgress(0.f);
}

void AGirlSaviorMusicalPlates::SetRewardSlideProgress(float Progress)
{
    bSlidingReward = Progress < 1.f && IsValid(RewardCache);
    SetActorTickEnabled(bSlidingReward || AcceptedNoteEndSeconds > 0.);
    if (IsValid(RewardCache))
    {
        const double Remaining = 1. - FMath::SmoothStep(0.f, 1.f, Progress);
        RewardCache->SetActorLocation(RewardHome - RewardCache->GetActorForwardVector() * RewardSlideDistanceCm * Remaining);
    }
}

void AGirlSaviorMusicalPlates::SetRewardClaimed(bool bClaimed)
{
    bRewardClaimed = bClaimed;
    RewardLight->SetVisibility(IsSolved() && !bClaimed);
    RefreshRewardGuide();
}

void AGirlSaviorMusicalPlates::RefreshRewardGuide()
{
    RewardGuide->ClearInstances();
    if (!IsSolved() || bRewardClaimed || !IsValid(RewardCache) || !IsValid(BoundDefinition) || BoundDefinition->Sequence.IsEmpty())
    {
        return;
    }
    const auto* FinalPlate = FindPlate(BoundDefinition->Sequence.Last());
    if (!FinalPlate)
    {
        return;
    }

    const FVector Start = FinalPlate->GetActorLocation();
    const FVector End(RewardHome.X, RewardHome.Y, Start.Z);
    const auto FindObstruction = [&](const FVector& From, const FVector& To)
    {
        for (const auto& Plate : Plates)
        {
            if (IsValid(Plate) && Plate != FinalPlate
                && FMath::PointDistToSegment(Plate->GetActorLocation(), From, To) < 105.)
            {
                return Plate.Get();
            }
        }
        return static_cast<AGirlSaviorMusicalPlate*>(nullptr);
    };
    const auto DrawDashes = [&](const FVector& From, const FVector& To, double StartInset, double EndInset)
    {
        const FVector Direction = (To - From).GetSafeNormal2D();
        const double Distance = FVector::Dist2D(From, To);
        for (double Along = StartInset; Along < Distance - EndInset; Along += 44.)
        {
            const FVector Center = From + Direction * Along + FVector(0, 0, 3.);
            RewardGuide->AddInstance(FTransform(Direction.Rotation(), Center, FVector(.27, .085, .035)), true);
        }
    };
    // A straight line on the original six-note layout can point right at the star.
    if (const auto* Obstruction = FindObstruction(Start, End))
    {
        const FVector Perpendicular = FVector::CrossProduct((End - Start).GetSafeNormal2D(), FVector::UpVector);
        for (const double Offset : {160., -160.})
        {
            const FVector Bend = Obstruction->GetActorLocation() + Perpendicular * Offset;
            if (!FindObstruction(Start, Bend) && !FindObstruction(Bend, End))
            {
                DrawDashes(Start, Bend, 108., 22.);
                DrawDashes(Bend, End, 22., 80.);
                return;
            }
        }
        return;
    }
    DrawDashes(Start, End, 108., 80.);
}

#undef LOCTEXT_NAMESPACE
