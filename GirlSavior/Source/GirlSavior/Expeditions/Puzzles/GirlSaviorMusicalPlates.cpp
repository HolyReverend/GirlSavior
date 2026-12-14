#include "Expeditions/Puzzles/GirlSaviorMusicalPlates.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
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
}

void FGirlSaviorMusicalPlatesAttempt::StartShow(const UGirlSaviorMusicalPlatesDefinition& Definition, double GameSeconds)
{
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
    const UGirlSaviorMusicalPlatesDefinition& Definition, EGirlSaviorMusicalPlateSymbol Symbol)
{
    if (Phase != EGirlSaviorMusicalPlatesPhase::AcceptingInput || !Definition.Sequence.IsValidIndex(EnteredCount))
    {
        return EGirlSaviorMusicalPlatesStep::Ignored;
    }
    if (Definition.Sequence[EnteredCount] != Symbol)
    {
        ErrorStep = EnteredCount;
        WrongSymbol = Symbol;
        EnteredCount = 0;
        if (ErrorCount < MAX_int32)
        {
            ++ErrorCount;
        }
        return EGirlSaviorMusicalPlatesStep::Wrong;
    }

    WrongSymbol.Reset();
    ErrorStep = INDEX_NONE;
    ++EnteredCount;
    return EnteredCount == Definition.Sequence.Num() ? EGirlSaviorMusicalPlatesStep::Complete : EGirlSaviorMusicalPlatesStep::Correct;
}

bool FGirlSaviorMusicalPlatesAttempt::TryRevealHint()
{
    if (Phase == EGirlSaviorMusicalPlatesPhase::Solved || !IsHintAvailable())
    {
        return false;
    }
    bHintRevealed = true;
    return true;
}

void FGirlSaviorMusicalPlatesAttempt::ResetAttempt()
{
    Phase = EGirlSaviorMusicalPlatesPhase::AwaitShow;
    WrongSymbol.Reset();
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

    StopShowSound();
    AttemptHero.Reset();
    SetActorTickEnabled(false);
    BoundEncounter = &Encounter;
    BoundRoom = &Room;
    BoundDefinition = &Definition;
    Attempt = {};
    NextThreatCheckSeconds = 0.0;
    bThreatAtPuzzle = false;
    bCacheUnavailable = false;
    RewardCache->SetActorHiddenInGame(true);
    Display->SetCosmeticRunId(Encounter.GetCampRunId());
    Display->ResetErrorReaction();
    for (AGirlSaviorMusicalPlate* Plate : Plates)
    {
        Plate->ConfigurePlateArt(Definition.Tier, Encounter.GetCampRunId());
    }
    RefreshPresentation();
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
    if (!BoundEncounter.IsValid() || IsSolved())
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
    case EGirlSaviorMusicalPlatesPhase::AcceptingInput:
    {
        if (Attempt.IsHintAvailable() && !Attempt.IsHintRevealed() && Attempt.GetErrorStep() != INDEX_NONE)
        {
            return LOCTEXT("RetryWithHintAvailable", "Промах. Подсказка у резонатора.");
        }
        return FText::Format(Attempt.GetErrorStep() == INDEX_NONE
            ? LOCTEXT("InputProgress", "Повторите порядок. {0} из {1}")
            : LOCTEXT("InputMistake", "Промах. Сойдите с плиты и начните сначала. {0} из {1}"),
            FText::AsNumber(Attempt.GetEnteredCount()), TotalSteps);
    }
    default:
        return LOCTEXT("AwaitShow", "Запомните знаки и пройдите по плитам в том же порядке.");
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
    AttemptHero = &Hero;
    Attempt.StartShow(*BoundDefinition, GetWorld()->GetTimeSeconds());
    SetActorTickEnabled(true);
    RefreshPresentation();
    UpdateShowSound();
    OutStatus = LOCTEXT("Showing", "Запомните порядок плит.");
    return true;
}

void AGirlSaviorMusicalPlates::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    AGirlSaviorCharacter* Hero = AttemptHero.Get();
    if (!Hero || !IsActiveHeroInRoom(*Hero) || !HasBoundPresentation() || CheckThreat(*Hero, false))
    {
        CancelAttempt();
        return;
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
    else if (Attempt.AdvanceShow(*BoundDefinition, GetWorld()->GetTimeSeconds()))
    {
        RefreshPresentation();
        UpdateShowSound();
    }
}

void AGirlSaviorMusicalPlates::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    StopShowSound();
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
    const EGirlSaviorMusicalPlatesStep Step = Attempt.EnterPlate(*BoundDefinition, Plate.Symbol);
    switch (Step)
    {
    case EGirlSaviorMusicalPlatesStep::Complete:
        if (!Loot.TryUnlockPuzzleCache(RewardCache->CacheId))
        {
            bCacheUnavailable = true;
            CancelAttempt();
            return;
        }
        ApplySolvedState(true);
        UGameplayStatics::PlaySoundAtLocation(this, BoundDefinition->GetNoteSound(Plate.Symbol), Plate.GetActorLocation());
        UGameplayStatics::PlaySoundAtLocation(this, BoundDefinition->SolveSound, RewardCache->GetActorLocation());
        OnPuzzleSolved();
        break;
    case EGirlSaviorMusicalPlatesStep::Correct:
        RefreshPresentation();
        UGameplayStatics::PlaySoundAtLocation(this, BoundDefinition->GetNoteSound(Plate.Symbol), Plate.GetActorLocation());
        break;
    case EGirlSaviorMusicalPlatesStep::Wrong:
        RefreshPresentation();
        if (Attempt.GetErrorCount() == 1)
        {
            UGameplayStatics::PlaySoundAtLocation(this, BoundDefinition->FirstErrorSound, ShowPoint->GetActorLocation());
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
    if ((bSolved && IsSolved()) || !BoundEncounter.IsValid() || !HasBoundPresentation())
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
    if (IsValid(Display))
    {
        Display->ResetErrorReaction();
    }
    Attempt.RestoreCheckpointProgress(SavedPuzzle.ErrorCount, SavedPuzzle.bHintRevealed, SavedPuzzle.bSolved);
    NextThreatCheckSeconds = 0.0;
    bThreatAtPuzzle = false;
    ProjectSolvedPresentation();
}

void AGirlSaviorMusicalPlates::ProjectSolvedPresentation()
{
    StopShowSound();
    AttemptHero.Reset();
    SetActorTickEnabled(false);
    bCacheUnavailable = false;
    RewardCache->SetActorHiddenInGame(!IsSolved());
    RefreshPresentation();
    RefreshRewardGuide();
}

void AGirlSaviorMusicalPlates::CancelAttempt()
{
    StopShowSound();
    AttemptHero.Reset();
    SetActorTickEnabled(false);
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

void AGirlSaviorMusicalPlates::RefreshPresentation()
{
    if (!IsValid(BoundDefinition))
    {
        return;
    }
    const auto& Sequence = BoundDefinition->Sequence;
    const int32 ActiveIndex = Attempt.GetActiveShowIndex();
    const int32 EnteredCount = IsSolved() ? Sequence.Num() : Attempt.GetEnteredCount();
    const auto WrongSymbol = Attempt.GetWrongSymbol();
    for (AGirlSaviorMusicalPlate* Plate : Plates)
    {
        if (!IsValid(Plate))
        {
            continue;
        }
        auto Visual = EGirlSaviorMusicalPlateVisual::Idle;
        if (WrongSymbol.IsSet() && WrongSymbol.GetValue() == Plate->Symbol)
        {
            Visual = EGirlSaviorMusicalPlateVisual::Wrong;
        }
        else if (Sequence.IsValidIndex(ActiveIndex) && Sequence[ActiveIndex] == Plate->Symbol)
        {
            Visual = EGirlSaviorMusicalPlateVisual::Showing;
        }
        else if (Sequence.IsValidIndex(EnteredCount - 1) && Sequence[EnteredCount - 1] == Plate->Symbol)
        {
            Visual = EGirlSaviorMusicalPlateVisual::Correct;
        }
        Plate->SetPlateVisual(Visual);
    }
    if (IsValid(Display))
    {
        if (IsValid(HintPoint))
        {
            HintPoint->SetPickupCollected(true);
            Display->SetHintPlaque(HintPoint->GetActorLocation() - FVector(0, 0, 90),
                !IsSolved() && Attempt.IsHintAvailable() && !Attempt.IsHintRevealed());
        }
        const bool bPinnedHint = Attempt.GetPhase() == EGirlSaviorMusicalPlatesPhase::AcceptingInput && Attempt.IsHintRevealed();
        Display->ShowSequence(Sequence, ActiveIndex, EnteredCount, Attempt.GetErrorStep(), bPinnedHint || IsSolved(),
            IsSolved(), BoundDefinition->FirstPhraseLength);
    }
}

void AGirlSaviorMusicalPlates::RefreshRewardGuide()
{
    RewardGuide->ClearInstances();
    if (!IsSolved() || !IsValid(RewardCache) || BoundDefinition->Sequence.IsEmpty())
    {
        return;
    }
    const auto* FinalPlate = FindPlate(BoundDefinition->Sequence.Last());
    if (!FinalPlate)
    {
        return;
    }

    const FVector Start = FinalPlate->GetActorLocation();
    const FVector End = RewardCache->GetActorLocation();
    const FRotator Rotation = (End - Start).GetSafeNormal2D().Rotation();
    constexpr double GuideSpacingCm = 45.0;
    const int32 Divisions = FMath::Clamp(FMath::FloorToInt(FVector::Dist2D(Start, End) / GuideSpacingCm), 1, 12);
    for (int32 Step = 1; Step < Divisions; ++Step)
    {
        const FVector Center = FMath::Lerp(Start, End, double(Step) / Divisions) + FVector(0, 0, 1.5);
        RewardGuide->AddInstance(FTransform(Rotation, Center, FVector(0.24, 0.09, 0.025)), true);
    }
}

#undef LOCTEXT_NAMESPACE
