#pragma once

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"

namespace GirlSavior::ExpeditionAssembly
{
bool ValidateRuntimeExpeditionTopology(const FGirlSaviorRuntimeExpeditionPlan& Plan,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);
bool ValidateRuntimeExpeditionContent(const FGirlSaviorRuntimeExpeditionContent& Content,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);
bool RejectRuntimeExpedition(FGirlSaviorRuntimeExpeditionDiagnostics& Diagnostics,
    EGirlSaviorRuntimeExpeditionFailure Failure, const TCHAR* Reason, FName SubjectId = NAME_None);
}
