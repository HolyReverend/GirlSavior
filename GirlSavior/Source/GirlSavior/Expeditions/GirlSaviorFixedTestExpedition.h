#pragma once

#include "UObject/NameTypes.h"

namespace GirlSavior::FixedTestExpedition
{
inline const FName MissionId(TEXT("Test.FixedExpedition"));

inline bool IsMission(FName CandidateMissionId)
{
    return CandidateMissionId == MissionId;
}
}
