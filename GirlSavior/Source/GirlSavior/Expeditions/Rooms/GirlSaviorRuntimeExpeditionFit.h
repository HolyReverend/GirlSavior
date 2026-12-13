#pragma once

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"

namespace GirlSavior::ExpeditionAssembly
{
// Fits one attempt with the supplied seed. The caller validates the graph and content snapshot first.
bool TryFitRuntimeExpeditionPlan(const FGirlSaviorRuntimeExpeditionRequest& Request,
    const FGirlSaviorRuntimeExpeditionContent& Content, FGirlSaviorRuntimeExpeditionPlan& InOutPlan,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);
}
