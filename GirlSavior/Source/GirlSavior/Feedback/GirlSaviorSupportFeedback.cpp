#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/LineBatchComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "GameFramework/PlayerController.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportRun.h"

namespace
{
using EVisual = EGirlSaviorSupportVisual;
constexpr int32 MaxTransientSupportCues = 16;
constexpr double SlowFadeSeconds = 0.12;

void DestroyVisual(TWeakObjectPtr<UNiagaraComponent>& Component)
{
    if (auto* Active = Component.Get())
    {
        Active->DestroyComponent();
    }
    Component.Reset();
}

FTransform BeamTransform(const FVector& Start, const FVector& End)
{
    const FVector Segment = End - Start;
    return FTransform(Segment.Rotation(), Start, FVector(FMath::Max(Segment.Length() / 100., 0.01), 1., 1.));
}
}

UNiagaraComponent* AGirlSaviorCombatFeedbackPresenter::SpawnSupportVisual(EVisual Visual, const FTransform& Transform)
{
    UNiagaraSystem* System = SupportSystems.FindRef(Visual);
    if (!System)
    {
        if (!MissingSupportSystems.Contains(Visual))
        {
            MissingSupportSystems.Add(Visual);
            UE_LOG(LogTemp, Warning, TEXT("Support Niagara system is missing for %s"), *UEnum::GetValueAsString(Visual));
        }
        return nullptr;
    }
    auto* Component = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, Transform.GetLocation(),
        Transform.Rotator(), Transform.GetScale3D(), false, false, ENCPoolMethod::None, false);
    if (Component)
    {
        const bool bBeam = Visual == EVisual::ChainLightning || Visual == EVisual::RuneTurretShot;
        Component->SetSystemFixedBounds(bBeam
            ? FBox(FVector(-8, -24, -10), FVector(108, 24, 10))
            : FBox(FVector(-55, -55, -12), FVector(55, 55, 48)));
        Component->Activate(true);
        ++SupportVisualCounts.FindOrAdd(Visual);
    }
    return Component;
}

void AGirlSaviorCombatFeedbackPresenter::QueueSupportBurst(EVisual Visual, const FTransform& Transform,
    double StartsAt, double Duration)
{
    if (SupportBursts.Num() < MaxTransientSupportCues)
    {
        SupportBursts.Add({Visual, Transform, StartsAt, StartsAt + Duration, {}});
    }
}

void AGirlSaviorCombatFeedbackPresenter::UpdateSupportAttachment(TWeakObjectPtr<UNiagaraComponent>& Component,
    EVisual Visual, const FTransform& Transform)
{
    if (auto* Existing = Component.Get())
    {
        Existing->SetWorldTransform(Transform);
    }
    else
    {
        Component = SpawnSupportVisual(Visual, Transform);
    }
}

void AGirlSaviorCombatFeedbackPresenter::HandleSupportCue(const FGirlSaviorSupportCue& Cue)
{
    const double Now = GetWorld()->GetTimeSeconds();
    switch (Cue.Kind)
    {
    case EGirlSaviorSupportCue::SlowStarted:
        if (auto* Target = Cast<AGirlSaviorEnemyCharacter>(Cue.Target.Get()); Target && IsValid(Encounter)
            && Target->GetDamageReceiver()->IsAlive() && Encounter->GetLivingEnemies().Contains(Target))
        {
            SlowedSupportTargets.FindOrAdd(Target).FadeEndsAt = 0.0;
        }
        break;
    case EGirlSaviorSupportCue::SlowEnded:
        if (auto* Visual = SlowedSupportTargets.Find(Cue.Target))
        {
            if (Cue.SlowEndReason == EGirlSaviorSlowEndReason::Expired && Visual->Component.IsValid())
            {
                Visual->FadeEndsAt = Now + SlowFadeSeconds;
            }
            else
            {
                DestroyVisual(Visual->Component);
                SlowedSupportTargets.Remove(Cue.Target);
            }
        }
        break;
    case EGirlSaviorSupportCue::LightningSegment:
        QueueSupportBurst(EVisual::ChainLightning, BeamTransform(Cue.Origin, Cue.Contact),
            Now + 0.03 * Cue.SegmentIndex, 0.21);
        break;
    case EGirlSaviorSupportCue::TurretShot:
        if (!PlayRuneTurretPropShot(Cue, Now))
        {
            QueueSupportBurst(EVisual::RuneTurretShot, BeamTransform(Cue.Origin, Cue.Contact), Now, 0.13);
        }
        PlayCue(EGirlSaviorFeedbackCue::TurretShot, RuneTurretShotSound, Cue.Origin);
        break;
    case EGirlSaviorSupportCue::BarrierChanged:
        LastBarrierChangeAt = Now;
        break;
    case EGirlSaviorSupportCue::BarrierRefilled:
        BarrierRefilledAt = Now;
        break;
    case EGirlSaviorSupportCue::TurretStarted:
    case EGirlSaviorSupportCue::TurretEnded:
    case EGirlSaviorSupportCue::SealStarted:
    case EGirlSaviorSupportCue::SealEnded:
        break;
    }
}

void AGirlSaviorCombatFeedbackPresenter::RemoveSlowSupportVisual(AGirlSaviorEnemyCharacter* Enemy)
{
    FSlowSupportVisual Visual;
    if (Enemy && SlowedSupportTargets.RemoveAndCopyValue(Enemy, Visual))
    {
        DestroyVisual(Visual.Component);
    }
}

void AGirlSaviorCombatFeedbackPresenter::ClearSupportVisuals()
{
    for (auto& Burst : SupportBursts)
    {
        DestroyVisual(Burst.Component);
    }
    SupportBursts.Reset();
    for (auto& Entry : SlowedSupportTargets)
    {
        DestroyVisual(Entry.Value.Component);
    }
    SlowedSupportTargets.Reset();
    bSeededSlowSupportVisuals = false;
    ClearIdaSupportProps();
    DestroyVisual(TurretVisual);
    ClearBarrierVisual();
    DestroyVisual(SealVisual);
}

void AGirlSaviorCombatFeedbackPresenter::ClearBarrierVisual()
{
    DestroyVisual(BarrierVisual);
    bDepletedBarrierVisual = false;
    LastBarrierChangeAt = -1.0;
    BarrierRefilledAt = -1.0;
}

void AGirlSaviorCombatFeedbackPresenter::SetSupportVisualsVisible(bool bVisible)
{
    const auto SetVisible = [bVisible](const TWeakObjectPtr<UNiagaraComponent>& Component)
    {
        if (auto* Effect = Component.Get())
        {
            Effect->SetVisibility(bVisible);
        }
    };
    for (const auto& Burst : SupportBursts)
    {
        SetVisible(Burst.Component);
    }
    for (const auto& Entry : SlowedSupportTargets)
    {
        SetVisible(Entry.Value.Component);
    }
    SetIdaSupportPropsVisible(bVisible);
    SetVisible(TurretVisual);
    SetVisible(BarrierVisual);
    SetVisible(SealVisual);
}

void AGirlSaviorCombatFeedbackPresenter::UpdateSupportVisuals(double Now)
{
    if (!IsValid(Encounter) || Encounter->GetRunState() == EGirlSaviorRunState::ExtractionSavePending)
    {
        return;
    }
    const auto State = Encounter->GetRunState();
    if (State != EGirlSaviorRunState::Waiting && State != EGirlSaviorRunState::Active)
    {
        return;
    }
    const auto* Support = Encounter->GetSupportRun();
    if (!Hero.IsValid() || !Support || !Support->IsAttached())
    {
        ClearSupportVisuals();
        return;
    }
    if (!bSeededSlowSupportVisuals)
    {
        TArray<TWeakObjectPtr<AGirlSaviorEnemyCharacter>> SlowedEnemies;
        Support->GetSlowedEnemies(SlowedEnemies);
        for (const auto& Enemy : SlowedEnemies)
        {
            if (auto* Target = Enemy.Get())
            {
                SlowedSupportTargets.FindOrAdd(Target);
            }
        }
        bSeededSlowSupportVisuals = true;
    }
    SupportBursts.RemoveAllSwap([Now](FSupportBurst& Burst)
    {
        if (Burst.EndsAt > Now)
        {
            return false;
        }
        DestroyVisual(Burst.Component);
        return true;
    }, EAllowShrinking::No);
    for (auto& Burst : SupportBursts)
    {
        if (Burst.StartsAt <= Now && !Burst.Component.IsValid())
        {
            Burst.Component = SpawnSupportVisual(Burst.Visual, Burst.Transform);
        }
    }
    for (auto It = SlowedSupportTargets.CreateIterator(); It; ++It)
    {
        const auto* Enemy = Cast<ACharacter>(It.Key().Get());
        auto& Visual = It.Value();
        if (!Enemy || (Visual.FadeEndsAt > 0.0 && Now >= Visual.FadeEndsAt))
        {
            DestroyVisual(Visual.Component);
            It.RemoveCurrent();
            continue;
        }
        const auto* Capsule = Enemy->GetCapsuleComponent();
        const FVector Feet = Capsule->GetComponentLocation() - FVector(0, 0, Capsule->GetScaledCapsuleHalfHeight() - 6);
        const double Scale = Visual.FadeEndsAt > 0.0
            ? FMath::Clamp((Visual.FadeEndsAt - Now) / SlowFadeSeconds, 0.05, 1.0) : 1.0;
        UpdateSupportAttachment(Visual.Component, EVisual::StaticTrace,
            FTransform(FRotator(0, FMath::Fmod(Now * 75., 360.), 0), Feet, FVector(Scale)));
    }
    const auto* DeployedTurret = Support->GetAbilities().FindByPredicate([](const auto& Ability)
    {
        return Ability.TurretOrigin.IsSet();
    });
    const TOptional<FVector> TurretFloor = DeployedTurret ? DeployedTurret->TurretOrigin : TOptional<FVector>();
    const bool bHasTurretProp = UpdateIdaSupportProps(TurretFloor, Now);
    if (TurretFloor.IsSet() && !bHasTurretProp)
    {
        const FVector Floor = TurretFloor.GetValue();
        UpdateSupportAttachment(TurretVisual, EVisual::RuneTurret, FTransform(Floor + FVector(0, 0, 5)));
    }
    else
    {
        DestroyVisual(TurretVisual);
    }
    const auto* Capsule = Hero->GetCapsuleComponent();
    const auto* Receiver = Hero->GetDamageReceiver();
    const FVector Center = Capsule->GetComponentLocation();
    const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    if (Receiver->GetSupportBarrierCapacity() > 0.0)
    {
        const bool bDepleted = Receiver->GetSupportBarrier() <= 0.0;
        if (bDepleted != bDepletedBarrierVisual)
        {
            DestroyVisual(BarrierVisual);
            bDepletedBarrierVisual = bDepleted;
        }
        const FVector Feet = Center - FVector(0, 0, HalfHeight - 7);
        const double Pulse = FMath::Clamp(1.0 - (Now - FMath::Max(LastBarrierChangeAt, BarrierRefilledAt)) / 0.30, 0.0, 1.0);
        UpdateSupportAttachment(BarrierVisual, bDepleted ? EVisual::TravelersBarrierDepleted : EVisual::TravelersBarrier,
            FTransform(FQuat::Identity, Feet, FVector(1. + Pulse * 0.15)));
    }
    else
    {
        DestroyVisual(BarrierVisual);
    }
    if (Support->GetAbilities().ContainsByPredicate([Now](const auto& Slot)
    {
        return Slot.Active && Slot.Active->AbilityId == FName(TEXT("GuardianSeal")) && Slot.ActiveEndsAt > Now;
    }))
    {
        const FVector Mark = Center + FVector(0, 0, HalfHeight + 22);
        UpdateSupportAttachment(SealVisual, EVisual::GuardianSeal,
            FTransform(FRotator(0, FMath::Fmod(Now * 38., 360.), 0), Mark));
    }
    else
    {
        DestroyVisual(SealVisual);
    }
}

void AGirlSaviorCombatFeedbackPresenter::AppendSupportReadability(double Now,
    TArray<FBatchedLine, TInlineAllocator<80>>& Batch) const
{
    if (!IsValid(Encounter) || Encounter->GetRunState() == EGirlSaviorRunState::ExtractionSavePending)
    {
        return;
    }
    const FLinearColor Violet(0.49f, 0.26f, 0.84f);
    const FLinearColor Bronze(0.77f, 0.40f, 0.14f);
    const FLinearColor Cyan(0.18f, 0.61f, 0.69f);
    const auto Stroke = [&Batch](const FVector& A, const FVector& B, const FLinearColor& Color, float Width = 2.0f)
    {
        // An opaque contour remains visible over the base Torch's bright floor.
        Batch.Emplace(A, B, FLinearColor(0.075f, 0.05f, 0.105f), 0.f, Width + 1.4f, SDPG_World);
        Batch.Emplace(A + FVector(0, 0, 0.25), B + FVector(0, 0, 0.25), Color, 0.f, Width, SDPG_World);
    };
    const auto Polygon = [&Stroke](const FVector& Center, double Radius, int32 Sides, const FLinearColor& Color, bool bOpen = false)
    {
        for (int32 Index = 0; Index < Sides; ++Index)
        {
            if (bOpen && Index % (Sides / 2) >= 2)
            {
                continue;
            }
            const double A = Index * UE_TWO_PI / Sides;
            const double B = (Index + 1) * UE_TWO_PI / Sides;
            Stroke(Center + FVector(FMath::Cos(A), FMath::Sin(A), 0) * Radius,
                Center + FVector(FMath::Cos(B), FMath::Sin(B), 0) * Radius, Color);
        }
    };
    for (const auto& Burst : SupportBursts)
    {
        if (Now < Burst.StartsAt || Now >= Burst.EndsAt)
        {
            continue;
        }
        const auto Point = [&Burst](const FVector& Local) { return Burst.Transform.TransformPosition(Local); };
        if (Burst.Visual == EVisual::ChainLightning)
        {
            const FVector Kinks[] = {{0, 0, 0}, {22, 7, 2}, {40, -8, 0}, {60, 9, 4}, {81, -5, 1}, {100, 0, 0}};
            for (int32 Index = 1; Index < UE_ARRAY_COUNT(Kinks); ++Index)
            {
                Stroke(Point(Kinks[Index - 1]), Point(Kinks[Index]), Violet, 2.4f);
            }
            const FVector Contact = Point(FVector(100, 0, 0));
            const double SparkSize = 11.0 * FMath::Clamp(1.0 - (Now - Burst.StartsAt) / 0.12, 0.0, 1.0);
            if (SparkSize > 0.0)
            {
                const FVector Right = Burst.Transform.GetRotation().GetRightVector();
                Stroke(Contact - Right * SparkSize, Contact + Right * SparkSize, Violet, 2.0f);
                Stroke(Contact - FVector::UpVector * SparkSize, Contact + FVector::UpVector * SparkSize, Violet, 2.0f);
            }
        }
        else if (Burst.Visual == EVisual::RuneTurretShot)
        {
            Stroke(Point(FVector::ZeroVector), Point(FVector(100, 0, 0)), Bronze);
        }
        else if (Burst.Visual == EVisual::MechanismOverdrive)
        {
            for (int32 Tooth = -1; Tooth <= 1; ++Tooth)
            {
                Stroke(Point(FVector(8, Tooth * 4, 0)), Point(FVector(18, Tooth * 9, 0)), Bronze);
            }
        }
    }
    for (const auto& Entry : SlowedSupportTargets)
    {
        if (const auto* Visual = Entry.Value.Component.Get())
        {
            const auto Transform = Visual->GetComponentTransform();
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const double Angle = Index * UE_TWO_PI / 3.;
                const FVector Base(FMath::Cos(Angle) * 28, FMath::Sin(Angle) * 28, 0);
                Stroke(Transform.TransformPosition(Base), Transform.TransformPosition(Base * 0.75 + FVector(0, 0, 12)), Violet);
                Stroke(Transform.TransformPosition(Base * 0.75 + FVector(0, 0, 12)),
                    Transform.TransformPosition(Base + FVector(0, 0, 24)), Violet);
            }
        }
    }
    if (const auto* Visual = TurretVisual.Get())
    {
        const FVector Floor = Visual->GetComponentLocation();
        Polygon(Floor + FVector(0, 0, 40), 11., 4, Bronze);
        for (int32 Index = 0; Index < 3; ++Index)
        {
            const double Angle = Index * UE_TWO_PI / 3.;
            Stroke(Floor + FVector(FMath::Cos(Angle) * 23, FMath::Sin(Angle) * 23, 8),
                Floor + FVector(0, 0, 40), Bronze);
        }
    }
    if (const auto* Visual = BarrierVisual.Get())
    {
        Polygon(Visual->GetComponentLocation(), 38. * Visual->GetComponentScale().X, 12,
            bDepletedBarrierVisual ? Bronze : Cyan, bDepletedBarrierVisual);
    }
    if (const auto* Visual = SealVisual.Get())
    {
        FRotator ViewRotation = FRotator::ZeroRotator;
        if (const auto* Controller = Cast<APlayerController>(Hero.IsValid() ? Hero->GetController() : nullptr))
        {
            FVector ViewOrigin;
            Controller->GetPlayerViewPoint(ViewOrigin, ViewRotation);
        }
        const FVector Center = Visual->GetComponentLocation();
        const FVector Right = ViewRotation.Quaternion().GetRightVector() * 15.0;
        const FVector Up = FVector::UpVector * 22.0;
        const FVector Corners[] = {Center + Up, Center + Right, Center - Up, Center - Right};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Corners); ++Index)
        {
            Stroke(Corners[Index], Corners[(Index + 1) % UE_ARRAY_COUNT(Corners)], Bronze);
        }
    }
}
