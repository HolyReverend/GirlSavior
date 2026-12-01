#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportRun.h"
#include "Weapons/GirlSaviorFirearm.h"

namespace
{
using EVisual = EGirlSaviorSupportVisual;
const FName OverdriveId(TEXT("MechanismOverdrive"));
constexpr double PistonCycleSeconds = 0.095;
constexpr double TurretKickSeconds = 0.09;
constexpr double TurretFlightSeconds = 0.085;
constexpr double TurretImpactSeconds = 0.045;
constexpr int32 MaxTurretRounds = 8;
constexpr double TurretBarrelLengthCm = 28.;
const FVector TurretBoreAboveFloorCm(0., 0., 45.);
const FRotator CylinderAlongX(90., 0., 0.);
const FLinearColor RoundAccent(0.82f, 0.62f, 0.36f);
const FLinearColor RoundContour(0.07f, 0.045f, 0.03f);

void DestroyProp(TObjectPtr<UStaticMeshComponent>& Prop)
{
    if (IsValid(Prop))
    {
        Prop->DestroyComponent();
    }
    Prop = nullptr;
}

FVector UnscaledWeaponLocalOffset(const UStaticMeshComponent& WeaponMesh, const FVector& OffsetCm)
{
    const FVector MountWorld = WeaponMesh.GetComponentLocation() + WeaponMesh.GetComponentQuat().RotateVector(OffsetCm);
    return WeaponMesh.GetComponentTransform().InverseTransformPosition(MountWorld);
}
}

UStaticMeshComponent* AGirlSaviorCombatFeedbackPresenter::SpawnIdaProp(UStaticMesh* Mesh, USceneComponent& Parent,
    const FVector& Scale, bool bUseAccentMaterial)
{
    if (!IsValid(Mesh))
    {
        return nullptr;
    }
    auto* Prop = NewObject<UStaticMeshComponent>(this);
    Prop->SetMobility(EComponentMobility::Movable);
    Prop->SetCollisionProfileName(TEXT("NoCollision"));
    Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Prop->SetGenerateOverlapEvents(false);
    Prop->SetCanEverAffectNavigation(false);
    Prop->SetCastShadow(false);
    Prop->SetStaticMesh(Mesh);
    if (bUseAccentMaterial && IdaPropAccentMaterial)
    {
        Prop->SetMaterial(0, IdaPropAccentMaterial);
    }
    Prop->SetupAttachment(&Parent);
    Prop->SetAbsolute(false, false, true);
    Prop->SetRelativeScale3D(Scale);
    Prop->SetVisibility(bIdaSupportPropsVisible);
    Prop->RegisterComponent();
    return Prop;
}

bool AGirlSaviorCombatFeedbackPresenter::CanPresentOverdrive() const
{
    const auto* Run = IsValid(Encounter) ? Encounter->GetSupportRun() : nullptr;
    return Hero.IsValid() && IsValid(Weapon) && Weapon->IsVisible() && Run && Run->IsAttached()
        && (Encounter->GetRunState() == EGirlSaviorRunState::Waiting || Encounter->GetRunState() == EGirlSaviorRunState::Active)
        && Run->GetAbilities().ContainsByPredicate([](const auto& Slot)
        {
            return Slot.Passive && Slot.Passive->AbilityId == OverdriveId;
        });
}

void AGirlSaviorCombatFeedbackPresenter::UpdateIdaAccelerator(double Now)
{
    if (IsValid(Encounter) && Encounter->GetRunState() == EGirlSaviorRunState::ExtractionSavePending)
    {
        return;
    }
    const FVector* Mount = nullptr;
    if (CanPresentOverdrive() && IdaPropBoxMesh && IdaPropCylinderMesh)
    {
        const auto* Fire = Hero->GetFireComponent();
        Mount = IdaOverdriveWeaponOffsetsCm.Find(Fire->GetWeaponSlotId(Fire->GetActiveWeaponSlot()));
    }
    if (!Mount)
    {
        ClearIdaAccelerator();
        return;
    }
    if (!IsValid(IdaAcceleratorBody) || !IsValid(IdaAcceleratorPiston))
    {
        ClearIdaAccelerator();
        IdaAcceleratorBody = SpawnIdaProp(IdaPropBoxMesh, *Weapon, FVector(0.23, 0.10, 0.13));
        IdaAcceleratorPiston = SpawnIdaProp(IdaPropCylinderMesh, *Weapon, FVector(0.075, 0.075, 0.20), true);
        IdaAcceleratorPiston->SetRelativeRotation(CylinderAlongX);
    }
    const double Age = (Now - LastOverdrivePistonAt) / PistonCycleSeconds;
    const double StrokeCm = LastOverdrivePistonAt >= 0. && Age >= 0. && Age < 1.
        ? 7. * (Age < 0.28 ? 1. : (1. - Age) / 0.72) : 0.;
    const FVector PistonOffsetCm(3. - StrokeCm, 0., 7.);
    IdaAcceleratorBody->SetRelativeLocation(UnscaledWeaponLocalOffset(*Weapon, *Mount));
    IdaAcceleratorPiston->SetRelativeLocation(UnscaledWeaponLocalOffset(*Weapon, *Mount + PistonOffsetCm));
}

void AGirlSaviorCombatFeedbackPresenter::PlayIdaOverdriveShot(const FGirlSaviorWeaponShotCue& Cue,
    const FVector& WeaponMuzzle, double Now)
{
    if (!CanPresentOverdrive() || Cue.ShotGroupId <= LastOverdriveShotGroup)
    {
        return;
    }
    const auto* Fire = Hero->GetFireComponent();
    if (Fire->GetWeaponSlotId(Fire->GetActiveWeaponSlot()) != Cue.WeaponId)
    {
        return;
    }
    LastOverdriveShotGroup = Cue.ShotGroupId;
    LastOverdrivePistonAt = Now;
    UpdateIdaAccelerator(Now);

    if (Now >= LastOverdriveCue + 0.25)
    {
        LastOverdriveCue = Now;
        const FVector SteamLocation = IdaAcceleratorBody
            ? IdaAcceleratorBody->GetComponentLocation() + FVector(0., 0., 9.) : WeaponMuzzle;
        QueueSupportBurst(EVisual::MechanismOverdrive, FTransform(Cue.AimDirection.Rotation(), SteamLocation), Now, 0.10);
    }
}

bool AGirlSaviorCombatFeedbackPresenter::UpdateIdaSupportProps(const TOptional<FVector>& TurretFloor, double Now)
{
    UpdateIdaAccelerator(Now);
    auto* CurrentRoom = Encounter->GetPhysicalHeroRoom();
    if (RuneTurretPropRoom.Get() != CurrentRoom)
    {
        ClearRuneTurretAssembly();
        ClearTurretRounds();
        RuneTurretPropRoom = CurrentRoom;
    }
    UpdateTurretRounds(Now);
    if (!CurrentRoom || !IdaPropBoxMesh || !IdaPropCylinderMesh)
    {
        return false;
    }
    if (!TurretFloor.IsSet())
    {
        if (LastTurretPropShotAt < 0. || Now >= LastTurretPropShotAt + TurretKickSeconds)
        {
            ClearRuneTurretAssembly();
            return false;
        }
        return IsValid(RuneTurretBase);
    }
    if (!IsValid(RuneTurretBase))
    {
        RuneTurretBase = SpawnIdaProp(IdaPropCylinderMesh, *GetRootComponent(), FVector(0.49, 0.49, 0.37));
        RuneTurretHead = SpawnIdaProp(IdaPropBoxMesh, *GetRootComponent(), FVector(0.36, 0.25, 0.21));
        RuneTurretBarrel = SpawnIdaProp(IdaPropCylinderMesh, *GetRootComponent(), FVector(0.095, 0.095, 0.22), true);
        RuneTurretBase->SetWorldLocation(TurretFloor.GetValue() + FVector(0., 0., 18.5));
        ++SupportVisualCounts.FindOrAdd(EVisual::RuneTurret);
    }
    const double Age = (Now - LastTurretPropShotAt) / TurretKickSeconds;
    const double KickCm = LastTurretPropShotAt >= 0. && Age >= 0. && Age < 1. ? 7. * (1. - Age) : 0.;
    const FVector Pivot = TurretFloor.GetValue() + TurretBoreAboveFloorCm;
    const FRotator HeadRotation = RuneTurretAimDirection.Rotation();
    RuneTurretHead->SetWorldLocationAndRotation(Pivot - RuneTurretAimDirection * KickCm, HeadRotation);
    RuneTurretBarrel->SetWorldLocationAndRotation(Pivot + RuneTurretAimDirection * (TurretBarrelLengthCm - 11. - KickCm),
        HeadRotation.Quaternion() * CylinderAlongX.Quaternion());
    const bool bUnderHero = Hero.IsValid() && FVector::DistSquared2D(Hero->GetActorLocation(), Pivot) <= FMath::Square(33.);
    auto* BaseMaterial = bUnderHero && DarkBodyMaterial
        ? DarkBodyMaterial.Get() : IdaPropCylinderMesh->GetMaterial(0);
    if (RuneTurretBase->GetMaterial(0) != BaseMaterial)
    {
        RuneTurretBase->SetMaterial(0, BaseMaterial);
    }
    RuneTurretBase->SetVisibility(bIdaSupportPropsVisible);
    RuneTurretHead->SetVisibility(bIdaSupportPropsVisible);
    RuneTurretBarrel->SetVisibility(bIdaSupportPropsVisible);
    return true;
}

bool AGirlSaviorCombatFeedbackPresenter::PlayRuneTurretPropShot(const FGirlSaviorSupportCue& Cue, double Now)
{
    if (!IsValid(Encounter) || Encounter->GetRunState() != EGirlSaviorRunState::Active)
    {
        return false;
    }
    const auto* Run = Encounter->GetSupportRun();
    const auto* Deployment = Run ? Run->GetAbilities().FindByPredicate([](const auto& Slot)
        { return Slot.TurretOrigin.IsSet(); }) : nullptr;
    if (!Deployment || !IdaTurretRoundMesh || !UpdateIdaSupportProps(Deployment->TurretOrigin, Now)
        || TurretRounds.Num() >= MaxTurretRounds)
    {
        return false;
    }
    RuneTurretAimDirection = (Cue.Contact - Cue.Origin).GetSafeNormal(UE_SMALL_NUMBER, RuneTurretAimDirection);
    LastTurretPropShotAt = Now;
    auto* Round = SpawnIdaProp(IdaTurretRoundMesh, *GetRootComponent(), FVector(0.15, 0.065, 0.065), true);
    const double MuzzleOffsetCm = FMath::Min(TurretBarrelLengthCm, FVector::Dist(Cue.Contact, Cue.Origin) * 0.5);
    const FVector Muzzle = Cue.Origin + RuneTurretAimDirection * MuzzleOffsetCm;
    Round->SetWorldLocationAndRotation(Muzzle, RuneTurretAimDirection.Rotation());
    TurretRounds.Add({Round, Muzzle, Cue.Contact, Now, Now + TurretFlightSeconds});
    ++SupportVisualCounts.FindOrAdd(EVisual::RuneTurretShot);
    UpdateIdaSupportProps(Deployment->TurretOrigin, Now);
    return true;
}

void AGirlSaviorCombatFeedbackPresenter::UpdateTurretRounds(double Now)
{
    TurretRounds.RemoveAllSwap([Now](FTurretRound& Round)
    {
        if (auto* Mesh = Round.Mesh.Get())
        {
            if (Now >= Round.ArrivesAt)
            {
                Mesh->DestroyComponent();
                Round.Mesh.Reset();
            }
            else
            {
                const double FlightFraction = (Now - Round.LaunchedAt) / (Round.ArrivesAt - Round.LaunchedAt);
                Mesh->SetWorldLocation(FMath::Lerp(Round.Muzzle, Round.Contact, FMath::Clamp(FlightFraction, 0., 1.)));
            }
        }
        return Now >= Round.ArrivesAt + TurretImpactSeconds;
    }, EAllowShrinking::No);
}

void AGirlSaviorCombatFeedbackPresenter::AppendTurretRoundTrails(double Now,
    TArray<FBatchedLine, TInlineAllocator<80>>& Batch) const
{
    if (!bIdaSupportPropsVisible)
    {
        return;
    }
    const auto Draw = [&Batch](const FVector& From, const FVector& To, float Width)
    {
        Batch.Emplace(From, To, RoundContour, 0.f, Width + 1.1f, SDPG_World);
        Batch.Emplace(From + FVector(0., 0., 0.3), To + FVector(0., 0., 0.3), RoundAccent, 0.f, Width, SDPG_World);
    };
    for (const auto& Round : TurretRounds)
    {
        if (const auto* Mesh = Round.Mesh.Get())
        {
            const FVector Front = Mesh->GetComponentLocation();
            const FVector Trail = (Front - Round.Muzzle).GetClampedToMaxSize(28.);
            Draw(Front - Trail, Front, 2.f);
        }
        else if (Now >= Round.ArrivesAt && Now < Round.ArrivesAt + TurretImpactSeconds)
        {
            Draw(Round.Contact - FVector(8., 0., 0.), Round.Contact + FVector(8., 0., 0.), 2.f);
            Draw(Round.Contact - FVector(0., 8., 0.), Round.Contact + FVector(0., 8., 0.), 2.f);
            Draw(Round.Contact, Round.Contact + FVector(0., 0., 10.), 2.f);
        }
    }
}

void AGirlSaviorCombatFeedbackPresenter::SetIdaSupportPropsVisible(bool bVisible)
{
    bIdaSupportPropsVisible = bVisible;
    for (auto* Prop : {IdaAcceleratorBody.Get(), IdaAcceleratorPiston.Get(), RuneTurretBase.Get(),
        RuneTurretHead.Get(), RuneTurretBarrel.Get()})
    {
        if (IsValid(Prop))
        {
            Prop->SetVisibility(bVisible);
        }
    }
    for (auto& Round : TurretRounds)
    {
        if (auto* Mesh = Round.Mesh.Get())
        {
            Mesh->SetVisibility(bVisible);
        }
    }
}

void AGirlSaviorCombatFeedbackPresenter::ClearIdaAccelerator()
{
    DestroyProp(IdaAcceleratorPiston);
    DestroyProp(IdaAcceleratorBody);
}

void AGirlSaviorCombatFeedbackPresenter::ClearRuneTurretAssembly()
{
    DestroyProp(RuneTurretBarrel);
    DestroyProp(RuneTurretHead);
    DestroyProp(RuneTurretBase);
    RuneTurretAimDirection = FVector::ForwardVector;
    LastTurretPropShotAt = -1.;
}

void AGirlSaviorCombatFeedbackPresenter::ClearTurretRounds()
{
    for (auto& Round : TurretRounds)
    {
        if (auto* Mesh = Round.Mesh.Get())
        {
            Mesh->DestroyComponent();
        }
    }
    TurretRounds.Reset();
}

void AGirlSaviorCombatFeedbackPresenter::ClearIdaSupportProps()
{
    ClearIdaAccelerator();
    ClearRuneTurretAssembly();
    ClearTurretRounds();
    RuneTurretPropRoom.Reset();
    LastOverdriveShotGroup = 0;
    LastOverdrivePistonAt = -1.;
    LastOverdriveCue = -1.;
}
