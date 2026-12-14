#pragma once

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"

namespace GirlSavior::PuzzleArt
{
inline constexpr double MusicalSlotPitchCm = 60.0;
inline constexpr double MusicalPhraseGapCm = 22.0;
inline constexpr double MusicalTileWidthCm = 52.0;

FMesh BuildMusicalPlateBase(uint32 Seed);
FMesh BuildMusicalPlateFace(uint32 Seed, bool bStudded);
FMesh BuildMusicalResonator(uint32 Seed, int32 SlotCount, int32 FirstPhraseLength);
}
