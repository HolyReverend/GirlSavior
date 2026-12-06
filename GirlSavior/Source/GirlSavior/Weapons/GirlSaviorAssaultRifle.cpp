#include "Weapons/GirlSaviorAssaultRifle.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

void UGirlSaviorAssaultRifle::CaptureCheckpointBurst(FGirlSaviorExpeditionCheckpointWeapon& State, double Now) const
{
    State.RandomSeed = RandomStream.GetCurrentSeed();
    State.SpreadResetRemainingSeconds = FMath::Max(0.0, LastShotTime + GetDefinition().SpreadResetSeconds - Now);
    State.ShotsInBurst = State.SpreadResetRemainingSeconds > 0.0 ? TightShotsUsed : 0;
}

bool UGirlSaviorAssaultRifle::CanRestoreCheckpointBurst(const FGirlSaviorExpeditionCheckpointWeapon& State,
    const FGirlSaviorWeaponRow& Row)
{
    return !(State.ShotsInBurst > Row.TightShotCount || State.SpreadResetRemainingSeconds > Row.SpreadResetSeconds);
}

bool UGirlSaviorAssaultRifle::TryRestoreCheckpointBurst(const FGirlSaviorExpeditionCheckpointWeapon& State, double Now)
{
    if (!CanRestoreCheckpointBurst(State, GetDefinition()))
    {
        return false;
    }
    RandomStream.Initialize(State.RandomSeed);
    TightShotsUsed = State.ShotsInBurst;
    LastShotTime = Now + State.SpreadResetRemainingSeconds - GetDefinition().SpreadResetSeconds;
    return true;
}

void UGirlSaviorAssaultRifle::Initialize(FName InWeaponId, const FGirlSaviorWeaponRow& InDefinition,
    TOptional<int32> RandomSeed)
{
    Super::Initialize(InWeaponId, InDefinition, RandomSeed);
    if (RandomSeed.IsSet())
    {
        RandomStream.Initialize(RandomSeed.GetValue());
    }
    else
    {
        RandomStream.GenerateNewSeed();
    }
    LastShotTime = 0.0;
    TightShotsUsed = 0;
}

bool UGirlSaviorAssaultRifle::ValidateBehavior(const FGirlSaviorWeaponRow& Row, FText& OutError) const
{
    if (Row.ProjectileCount != 1 || Row.PelletStepDegrees != 0.f)
    {
        OutError = NSLOCTEXT("GirlSaviorWeapons", "RifleProjectileCount",
            "Для винтовки нужны ProjectileCount = 1 и PelletStepDegrees = 0.");
        return false;
    }
    if (Row.TightShotCount <= 0 || Row.SpreadResetSeconds <= 0.f)
    {
        OutError = NSLOCTEXT("GirlSaviorWeapons", "RifleSpreadReset",
            "Для серии винтовки нужны положительные TightShotCount и SpreadResetSeconds.");
        return false;
    }
    if (Row.SustainedSpreadDegrees < Row.TightSpreadDegrees)
    {
        OutError = NSLOCTEXT("GirlSaviorWeapons", "RifleSpreadBounds",
            "SustainedSpreadDegrees должен быть не меньше TightSpreadDegrees.");
        return false;
    }
    return true;
}

// Generate against a copy so a rejected launch cannot change the next valid shot.
void UGirlSaviorAssaultRifle::BuildShotDirections(const FGirlSaviorWeaponFireContext& Context,
    FGirlSaviorPreparedDischarge& OutDischarge) const
{
    const FGirlSaviorWeaponRow& Row = GetDefinition();
    const bool bReset = Context.Now >= LastShotTime + Row.SpreadResetSeconds;
    const int32 Used = bReset ? 0 : TightShotsUsed;
    const bool bTight = Used < Row.TightShotCount;
    const float Spread = bTight ? Row.TightSpreadDegrees : Row.SustainedSpreadDegrees;

    OutDischarge.RandomStream = RandomStream;
    OutDischarge.TightShotsUsed = bTight ? Used + 1 : Used;
    const double Yaw = OutDischarge.RandomStream.FRandRange(-Spread, Spread);
    OutDischarge.Directions.Add(Context.AimDirection.RotateAngleAxis(Yaw, FVector::UpVector));
}

void UGirlSaviorAssaultRifle::OnShotCommitted(const FGirlSaviorPreparedDischarge& Discharge, double Now)
{
    RandomStream = Discharge.RandomStream;
    TightShotsUsed = Discharge.TightShotsUsed;
    LastShotTime = Now;
}
