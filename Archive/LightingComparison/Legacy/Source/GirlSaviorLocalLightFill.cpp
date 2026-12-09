#include "Lighting/GirlSaviorLocalLightFill.h"

#if UE_BUILD_DEVELOPMENT

#include "Components/PointLightComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorLocalLightFill, Log, All);

namespace GirlSavior::LocalLightFill
{
UPointLightComponent* Create(UPointLightComponent& KeyLight)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorLightingLocalFill"))
        || !KeyLight.IsRegistered() || !KeyLight.CastShadows || !KeyLight.CastDynamicShadows)
    {
        return nullptr;
    }

    auto* Material = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/LightingComparison/M_LocalLightFill.M_LocalLightFill"));
    if (!Material || !Material->IsLightFunctionMaterial())
    {
        UE_LOG(LogGirlSaviorLocalLightFill, Error, TEXT("The local light fill trial requires M_LocalLightFill"));
        return nullptr;
    }

    auto* FillLight = NewObject<UPointLightComponent>(KeyLight.GetOwner(), NAME_None, RF_Transient);
    FillLight->SetupAttachment(&KeyLight);
    FillLight->SetMobility(EComponentMobility::Movable);
    FillLight->SetUseInverseSquaredFalloff(KeyLight.bUseInverseSquaredFalloff);
    FillLight->SetIntensityUnits(KeyLight.IntensityUnits);
    FillLight->SetLightColor(KeyLight.GetLightColor());
    FillLight->SetSourceRadius(FMath::Max(KeyLight.SourceRadius, 45.f));
    FillLight->SetSpecularScale(0.f);
    FillLight->SetIndirectLightingIntensity(0.f);
    FillLight->SetVolumetricScatteringIntensity(0.f);
    FillLight->SetCastShadows(true);
    FillLight->SetCastRaytracedShadows(ECastRayTracedShadow::Disabled);
    FillLight->SetLightFunctionMaterial(Material);
    FillLight->SetLightFunctionDisabledBrightness(1.f);
    Synchronize(KeyLight, FillLight);
    FillLight->RegisterComponent();

    UE_LOG(LogGirlSaviorLocalLightFill, Display, TEXT("Local light fill ready: key=%s radiusCm=%.1f"),
        *KeyLight.GetPathName(), FillLight->AttenuationRadius);
    return FillLight;
}

void Synchronize(const UPointLightComponent& KeyLight, UPointLightComponent* FillLight)
{
    if (IsValid(FillLight))
    {
        FillLight->SetAttenuationRadius(KeyLight.AttenuationRadius);
        FillLight->SetIntensity(KeyLight.Intensity * 0.2f);
        FillLight->SetVisibility(KeyLight.IsVisible());
    }
}
}

#endif
