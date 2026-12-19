#include "Enemies/GirlSaviorEnemyAIController.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/CapsuleComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationData.h"
#include "NavigationSystem.h"

namespace
{
constexpr double PathRefreshSeconds = 0.20;
constexpr double GoalMoveThreshold = 65.0;
constexpr float ThreatPositionAcceptance = 20.f;
constexpr float EgressAcceptanceCm = 3.f;
constexpr float HomeAcceptanceCm = 20.f;

bool IsGuardingArena(const AGirlSaviorEnemyCharacter& Body)
{
    return Body.Definition && IsArenaElite(Body.Definition->Role);
}

// A projected position uses a tighter stopping radius than a normal chase.
FAIMoveRequest MakeApproachRequest(const FVector& Goal, float Acceptance, bool bPositioning)
{
    FAIMoveRequest Request(Goal);
    Request.SetUsePathfinding(true);
    Request.SetAllowPartialPath(false);
    Request.SetProjectGoalLocation(!bPositioning);
    Request.SetAcceptanceRadius(Acceptance);
    Request.SetReachTestIncludesAgentRadius(!bPositioning);
    return Request;
}
}

AGirlSaviorEnemyAIController::AGirlSaviorEnemyAIController()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
}

void AGirlSaviorEnemyAIController::ActivateForEncounter(AGirlSaviorCombatEncounter& Encounter)
{
    OwningEncounter = &Encounter;
    NextQueryTime = 0.0;
    SetActorTickEnabled(true);
}

void AGirlSaviorEnemyAIController::PauseApproach()
{
    if (GetMoveStatus() != EPathFollowingStatus::Idle)
    {
        StopMovement();
    }
}

void AGirlSaviorEnemyAIController::StopForEncounter()
{
    PauseApproach();
    bReturningHome = false;
    FollowingEgressBoundary.Reset();
    OwningEncounter.Reset();
    SetActorTickEnabled(false);
}

void AGirlSaviorEnemyAIController::OnUnPossess()
{
    StopForEncounter();
    Super::OnUnPossess();
}

// Validate the remaining segments from the live body position, including paths that navigation recalculates.
bool AGirlSaviorEnemyAIController::IsPathAdmissible(const AGirlSaviorEnemyCharacter& Body,
    const FNavPathSharedPtr& Path, int32 FirstPoint, const AGirlSaviorSafeArea* EgressBoundary) const
{
    const AGirlSaviorCombatEncounter* Encounter = OwningEncounter.Get();
    if (!Encounter || !Path.IsValid() || !Path->IsValid() || Path->IsPartial())
    {
        return false;
    }
    const auto& Points = Path->GetPathPoints();
    if (Points.IsEmpty())
    {
        return false;
    }
    const UCapsuleComponent& Capsule = *Body.GetCapsuleComponent();
    const float Radius = Capsule.GetScaledCapsuleRadius();
    const float HalfHeight = Capsule.GetScaledCapsuleHalfHeight();
    const auto* ActiveWard = Encounter->GetActiveCampfireBoundary();
    const bool bStonebreaker = IsGuardingArena(Body);
    FVector Start = Capsule.GetComponentLocation();
    FVector PreviousPathCenter = Start;
    bool bInsideEgressBoundary = EgressBoundary && EgressBoundary->IntersectsCapsule(Body);
    for (int32 Index = FMath::Clamp(FirstPoint, 0, Points.Num() - 1); Index < Points.Num(); ++Index)
    {
        const FVector FloorPoint = Points[Index].Location;
        const FVector PathCenter = FloorPoint + FVector(0, 0, HalfHeight);
        const FVector End = EgressBoundary || bStonebreaker ? PathCenter : FVector(FloorPoint.X, FloorPoint.Y, Start.Z);
        if (bStonebreaker ? !Body.IsStonebreakerCapsuleInArena(End) : !Body.IsInFixtureRoom(End))
        {
            // A displaced Stonebreaker may enter directly from its current position on the first segment.
            if (!bStonebreaker || !bReturningHome || Index != 0 || Points.Num() < 2 || !End.Equals(Start, 3.0))
            {
                return false;
            }
        }
        if (bInsideEgressBoundary)
        {
            if (!Encounter->CanTraverseCampfireEgressSegment(Start, End, Radius, HalfHeight, *EgressBoundary))
            {
                return false;
            }
            // A straight segment starting inside the convex ward may exit once.
            bInsideEgressBoundary = EgressBoundary->IntersectsCapsuleAt(End, Radius, HalfHeight);
        }
        else if (!Encounter->CanTraverseCombatSegment(Start, End, Radius)
            || (bStonebreaker ? Encounter->CrossesSafeAreaWithCapsule(Start, End, Radius, HalfHeight)
                : ActiveWard && ActiveWard->IntersectsCapsuleSweep(PreviousPathCenter, PathCenter, Radius, HalfHeight)))
        {
            return false;
        }
        Start = End;
        PreviousPathCenter = PathCenter;
    }
    return !bInsideEgressBoundary && (!EgressBoundary || !EgressBoundary->IntersectsCapsuleAt(
        Start, Radius + EgressAcceptanceCm, HalfHeight + EgressAcceptanceCm));
}

bool AGirlSaviorEnemyAIController::TryStartStonebreakerMove(const AGirlSaviorEnemyCharacter& Body,
    const FAIMoveRequest& Request)
{
    FPathFindingQuery Query;
    if (!BuildPathfindingQuery(Request, Query))
    {
        return false;
    }
    FNavPathSharedPtr Path;
    FindPathForMoveRequest(Request, Query, Path);
    if (!IsPathAdmissible(Body, Path, 0))
    {
        return false;
    }
    // Navmesh invalidation must go through the next query before an alternative path is followed.
    Path->EnableRecalculationOnInvalidation(false);
    return RequestMove(Request, Path).IsValid();
}

void AGirlSaviorEnemyAIController::UpdateStonebreakerHomeReturn(const AGirlSaviorEnemyCharacter& Body, double Now)
{
    if (!bReturningHome)
    {
        PauseApproach();
        bReturningHome = true;
        NextQueryTime = 0.0;
    }
    const UPathFollowingComponent* Following = GetPathFollowingComponent();
    if (Following && Following->GetStatus() == EPathFollowingStatus::Moving
        && IsPathAdmissible(Body, Following->GetPath(), static_cast<int32>(Following->GetNextPathIndex())))
    {
        return;
    }
    PauseApproach();
    if (Now < NextQueryTime)
    {
        return;
    }
    NextQueryTime = Now + PathRefreshSeconds;
    const FVector Home = Body.GetStonebreakerHomeTransform().GetLocation();
    const double HalfHeight = Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    if (FVector::DistSquared2D(Home, Body.GetActorLocation()) <= FMath::Square(HomeAcceptanceCm)
        && FMath::Abs(Home.Z - Body.GetActorLocation().Z) <= HalfHeight
        && Body.IsStonebreakerCapsuleInArena(Body.GetActorLocation()))
    {
        return;
    }
    auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    FNavLocation HomeFloor;
    const FVector AuthoredFeet = Home - FVector(0, 0, HalfHeight);
    if (Navigation && Navigation->ProjectPointToNavigation(AuthoredFeet, HomeFloor, FVector(35, 35, 35),
        &GetNavAgentPropertiesRef()))
    {
        TryStartStonebreakerMove(Body, MakeApproachRequest(HomeFloor.Location, HomeAcceptanceCm, true));
    }
}

void AGirlSaviorEnemyAIController::OnCampfireBoundaryChanged()
{
    if (!FollowingEgressBoundary.IsExplicitlyNull())
    {
        PauseApproach();
        FollowingEgressBoundary.Reset();
        NextQueryTime = 0.0;
    }

    const AGirlSaviorCombatEncounter* Encounter = OwningEncounter.Get();
    const auto* Boundary = Encounter ? Encounter->GetActiveCampfireBoundary() : nullptr;
    const auto* Body = Cast<AGirlSaviorEnemyCharacter>(GetPawn());
    if (!Boundary || !Body)
    {
        return;
    }
    if (Boundary->IntersectsCapsule(*Body))
    {
        PauseApproach();
        NextQueryTime = 0.0;
        return;
    }

    const UPathFollowingComponent* Following = GetPathFollowingComponent();
    const FNavPathSharedPtr Path = Following ? Following->GetPath() : nullptr;
    if (!Path.IsValid() || GetMoveStatus() == EPathFollowingStatus::Idle)
    {
        return;
    }
    const UCapsuleComponent& Capsule = *Body->GetCapsuleComponent();
    const float Radius = Capsule.GetScaledCapsuleRadius();
    const float HalfHeight = Capsule.GetScaledCapsuleHalfHeight();
    FVector Start = Capsule.GetComponentLocation();
    const auto& Points = Path->GetPathPoints();
    for (int32 Index = static_cast<int32>(Following->GetNextPathIndex()); Points.IsValidIndex(Index); ++Index)
    {
        const FVector End = Points[Index].Location + FVector(0, 0, HalfHeight);
        if (Boundary->IntersectsCapsuleSweep(Start, End, Radius, HalfHeight))
        {
            PauseApproach();
            NextQueryTime = 0.0;
            return;
        }
        Start = End;
    }
}

bool AGirlSaviorEnemyAIController::TryStartCampfireEgress(const AGirlSaviorEnemyCharacter& Body,
    const AGirlSaviorSafeArea& Boundary)
{
    const auto* Encounter = OwningEncounter.Get();
    UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    if (!Encounter || !Navigation)
    {
        return false;
    }

    const UCapsuleComponent& Capsule = *Body.GetCapsuleComponent();
    const float Radius = Capsule.GetScaledCapsuleRadius();
    const float HalfHeight = Capsule.GetScaledCapsuleHalfHeight();
    const FVector CenterOffset(0, 0, HalfHeight);
    FCollisionResponseParams Responses(Capsule.GetCollisionResponseToChannels());
    // Let ordinary movement resolve temporary crowding by other pawns.
    Responses.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
    const FCollisionQueryParams GoalQuery(SCENE_QUERY_STAT(CampfireEgressGoal), false, &Body);
    const FCollisionShape GoalShape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
    double ShortestLength = TNumericLimits<double>::Max();
    FNavPathSharedPtr ShortestPath;
    FAIMoveRequest ShortestRequest;
    for (const AActor* Anchor : Encounter->GetCampfireEgressAnchors())
    {
        FNavLocation Projected;
        if (!IsValid(Anchor) || !Navigation->ProjectPointToNavigation(Anchor->GetActorLocation(), Projected,
            FVector(60, 60, HalfHeight + 35), &GetNavAgentPropertiesRef()))
        {
            continue;
        }

        const FVector CandidateCenter = Projected.Location + CenterOffset;
        // Goal acceptance must leave the entire capsule past the ward.
        if (Boundary.IntersectsCapsuleAt(CandidateCenter, Radius + EgressAcceptanceCm, HalfHeight + EgressAcceptanceCm)
            || GetWorld()->OverlapBlockingTestByChannel(CandidateCenter + FVector::UpVector, FQuat::Identity,
                Capsule.GetCollisionObjectType(), GoalShape, GoalQuery, Responses))
        {
            continue;
        }
        const FAIMoveRequest Request = MakeApproachRequest(Projected.Location, EgressAcceptanceCm, true);
        FPathFindingQuery Query;
        if (!BuildPathfindingQuery(Request, Query))
        {
            continue;
        }
        FNavPathSharedPtr Path;
        FindPathForMoveRequest(Request, Query, Path);
        if (IsPathAdmissible(Body, Path, 0, &Boundary) && Path->GetLength() < ShortestLength)
        {
            ShortestLength = Path->GetLength();
            ShortestPath = MoveTemp(Path);
            ShortestRequest = Request;
        }
    }
    if (!ShortestPath.IsValid())
    {
        return false;
    }
    // Let the next approach query check a fresh route after navmesh invalidation.
    ShortestPath->EnableRecalculationOnInvalidation(false);
    if (!RequestMove(ShortestRequest, ShortestPath).IsValid())
    {
        return false;
    }
    FollowingEgressBoundary = &Boundary;
    return true;
}

bool AGirlSaviorEnemyAIController::UpdateCampfireEgress(const AGirlSaviorEnemyCharacter& Body,
    const AGirlSaviorSafeArea& Boundary, double Now)
{
    const bool bTouchesWard = Boundary.IntersectsCapsule(Body);
    const bool bFollowingEgress = FollowingEgressBoundary.Get() == &Boundary;
    if (!bTouchesWard && !bFollowingEgress)
    {
        return false;
    }
    if (!bTouchesWard && Body.GetAttackComponent()->GetAttackPhase() != EGirlSaviorEnemyAttackPhase::Approach)
    {
        PauseApproach();
        FollowingEgressBoundary.Reset();
        NextQueryTime = 0.0;
        return false;
    }
    if (Now < NextQueryTime)
    {
        return true;
    }
    NextQueryTime = Now + PathRefreshSeconds;
    const UPathFollowingComponent* Following = GetPathFollowingComponent();
    if (bFollowingEgress && Following && Following->GetStatus() == EPathFollowingStatus::Moving
        && IsPathAdmissible(Body, Following->GetPath(), static_cast<int32>(Following->GetNextPathIndex()), &Boundary))
    {
        return true;
    }
    PauseApproach();
    FollowingEgressBoundary.Reset();
    if (!bTouchesWard)
    {
        NextQueryTime = 0.0;
        return false;
    }
    TryStartCampfireEgress(Body, Boundary);
    return true;
}

// Project local alternatives and use the shortest complete path to a position that can threaten now.
bool AGirlSaviorEnemyAIController::FindThreatPosition(const AGirlSaviorEnemyCharacter& Body,
    const AGirlSaviorCharacter& Hero, FVector& OutGoal, bool& bOutCanThreaten) const
{
    UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    if (!Navigation)
    {
        return false;
    }
    const UGirlSaviorEnemyDefinition& Definition = *Body.Definition;
    const bool bShooter = Definition.Role == EGirlSaviorEnemyRole::Shooter;
    const bool bStonebreaker = Definition.Role == EGirlSaviorEnemyRole::Stonebreaker;
    const FVector HeroLocation = Hero.GetActorLocation();
    const FVector BodyLocation = Body.GetActorLocation();
    const double DistanceToHero = FVector::Dist2D(BodyLocation, HeroLocation);
    const bool bMustBackAway = Definition.Role == EGirlSaviorEnemyRole::Charger
        && DistanceToHero < Definition.Charger.MinRange;
    const double PositionRadius = bShooter ? Definition.Shooter.PreferredDistance
        : bStonebreaker ? Definition.Stonebreaker.SlabMaxRange * 0.9
        : FMath::Lerp(double(Definition.Charger.MinRange), double(Definition.Charger.MaxRange), 0.5);
    const FVector Away = (BodyLocation - HeroLocation).GetSafeNormal2D(UE_SMALL_NUMBER, -Body.GetActorForwardVector());
    constexpr double SampleAngles[] = {0.0, 25.0, -25.0, 70.0, -70.0};
    const double HalfHeight = Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    double BestThreatLength = TNumericLimits<double>::Max();
    double BestStepLength = TNumericLimits<double>::Max();
    FVector BestStep = FVector::ZeroVector;
    bOutCanThreaten = false;

    for (const double Angle : SampleAngles)
    {
        if (Angle == 0.0 && !bStonebreaker)
        {
            continue;
        }
        const FVector Sample = HeroLocation + Away.RotateAngleAxis(Angle, FVector::UpVector) * PositionRadius;
        FNavLocation Projected;
        if (!Navigation->ProjectPointToNavigation(Sample, Projected, FVector(60, 60, HalfHeight + 35),
            &GetNavAgentPropertiesRef()))
        {
            continue;
        }
        const FVector CandidateCenter = Projected.Location + FVector(0, 0, HalfHeight);
        if (!Body.IsInFixtureRoom(CandidateCenter)
            || FVector::DistSquared2D(BodyLocation, CandidateCenter) <= FMath::Square(ThreatPositionAcceptance))
        {
            continue;
        }
        const bool bCanThreaten = Body.GetAttackComponent()->CanThreatenFrom(CandidateCenter, Hero);
        const double ProjectedRange = FVector::Dist2D(CandidateCenter, HeroLocation);
        if (!bCanThreaten && (!bMustBackAway || ProjectedRange < Definition.Charger.MinRange
            || ProjectedRange > Definition.Charger.MaxRange))
        {
            continue;
        }

        FPathFindingQuery Query;
        FNavPathSharedPtr Path;
        const FAIMoveRequest Request = MakeApproachRequest(Projected.Location, ThreatPositionAcceptance, true);
        if (!BuildPathfindingQuery(Request, Query))
        {
            continue;
        }
        FindPathForMoveRequest(Request, Query, Path);
        if (!IsPathAdmissible(Body, Path, 0))
        {
            continue;
        }
        const double Length = Path->GetLength();
        if (bCanThreaten && Length < BestThreatLength)
        {
            BestThreatLength = Length;
            OutGoal = Projected.Location;
            bOutCanThreaten = true;
        }
        if (!bCanThreaten && Length < BestStepLength)
        {
            BestStepLength = Length;
            BestStep = Projected.Location;
        }
    }
    if (bOutCanThreaten)
    {
        return true;
    }
    // A Charger inside its minimum range still needs room to back away when its warning would be offscreen.
    if (BestStepLength < TNumericLimits<double>::Max())
    {
        OutGoal = BestStep;
        return true;
    }
    return false;
}

void AGirlSaviorEnemyAIController::PositionSummoner(const AGirlSaviorEnemyCharacter& Body,
    const AGirlSaviorCharacter& Hero)
{
    auto* Encounter = OwningEncounter.Get();
    const auto* Room = Encounter->GetPhysicalHeroRoom();
    const FVector Origin = Hero.GetActorLocation();
    const FVector Center = Body.GetActorLocation();
    const double Height = Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Away = (Center - Origin).GetSafeNormal2D(UE_SMALL_NUMBER, -Body.GetActorForwardVector());
    const double Range = FVector::Dist2D(Center, Origin);
    FVector Rear = Away;
    double Nearest = FMath::Min(800., Range);
    for (auto* Ally : Encounter->GetLivingEnemies())
    {
        const FVector Delta = Ally->GetActorLocation() - Origin;
        const double Distance = Delta.Size2D();
        if (Ally != &Body && Distance < Nearest && Distance > 1.
            && FVector::DotProduct(Delta.GetSafeNormal2D(), Away) > .5)
        {
            Rear = Delta.GetSafeNormal2D();
            Nearest = Distance;
        }
    }
    if ((!Room || Room->ContainsPoint(Center)) && Range >= 500. && Range <= 800. && FVector::DotProduct(Rear, Away) >= .85
        && Encounter->IsRitualVisible(Center, Height))
    {
        PauseApproach();
        return;
    }

    auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    if (!Navigation)
    {
        PauseApproach();
        return;
    }
    // Prefer a clear lane behind the ally, then try lateral approaches around obstacles.
    for (double Angle : {0., 25., -25., 55., -55., 90., -90., 135., -135., 180.})
    {
        const FVector Sample = Origin + Rear.RotateAngleAxis(Angle, FVector::UpVector) * 630.;
        FNavLocation Floor;
        if (!Navigation->ProjectPointToNavigation(Sample, Floor, FVector(55, 55, Height + 35), &GetNavAgentPropertiesRef()))
        {
            continue;
        }
        const FVector Candidate = Floor.Location + FVector(0, 0, Height);
        if ((Room && !Room->ContainsPoint(Candidate)) || !Body.IsInFixtureRoom(Candidate)
            || !Encounter->IsRitualVisible(Candidate, Height))
        {
            continue;
        }
        if (GetMoveStatus() == EPathFollowingStatus::Moving && Floor.Location.Equals(LastRequestedGoal, 35.)
            && IsPathAdmissible(Body, GetPathFollowingComponent()->GetPath(),
                static_cast<int32>(GetPathFollowingComponent()->GetNextPathIndex())))
        {
            return;
        }
        FNavPathSharedPtr Path;
        if (MoveTo(MakeApproachRequest(Floor.Location, ThreatPositionAcceptance, true), &Path).Code
            == EPathFollowingRequestResult::RequestSuccessful && IsPathAdmissible(Body, Path, 0))
        {
            LastRequestedGoal = Floor.Location;
            return;
        }
    }
    if (Range > 800. || (Room && !Room->ContainsPoint(Center)))
    {
        FNavPathSharedPtr Path;
        if (MoveTo(MakeApproachRequest(Origin, 100.f, false), &Path).Code
            == EPathFollowingRequestResult::RequestSuccessful && IsPathAdmissible(Body, Path, 0))
        {
            LastRequestedGoal = Origin;
            return;
        }
    }
    PauseApproach();
}

void AGirlSaviorEnemyAIController::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    AGirlSaviorCombatEncounter* Encounter = OwningEncounter.Get();
    AGirlSaviorEnemyCharacter* Body = Cast<AGirlSaviorEnemyCharacter>(GetPawn());
    if (!Encounter || !Body || !Body->Definition || !Body->GetDamageReceiver()->IsAlive())
    {
        PauseApproach();
        return;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    if (Body->IsRiftWeaver() && !Encounter->CanEnemyEngage(*Body))
    {
        Body->CancelRiftActions();
    }
    if (const auto* Boundary = Encounter->GetActiveCampfireBoundary();
        Boundary && Encounter->GetRunState() == EGirlSaviorRunState::Active && UpdateCampfireEgress(*Body, *Boundary, Now))
    {
        return;
    }
    const AGirlSaviorCharacter* Hero = Encounter->GetHero();
    const bool bStonebreaker = IsGuardingArena(*Body);
    if (bStonebreaker)
    {
        if (Hero && Hero->GetDamageReceiver()->IsAlive() && Encounter->GetRunState() == EGirlSaviorRunState::Active
            && (!Body->IsInFixtureRoom(Hero->GetActorLocation())
                || !Body->IsStonebreakerCapsuleInArena(Body->GetActorLocation())))
        {
            Body->GetAttackComponent()->CancelForTargetChange();
            UpdateStonebreakerHomeReturn(*Body, Now);
            return;
        }
        if (bReturningHome)
        {
            PauseApproach();
            bReturningHome = false;
            NextQueryTime = 0.0;
        }
    }
    if (!Hero || !Encounter->CanEnemyEngage(*Body)
        || Body->GetAttackComponent()->GetAttackPhase() != EGirlSaviorEnemyAttackPhase::Approach)
    {
        PauseApproach();
        return;
    }

    if (Body->IsRiftWeaver())
    {
        if (Body->UpdateRiftActions(*Encounter->GetHero(), Now))
        {
            PauseApproach();
            Body->GetCharacterMovement()->StopMovementImmediately();
            return;
        }
        if (Now < NextQueryTime) { return; }
        NextQueryTime = Now + PathRefreshSeconds;
        const FVector Origin = Hero->GetActorLocation();
        const FVector Away = (Body->GetActorLocation() - Origin).GetSafeNormal2D();
        const double Height = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
        FCollisionQueryParams Sight(SCENE_QUERY_STAT(WeaverPosition), false, Body);
        Sight.AddIgnoredActor(Hero);
        for (double Angle : {0., 30., -30., 60., -60., 90., -90., 135., -135., 180.})
        {
            const FVector Goal = Origin + Away.RotateAngleAxis(Angle, FVector::UpVector) * 620.;
            FNavLocation Floor;
            if (!Nav || !Nav->ProjectPointToNavigation(Goal, Floor, FVector(65,65,Height + 50), &GetNavAgentPropertiesRef())
                || !Body->IsStonebreakerCapsuleInArena(Floor.Location + FVector(0,0,Height))
                || GetWorld()->LineTraceTestByChannel(Floor.Location + FVector(0,0,Height), Origin, ECC_Visibility, Sight)
                || !Encounter->CanTraverseCombatSegment(Floor.Location + FVector(0,0,Height), Origin, 0)) { continue; }
            if (GetMoveStatus() == EPathFollowingStatus::Moving && Floor.Location.Equals(LastRequestedGoal, 35.)
                && IsPathAdmissible(*Body, GetPathFollowingComponent()->GetPath(),
                    static_cast<int32>(GetPathFollowingComponent()->GetNextPathIndex()))) { return; }
            if (TryStartStonebreakerMove(*Body, MakeApproachRequest(Floor.Location, ThreatPositionAcceptance, true)))
            {
                LastRequestedGoal = Floor.Location;
                return;
            }
        }
        PauseApproach();
        return;
    }
    if (Body->IsSummoning() || Body->IsSummonRecovering())
    {
        PauseApproach();
        return;
    }
    if (Now < NextQueryTime)
    {
        return;
    }
    NextQueryTime = Now + PathRefreshSeconds;
    if (Body->IsSummoner())
    {
        PositionSummoner(*Body, *Hero);
        return;
    }
    const bool bHeavyRole = !UsesMeleeSwipe(Body->Definition->Role);
    if (bHeavyRole && Body->GetAttackComponent()->ShouldHoldPosition(*Hero))
    {
        PauseApproach();
        return;
    }

    const FVector TargetPosition = Hero->GetActorLocation();
    const bool bChargerTooClose = Body->Definition->Role == EGirlSaviorEnemyRole::Charger
        && FVector::DistSquared2D(Body->GetActorLocation(), TargetPosition)
            < FMath::Square(Body->Definition->Charger.MinRange);
    const EPathFollowingStatus::Type Status = GetMoveStatus();
    const UPathFollowingComponent* PathFollowing = GetPathFollowingComponent();
    if (Status == EPathFollowingStatus::Moving
        && (bFollowingPosition || !bChargerTooClose)
        && FVector::DistSquared2D(TargetPosition, LastTargetPosition) < FMath::Square(GoalMoveThreshold)
        && IsPathAdmissible(*Body, PathFollowing->GetPath(), static_cast<int32>(PathFollowing->GetNextPathIndex()))
        && (!bFollowingThreatPosition || Body->GetAttackComponent()->CanThreatenFrom(
            LastRequestedGoal + FVector(0, 0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), *Hero)))
    {
        return;
    }

    FVector Goal = TargetPosition;
    bool bCanThreaten = false;
    const bool bPositioning = bHeavyRole && FindThreatPosition(*Body, *Hero, Goal, bCanThreaten);
    if (!bPositioning && bChargerTooClose)
    {
        PauseApproach();
        return;
    }

    // Heavy enemies without a usable angle keep approaching on navmesh until the view permits a fresh admission.
    const float ChaseAcceptance = Body->Definition->Role == EGirlSaviorEnemyRole::Shooter ? 35.f : 25.f;
    const float Acceptance = bPositioning ? ThreatPositionAcceptance : ChaseAcceptance;
    bool bStartedMove = false;
    if (bStonebreaker)
    {
        auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
        FNavLocation ChaseFloor;
        if (bPositioning || (Navigation && Navigation->ProjectPointToNavigation(Hero->GetNavAgentLocation(), ChaseFloor,
            FVector(60, 60, 35), &GetNavAgentPropertiesRef())))
        {
            const FVector FloorGoal = bPositioning ? Goal : ChaseFloor.Location;
            bStartedMove = TryStartStonebreakerMove(*Body, MakeApproachRequest(FloorGoal, Acceptance, true));
        }
    }
    else
    {
        FNavPathSharedPtr Path;
        const FPathFollowingRequestResult Result = MoveTo(MakeApproachRequest(Goal, Acceptance, bPositioning), &Path);
        bStartedMove = Result.Code == EPathFollowingRequestResult::RequestSuccessful && IsPathAdmissible(*Body, Path, 0);
    }
    if (bStartedMove)
    {
        LastRequestedGoal = Goal;
        LastTargetPosition = TargetPosition;
        bFollowingPosition = bPositioning;
        bFollowingThreatPosition = bCanThreaten;
    }
    else
    {
        PauseApproach();
    }
}
