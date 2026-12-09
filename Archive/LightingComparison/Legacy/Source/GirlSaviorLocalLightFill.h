#pragma once

#include "CoreTypes.h"

#if UE_BUILD_DEVELOPMENT

class UPointLightComponent;

namespace GirlSavior::LocalLightFill
{
UPointLightComponent* Create(UPointLightComponent& KeyLight);
void Synchronize(const UPointLightComponent& KeyLight, UPointLightComponent* FillLight);
}

#endif
