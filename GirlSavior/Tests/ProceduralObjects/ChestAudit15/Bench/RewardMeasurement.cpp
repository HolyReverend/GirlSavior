#if !WITH_EDITOR && UE_BUILD_DEVELOPMENT
#include "DynamicRHI.h"
#include "RenderTimer.h"
#include "UnrealClient.h"
#include "ProceduralMeshComponent.h"
#include "Expeditions/Loot/GirlSaviorChestGeometry.h"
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
        const double InstallStart=FPlatformTime::Seconds();
        Cache->TryInstallChestVisual(FGuid(46, 1, 0, 0), static_cast<EGirlSaviorChestStyle>(Index));
        const double InstallMs=(FPlatformTime::Seconds()-InstallStart)*1000;
        int32 Tris=0, Verts=0, Parts=0;
        int64 Bytes=0;
        for(auto* Part:TInlineComponentArray<UProceduralMeshComponent*>(Cache))
        {
            check(Part->GetNumSections()==1 && Part->GetMaterial(0)->GetName()==TEXT("MI_AbyssChest"));
            const auto* Data=Part->GetProcMeshSection(0);
            Tris+=Data->ProcIndexBuffer.Num()/3;
            Verts+=Data->ProcVertexBuffer.Num();
            Bytes+=Data->ProcVertexBuffer.GetAllocatedSize()+Data->ProcIndexBuffer.GetAllocatedSize();
            ++Parts;
        }
        check(Parts==2);
        Chests.Add(Cache);
        const double GenerateStart=FPlatformTime::Seconds();
        for(uint32 Seed=0; Seed<128; ++Seed)
        {
            GirlSavior::Chest::FMesh BodyMesh,LidMesh;
            verify(GirlSavior::Chest::TryBuildChest(static_cast<EGirlSaviorChestStyle>(Index),Seed,BodyMesh,LidMesh));
        }
        UE_LOG(LogTemp,Display,TEXT("REWARD %d %d %d %lld %.6f %.6f"),Index,Tris,Verts,Bytes,InstallMs,(FPlatformTime::Seconds()-GenerateStart)*1000/128);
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
#if WITH_EDITOR
    Chests[0]->ChestMaterial->EnsureIsComplete();
#endif

    const auto Light = [&](FVector Offset, FLinearColor Color, float Power)
    {
        auto* Lamp = World->SpawnActor<APointLight>(Origin + Offset, FRotator::ZeroRotator);
        auto* Component = CastChecked<UPointLightComponent>(Lamp->GetLightComponent());
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetLightColor(Color);
        Component->SetIntensity(Power);
        Component->SetSourceRadius(42);
        Component->SetAttenuationRadius(1500);
        return Lamp;
    };
    auto* MainLamp=Light({300, -240, 460}, {1,.8f,.64f}, 11500);
    Light({120,340,260}, {.59f,.69f,1}, 5600);
    Light({-380,60,350}, {1,.60f,.33f}, 9400);

    const bool Photos=FParse::Param(FCommandLine::Get(),TEXT("PhotoChest"));
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
        [Chests, Photos, Cam=TWeakObjectPtr<ACameraActor>(Camera), Lamp=TWeakObjectPtr<APointLight>(MainLamp)](float)
        {
            static int32 Index=0;
            static double Last=FPlatformTime::Seconds();
            static FString Rows=TEXT("pose,frame,ms,gpu,game\n");
            const double Now=FPlatformTime::Seconds(), Elapsed=1000*(Now-Last);
            Last=Now;
            const int32 Count=Photos?110:900;
            const int32 Pose=Index/Count,Frame=Index%Count;
            if(!Cam.IsValid() || !Lamp.IsValid()) return false;
            if(Frame==0)
            {
                if(Pose<=3)
                {
                    for(int32 I=0; I<Chests.Num(); ++I)
                    {
                        auto* Cache=Chests[I].Get();
                        Cache->ApplyOpenedVisual(Pose==2,false);
                        if(Pose==1) Cache->FindComponentByTag<UProceduralMeshComponent>(TEXT("AbyssChestLid"))->GetAttachParent()->SetRelativeRotation(FRotator(52.5,0,0));
                        if(Pose==3) Cache->TryInstallChestVisual(FGuid(46,2,0,0),static_cast<EGirlSaviorChestStyle>(I));
                    }
                }
                else
                {
                    const int32 I=(Pose-4)/2;
                    auto* Cache=Chests[I].Get();
                    Cache->TryInstallChestVisual(FGuid(46,1,0,0),static_cast<EGirlSaviorChestStyle>(I));
                    const FVector Focus=Cache->GetActorLocation()+FVector(0,0,38);
                    const FVector Location=Focus+FVector(141,27,83);
                    Cam->SetActorLocationAndRotation(Location,(Focus-Location).Rotation());
                    Cam->GetCameraComponent()->SetFieldOfView(46);
                    Lamp->SetActorLocation(Focus+FVector(255,Pose%2==0?-215:215,240));
                }
            }
            if(Frame==(Photos?92:290))
            {
                const auto Size=GEngine->GameViewport->Viewport->GetSizeXY();
                UE_LOG(LogTemp,Display,TEXT("CHESTPOSE %d %s %s ram=%lld"),Pose,*Cam->GetActorLocation().ToString(),*Size.ToString(),int64(FPlatformMemory::GetStats().UsedPhysical));
                if(Photos) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Pose%d.png"),Pose),false,false);
            }
            if(Frame>=300) Rows+=FString::Printf(TEXT("%d,%d,%.5f,%.5f,%.5f\n"),Pose,Frame,Elapsed,
                FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),FPlatformTime::ToMilliseconds(GGameThreadTime));
            if(++Index<Count*(Photos?16:3)) return true;
            FFileHelper::SaveStringToFile(Rows,*(FPaths::ProjectSavedDir()/TEXT("ChestFrames.csv")));
            FPlatformMisc::RequestExit(false);
            return false;
        }));
}

static FAutoConsoleCommandWithWorld Command(TEXT("GirlSavior.ChestLab"), TEXT("Compare six reward chests in -ChestStudio"),
    FConsoleCommandWithWorldDelegate::CreateStatic(&Start));
}
#endif

