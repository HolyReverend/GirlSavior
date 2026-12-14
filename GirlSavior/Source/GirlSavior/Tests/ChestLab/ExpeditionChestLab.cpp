#if WITH_EDITOR
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ExpeditionChestLab
{
void Start(UWorld* World)
{
    if (!World || !World->IsGameWorld() || !FParse::Param(FCommandLine::Get(), TEXT("ChestStudio"))) { return; }
    auto* Controller = World->GetFirstPlayerController();
    if (!Controller) { return; }

    const FVector Origin(0, 0, 18000);
    auto* Stand = World->SpawnActor<AActor>(Origin, FRotator::ZeroRotator);
    auto* Ground = NewObject<UStaticMeshComponent>(Stand);
    Stand->SetRootComponent(Ground);
    Ground->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    if (auto* Backdrop = Ground->CreateDynamicMaterialInstance(0))
    {
        Backdrop->SetVectorParameterValue(TEXT("Color"), FLinearColor(.028f,.023f,.037f));
    }
    Ground->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ground->SetWorldLocation(Origin - FVector(0,0,6));
    Ground->SetWorldScale3D(FVector(30,30,.12));
    Ground->RegisterComponent();

    TArray<TWeakObjectPtr<AGirlSaviorLootCache>> Chests;
    for (int32 Index = 0; Index < 6; ++Index)
    {
        const FVector Center = Origin + FVector(Index < 3 ? -124 : 124, (1 - Index % 3) * 186, 0);
        auto* Cache = World->SpawnActor<AGirlSaviorLootCache>(Center, FRotator(0, -27, 0));
        Cache->CacheId = FName(*FString::Printf(TEXT("ChestLab.%d"), Index));
        Cache->TryInstallChestVisual(FGuid(46, 1, 0, 0), static_cast<EGirlSaviorChestStyle>(Index));
        Chests.Add(Cache);
    }

    const FVector Eye = Origin + FVector(1000, 0, 760);
    auto* Camera = World->SpawnActor<ACameraActor>(Eye, (Origin + FVector(0,0,48) - Eye).Rotation());
    auto* Lens = Camera->GetCameraComponent();
    Lens->SetFieldOfView(31);
    Lens->bConstrainAspectRatio = false;
    auto& Post = Lens->PostProcessSettings;
    Post.bOverride_AutoExposureMethod = true;
    Post.AutoExposureMethod = AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Post.AutoExposureApplyPhysicalCameraExposure = false;
    Post.bOverride_AutoExposureBias = true;
    Post.AutoExposureBias = 2.2f;
    Controller->SetViewTarget(Camera);
    // A cold DDC can leave the first pose showing the engine grid for several seconds.
    Chests[0]->ChestMaterial->EnsureIsComplete();

    const auto Light = [&](FVector Offset, FLinearColor Color, float Power)
    {
        auto* Lamp = World->SpawnActor<APointLight>(Origin + Offset, FRotator::ZeroRotator);
        auto* Component = CastChecked<UPointLightComponent>(Lamp->GetLightComponent());
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetLightColor(Color);
        Component->SetIntensity(Power);
        Component->SetSourceRadius(42);
        Component->SetAttenuationRadius(1500);
    };
    Light({300, -240, 460}, {1,.8f,.64f}, 11500);
    Light({120,340,260}, {.59f,.69f,1}, 5600);
    Light({-380,60,350}, {1,.60f,.33f}, 9400);

    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
        [Chests, Step = 0, Time = 0.f](float Delta) mutable
        {
            Time += Delta;
            if (Time < 2.0 || FScreenshotRequest::IsScreenshotRequested()) { return true; }
            Time = 0;
            if (Step == 5) { FPlatformMisc::RequestExit(false); return false; }
            for (int32 Index = 0; Index < Chests.Num(); ++Index)
            {
                auto* Cache = Chests[Index].Get();
                if (!Cache) { return false; }
                if (Step == 1) { Cache->ApplyOpenedVisual(true, true); }
                if (Step == 3)
                {
                    Cache->ApplyOpenedVisual(false, false);
                    Cache->TryInstallChestVisual(FGuid(46, 2, 0, 0), static_cast<EGirlSaviorChestStyle>(Index));
                }
            }
            if (Step % 2 == 0)
            {
                const TCHAR* Name = Step == 0 ? TEXT("Closed.png") : Step == 2 ? TEXT("Open.png") : TEXT("Alternate.png");
                FScreenshotRequest::RequestScreenshot(
                    FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("AbyssChests46") / Name), false, false);
            }
            ++Step;
            return true;
        }));
}

static FAutoConsoleCommandWithWorld Command(TEXT("GirlSavior.ChestLab"), TEXT("Compare six reward chests in -ChestStudio"),
    FConsoleCommandWithWorldDelegate::CreateStatic(&Start));
}
#endif
