#pragma once

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"

namespace GirlSavior::PuzzleArt
{
// Local floor pivot, +X forward, beam centre 100 cm. Stationary radius 55 cm.
// Pointer faces +X at yaw zero. Supply matching absolute local yaw for each notch.
FMesh BuildMirrorBase(uint32 Seed, TConstArrayView<float> DetentYawDegrees);
FMesh BuildMirrorFrame(uint32 Seed);
FMesh BuildMirrorGlass();
FMesh BuildMirrorRim();
FMesh BuildMirrorPointer();
FMesh BuildMirrorLatch();

// Signs face +X and lean back toward the camera. Lamp core is a gem on I and II.
enum class EMirrorSignBacking : uint8 { Lamp, Receiver, Reset };
FMesh BuildMirrorSignBacking(EMirrorSignBacking Kind);
FMesh BuildMirrorLamp(uint32 Seed, bool bSigned);
FMesh BuildMirrorLampCore(bool bSigned, bool bTriangle);
FMesh BuildMirrorReceiver(uint32 Seed);
FMesh BuildMirrorRequiredSign(bool bTriangle);
FMesh BuildMirrorIncomingSign(bool bTriangle);
FMesh BuildMirrorMismatch();
FMesh BuildMirrorFill(bool bTriangle);

FMesh BuildMirrorDummyBase(uint32 Seed);
inline constexpr double MirrorDummyPivotZCm = 54.;
FMesh BuildMirrorDummy(uint32 Seed); // Mount at MirrorDummyPivotZCm. Negative pitch ducks.
FMesh BuildMirrorVase(uint32 Seed);
inline constexpr double MirrorVaseLipZCm = 138.;
FMesh BuildMirrorDust(uint32 Seed); // Mount at MirrorVaseLipZCm.
FMesh BuildMirrorPlate(uint32 Seed);
FMesh BuildMirrorReset(uint32 Seed);
FMesh BuildMirrorRewind();

// Place at start, rotate +X toward end. Floor guide includes height offset.
FMesh BuildMirrorGuide(double LengthCm, bool bToChest);
FMesh BuildMirrorBeam(double LengthCm, double StartRadiusCm, double EndRadiusCm);
FMesh BuildMirrorBead(bool bTriangle); // Mount at beam height with camera yaw.
bool InstallMirrorArt(UProceduralMeshComponent& Target, const FMesh& Mesh, UMaterialInterface* Instance, uint32 Seed = 0);
}
