#pragma once

#include "CoreMinimal.h"

class AGirlSaviorCombatDoor;
class UProceduralMeshComponent;

namespace GirlSavior::RunawayKey
{
struct FArt
{
    bool Install(AActor& Puzzle, AGirlSaviorCombatDoor& Gate, uint32 Seed);
    void Project(const FVector& LocalFeet, double DistanceCm, bool bRunning, bool bSeated,
        bool bHeld, bool bSolved, float OpenFraction, int32 HintIndex,
        double HeadingDegrees = 135., double SpeedRatio = 1., double Fatigue = 0.,
        double FallAlpha = 1., FVector HintLocation = FVector::ZeroVector);
    void SetRewardClaimed(bool bClaimed);
    void SetGateHiddenByCamera(bool bHidden);
    void Reset();

private:
    using FPart = TWeakObjectPtr<UProceduralMeshComponent>;
    FPart Body, Boots[2], Grille, Socket, Stonework, Tracks, Intercept, RewardLine;
    bool bCameraHidden = false;
    bool bInserted = false;
    bool bParked = false;
    bool bRewardClaimed = false;
};
}
