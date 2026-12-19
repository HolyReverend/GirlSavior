#include "Enemies/GirlSaviorEnemyCharacter.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/CapsuleComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/World.h"

namespace
{
// The swept floor footprint is a rounded rectangle. Test both straight bands and the four end corners.
bool FindSeamContact(FVector Start, FVector End, double HalfLength, double Radius, FVector& Contact)
{
    const FVector Delta = End - Start;
    double First = 2.;
    auto Band = [&](double X, double Y)
    {
        const FVector Extent(X,Y,24);
        double Enter = 0., Leave = 1.;
        for (int32 I = 0; I < 3; ++I)
        {
            if (FMath::IsNearlyZero(Delta[I]))
            {
                if (FMath::Abs(Start[I]) > Extent[I]) { return; }
                continue;
            }
            double A = (-Extent[I] - Start[I]) / Delta[I], B = (Extent[I] - Start[I]) / Delta[I];
            if (A > B) { Swap(A,B); }
            Enter = FMath::Max(Enter,A);
            Leave = FMath::Min(Leave,B);
        }
        if (Enter <= Leave) { First = FMath::Min(First, Enter); }
    };
    Band(HalfLength + Radius, 50);
    Band(HalfLength, 50 + Radius);
    for (double X : {-HalfLength, HalfLength})
    {
        for (double Y : {-50., 50.})
        {
            const FVector Offset = Start - FVector(X,Y,Start.Z);
            const double A = Delta.SizeSquared2D(), B = Offset.Dot(Delta), C = Offset.SizeSquared2D() - Radius * Radius;
            const double D = B * B - A * C;
            if (D < 0 || (C > 0 && A <= UE_DOUBLE_SMALL_NUMBER)) { continue; }
            const double T = C <= 0 ? 0. : (-B - FMath::Sqrt(D)) / A;
            if (T >= 0 && T <= 1 && FMath::Abs(Start.Z + T * Delta.Z) <= 24) { First = FMath::Min(First,T); }
        }
    }
    if (First > 1.) { return false; }
    const FVector Point = Start + First * Delta;
    Contact = FVector(FMath::Clamp(Point.X, -HalfLength, HalfLength), FMath::Clamp(Point.Y,-50.,50.), 0);
    return true;
}
}

bool AGirlSaviorEnemyCharacter::IsRiftWeaver() const
{
    return Definition && Definition->Role == EGirlSaviorEnemyRole::RiftWeaver;
}

void AGirlSaviorEnemyCharacter::ClearSeam()
{
    if (SeamAttackId && Encounter) { Encounter->ReleaseDangerousAttack(SeamAttackId, *this); }
    SeamAttackId = 0;
    bSeamWarning = bSeamActive = false;
    SeamRemaining = 0;
}

void AGirlSaviorEnemyCharacter::CancelRiftActions()
{
    if (bRiftStepping)
    {
        NextRiftStepAt = GetWorld()->GetTimeSeconds() + 7.;
        RiftRecoveryEnd = GetWorld()->GetTimeSeconds() + .7;
    }
    bRiftStepping = false;
    ClearSeam();
    RiftContactTime = -10;
    RiftPhaseRemaining = RiftRecoveryRemaining = 0;
    RefreshRiftWeaverVisuals();
}

bool AGirlSaviorEnemyCharacter::HasRiftSight(const FVector& Target) const
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RiftSight), false, this);
    Query.AddIgnoredActor(Encounter->GetHero());
    return !GetWorld()->LineTraceTestByChannel(GetActorLocation(), Target, ECC_Visibility, Query)
        && Encounter->CanTraverseCombatSegment(GetActorLocation(), Target, 0);
}

bool AGirlSaviorEnemyCharacter::CanUseRiftExit(const FVector& Center) const
{
    const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
    const float Height = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Feet = Center - FVector(0,0,Height);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RiftExit), false, this);
    FHitResult Floor;
    return IsStonebreakerCapsuleInArena(Center)
        && !Encounter->CrossesSafeAreaWithCapsule(Center, Center, Radius, Height)
        && Encounter->IsRitualVisible(Center, Height)
        && !GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn,
            FCollisionShape::MakeCapsule(Radius, Height), Query)
        && GetWorld()->LineTraceSingleByChannel(Floor, Feet + FVector(0,0,5), Feet - FVector(0,0,8), ECC_Pawn, Query)
        && Floor.ImpactNormal.Z > .8;
}

bool AGirlSaviorEnemyCharacter::ClipSeam()
{
    // Sweep from the original lock, never from the midpoint of a shortened strip.
    const double Offset = FVector::DotProduct(SeamCenter - SeamOrigin, SeamAxis);
    const FQuat Rotation = SeamAxis.Rotation().Quaternion();
    const FVector Start = SeamOrigin + FVector(0,0,30);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(AbyssSeam), false, this);
    FCollisionResponseParams Responses;
    Responses.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
    auto Reach = [&](double Sign)
    {
        const double Limit = SeamHalfLength + Sign * Offset;
        FHitResult Hit;
        if (GetWorld()->SweepSingleByChannel(Hit, Start, Start + Sign * Limit * SeamAxis, Rotation,
            ECC_Pawn, FCollisionShape::MakeBox(FVector(.5,50,24)), Query, Responses))
        {
            return Hit.bStartPenetrating ? -1. : double(Hit.Distance);
        }
        return Limit;
    };
    const double Left = Reach(-1), Right = Reach(1);
    if (Left < 0 || Right < 0 || Left + Right < 1.) { return false; }
    SeamCenter = SeamOrigin + SeamAxis * ((Right - Left) * .5);
    SeamHalfLength = (Right + Left) * .5;
    return true;
}

bool AGirlSaviorEnemyCharacter::UpdateRiftActions(AGirlSaviorCharacter& Hero, double Now)
{
    const FVector Target = Hero.GetActorLocation();
    const FVector Feet = Target - FVector(0,0,Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    const FVector TowardHero = (Target - GetActorLocation()).GetSafeNormal2D();
    const double Range = FVector::Dist2D(Target, GetActorLocation());
    auto Visible = [&]()
    {
        return Encounter->IsStraightWarningVisible(SeamCenter - SeamAxis * SeamHalfLength,
            SeamCenter + SeamAxis * SeamHalfLength, 50);
    };
    if ((bSeamWarning || bSeamActive) && !ClipSeam()) { ClearSeam(); }
    if (bSeamWarning && Now >= RiftPhaseEnd)
    {
        if (!Visible()) { ClearSeam(); }
        else
        {
            bSeamWarning = false;
            bSeamActive = true;
            LastSeamFeet = Feet;
            SeamEnd = Now + 2.;
            NextSeamAt = Now + 6.;
            RiftRecoveryEnd = Now + .8;
        }
    }
    if (bSeamActive)
    {
        // Sweep the hero's floor footprint, including the last fraction before expiry.
        const double Delta = GetWorld()->GetDeltaSeconds();
        const double Alpha = Delta > 0 ? FMath::Clamp(1. + (SeamEnd - Now) / Delta, 0., 1.) : 1.;
        const FQuat Basis = SeamAxis.Rotation().Quaternion();
        const FVector A = Basis.UnrotateVector(LastSeamFeet - SeamCenter);
        const FVector B = Basis.UnrotateVector(FMath::Lerp(LastSeamFeet, Feet, Alpha) - SeamCenter);
        const double Radius = Hero.GetCapsuleComponent()->GetScaledCapsuleRadius();
        FVector Local;
        if (FindSeamContact(A, B, SeamHalfLength, Radius, Local))
        {
            RiftContactPoint = SeamCenter + Basis.RotateVector(Local);
            RiftContactTime = Now;
            FGirlSaviorDamageSpec Spec;
            Spec.Delivery = EGirlSaviorDamageDelivery::FloorHazard;
            Spec.Magical = 16;
            Spec.SourceFaction = EGirlSaviorFaction::Enemy;
            Spec.SourceId = TEXT("Enemy.RiftWeaver.AbyssSeam");
            Spec.Cause = NSLOCTEXT("GirlSaviorCombat", "AbyssSeam", "Шов Бездны");
            Spec.Instigator = this;
            Spec.Causer = this;
            Spec.AttackId = SeamAttackId;
            Spec.Origin = SeamCenter;
            Spec.Contact = RiftContactPoint;
            Spec.ContactNormal = FVector::UpVector;
            Spec.bHasContact = true;
            ClearSeam();
            Hero.GetDamageReceiver()->ResolveDamage(Spec);
            if (!Encounter->CanEnemyEngage(*this)) { CancelRiftActions(); return true; }
        }
        LastSeamFeet = Feet;
        if (Now >= SeamEnd) { ClearSeam(); }
    }
    if (bRiftStepping && Now >= RiftPhaseEnd)
    {
        if (CanUseRiftExit(RiftExit))
        {
            SetActorLocation(RiftExit, false, nullptr, ETeleportType::TeleportPhysics);
            SetActorRotation((Target - RiftExit).GetSafeNormal2D().Rotation());
        }
        bRiftStepping = false;
        NextRiftStepAt = Now + 7.;
        RiftRecoveryEnd = Now + .7;
    }
    const bool bReady = !bRiftStepping && !bSeamWarning && Now >= RiftRecoveryEnd;
    const bool bSight = bReady && Range <= 800 && HasRiftSight(Target);
    if (bReady && Range < 300 && Now >= NextRiftStepAt)
    {
        double Best = Range;
        for (const FVector& Offset : RiftExitOffsets)
        {
            const FVector Candidate = StonebreakerHomeTransform.GetLocation() + Offset;
            const double Travel = FVector::Dist2D(Candidate, GetActorLocation());
            const double Distance = FVector::Dist2D(Candidate, Target);
            if (Travel >= 200 && Travel <= 400 && Distance > Best && CanUseRiftExit(Candidate))
            {
                RiftExit = Candidate;
                Best = Distance;
                bRiftStepping = true;
            }
        }
        if (bRiftStepping) { RiftPhaseEnd = Now + .6; }
    }
    else if (bSight && Range >= 300 && Now >= NextSeamAt && !Encounter->HasDangerousAttack())
    {
        SeamCenter = SeamOrigin = Feet;
        SeamHalfLength = 225;
        SeamAxis = FVector::CrossProduct(FVector::UpVector, TowardHero);
        if (ClipSeam() && Visible())
        {
            const int64 Id = Encounter->AllocateAttackId();
            if (Encounter->TryAcquireDangerousAttack(Id, *this))
            {
                SeamAttackId = Id;
                bSeamWarning = true;
                RiftPhaseEnd = Now + .9;
            }
        }
    }
    if (bReady) { SetActorRotation(TowardHero.Rotation()); }
    RiftRecoveryRemaining = FMath::Max(0., RiftRecoveryEnd - Now);
    RiftPhaseRemaining = bRiftStepping || bSeamWarning ? RiftPhaseEnd - Now : 0.;
    SeamRemaining = bSeamActive ? SeamEnd - Now : 0.;
    RefreshRiftWeaverVisuals();
    return bRiftStepping || bSeamWarning || RiftRecoveryRemaining > 0 || (bSight && Range >= 500);
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiftSeamContactTest, "GirlSavior.Enemies.RiftWeaver.FloorContact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRiftSeamContactTest::RunTest(const FString&)
{
    FVector Hit;
    TestTrue(TEXT("Dash crosses both edges"), FindSeamContact({0,-210,0},{0,210,0},225,34,Hit));
    TestTrue(TEXT("Nearest edge"), Hit.Equals({0,-50,0}));
    TestTrue(TEXT("Standing in the strip"), FindSeamContact({0,0,0},{0,0,0},225,34,Hit));
    TestFalse(TEXT("Beyond clipped end"), FindSeamContact({151,-200,0},{151,200,0},115,34,Hit));
    TestFalse(TEXT("Round corner clearance"), FindSeamContact({250,75,0},{270,90,0},225,34,Hit));
    TestTrue(TEXT("Glancing contact"), FindSeamContact({249,80,0},{249,60,0},225,34,Hit));
    TestFalse(TEXT("Other floor"), FindSeamContact({0,-210,100},{0,210,100},225,34,Hit));
    return true;
}
#endif
