#pragma once

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"

namespace GirlSavior::DuckArt
{
    enum EPart : int32
    {
        Seal, ReadyRim, Routes, Plinth, Column,
        Body, LeftWing, RightWing, LeftLeg, RightLeg, Footprint, Badge, Slash, Timer, Feathers,
        FirstPuff, LastPuff=FirstPuff+5, StartMark, SealMark, EndMark, Retry
    };
    constexpr int32 TimerSteps = 40;
    constexpr float PoofSeconds = .41f;
    constexpr double TimerRadius = 32;
    void Make(TArray<PuzzleArt::FMesh>& Parts, int32 Seed, bool bTrial);
}
