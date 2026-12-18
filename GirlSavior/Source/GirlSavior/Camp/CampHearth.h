#pragma once

class AActor;
class UPointLightComponent;

namespace CampHearth
{
    void Build(AActor& Owner, bool bFirstIgnition, UPointLightComponent* EmberLight);
}
