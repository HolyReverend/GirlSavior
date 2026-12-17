#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::Passage
{
// Signed distances measure the capsule centre from the opening plane, positive toward the destination.
struct FCrossing
{
    bool bEntering = false;

    bool Observe(double PreviousCm, double CurrentCm, double RadiusCm, double DoorHalfDepthCm)
    {
        if (PreviousCm <= 0. && CurrentCm > 0.) { bEntering = true; }
        if (CurrentCm <= 0.) { bEntering = false; }
        if (!bEntering || CurrentCm <= RadiusCm + DoorHalfDepthCm) { return false; }
        bEntering = false;
        return true;
    }
};
}
