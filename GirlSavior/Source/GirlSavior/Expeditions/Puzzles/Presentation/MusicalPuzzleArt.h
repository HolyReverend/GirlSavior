#pragma once

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"

namespace GirlSavior::PuzzleArt
{
inline constexpr double MusicalSlotPitchCm = 60.0;
inline constexpr double MusicalPhraseGapCm = 22.0;
inline constexpr double MusicalTileWidthCm = 52.0;

FVector MusicalHintAnchorCm(int32 SlotCount);
FTransform ChoirMaskTransform(int32 Slot, int32 SlotCount);
FMesh BuildMusicalPlateBase(uint32 Seed);
FMesh BuildMusicalPlateFace(uint32 Seed, bool bStudded);
FMesh BuildMusicalOrganBank(uint32 Seed, int32 SlotCount, int32 FirstPhraseLength, int32 BankIndex);
}
