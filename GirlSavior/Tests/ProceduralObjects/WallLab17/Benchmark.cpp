#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstance.h"
#include "ProceduralMeshComponent.h"
#include "DynamicRHI.h"
#include "RenderTimer.h"
#include "RHIStats.h"
#include "UnrealClient.h"
#include "Expeditions/Rooms/GirlSaviorAbyssWallGeometry.h"
#include "WallDetail.inl"

namespace AshlarLab
{
using namespace GirlSavior::AbyssWall;
static void Run(UWorld* World)
{
    if(!World || !World->IsGameWorld()) return;
    FString Variant;
    if(!FParse::Value(FCommandLine::Get(),TEXT("WallVariant="),Variant)) return;
    const bool Static=Variant.StartsWith(TEXT("N"));
    const bool Extra=Variant==TEXT("H");
    const bool Photo=FParse::Param(FCommandLine::Get(),TEXT("WallPhoto"));
    const FString Package=Variant==TEXT("A") || Extra || Variant==TEXT("N0") ?
        TEXT("/Game/Art/Materials/Expeditions/MI_AbyssWall.MI_AbyssWall") :
        FString::Printf(TEXT("/Game/WallLab/MI_%s.MI_%s"),*Variant,*Variant);
    auto* Mat=LoadObject<UMaterialInstance>(nullptr,*Package);
    auto* PC=World->GetFirstPlayerController();
    check(Mat && PC);
    const FVector Origin(0,0,5000);
    auto* Wall=World->SpawnActor<AActor>();
    UMeshComponent* Face=nullptr;
    auto* StaticWall=Static?LoadObject<UStaticMesh>(nullptr,TEXT("/Game/WallLab/SM_Ashlar.SM_Ashlar")):nullptr;
    double Start=FPlatformTime::Seconds();
    int32 Tris=0,Vertices=0;
    int64 Bytes=0;
    if(Static)
    {
        check(StaticWall && StaticWall->HasValidNaniteData());
        auto* Panel=NewObject<UStaticMeshComponent>(Wall);
        Panel->SetStaticMesh(StaticWall);
        Face=Panel;
        Tris=StaticWall->GetNumNaniteTriangles();
        Vertices=StaticWall->GetNumNaniteVertices();
        UE_LOG(LogTemp,Display,TEXT("LAB NANITE triangles=%d enabled=%d tess=%d"),Tris,
            IConsoleManager::Get().FindConsoleVariable(TEXT("r.Nanite"))->GetInt(),
            IConsoleManager::Get().FindConsoleVariable(TEXT("r.Nanite.Tessellation"))->GetInt());
    }
    else
    {
        FMesh Data;
        verify(TryBuildSide(1200,ESideKind::Solid,EMotif::Plain,17,Data));
        if(Extra) RefineWall(Data);
        TArray<FProcMeshTangent> T;
        T.Reserve(Data.Normals.Num());
        for (const FVector& N:Data.Normals)
        {
            check(N.IsNormalized());
            T.Emplace(FVector::CrossProduct(FMath::Abs(N.Z)<.99?FVector::UpVector:FVector::RightVector,N).GetSafeNormal(),false);
        }
        auto* Panel=NewObject<UProceduralMeshComponent>(Wall);
        Panel->CreateMeshSection_LinearColor(0,Data.Positions,Data.Indices,Data.Normals,Data.UVs,Data.Colors,T,false,false);
        Face=Panel;
        Tris=Data.Indices.Num()/3;
        Vertices=Data.Positions.Num();
        auto* Buffers=Panel->GetProcMeshSection(0);
        Bytes=Buffers->ProcVertexBuffer.GetAllocatedSize()+Buffers->ProcIndexBuffer.GetAllocatedSize();
    }
    Wall->SetRootComponent(Face);
    Face->SetMobility(EComponentMobility::Movable);
    Face->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Face->SetCanEverAffectNavigation(false);
    Face->SetWorldLocation(Origin);
    Face->SetMaterial(0,Mat);
    Face->RegisterComponent();
    const double SetupMs=1000*(FPlatformTime::Seconds()-Start);
    check(Face->GetMaterial(0)==Mat);
    double Gen=0;
    if(!Static){
        Start=FPlatformTime::Seconds();
        for(int32 I=0;I<80;++I){
            FMesh Data;
            verify(TryBuildSide(1200,ESideKind::Solid,EMotif::Plain,17,Data));
            if(Extra)RefineWall(Data);
        }
        Gen=1000*(FPlatformTime::Seconds()-Start)/80.;
    }
    UE_LOG(LogTemp,Display,TEXT("WALLDATA %s %s %d %d %lld %.6f %.6f"),*Variant,*Mat->GetName(),Tris,Vertices,Bytes,SetupMs,Gen);
    auto* GroundActor=World->SpawnActor<AActor>();
    auto* Floor=NewObject<UStaticMeshComponent>(GroundActor);
    GroundActor->SetRootComponent(Floor);
    Floor->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    Floor->SetWorldLocation(Origin+FVector(0,1200,-5));
    Floor->SetWorldScale3D(FVector(24,24,.1));
    Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Floor->SetMaterial(0,LoadObject<UMaterialInstance>(nullptr,TEXT("/Game/Art/Materials/Expeditions/MI_AbyssFloor.MI_AbyssFloor")));
    Floor->SetCustomPrimitiveDataVector3(0,FVector(1200,1200,170));
    Floor->SetCustomPrimitiveDataVector3(4,FVector(0,17,0));
    Floor->RegisterComponent();
    auto* Lamp=World->SpawnActor<APointLight>(Origin+FVector(0,240,200),FRotator::ZeroRotator);
    auto* Light=CastChecked<UPointLightComponent>(Lamp->GetLightComponent());
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetIntensityUnits(ELightUnits::Lumens);
    Light->SetIntensity(3600);
    Light->SetSourceRadius(22);
    Light->SetLightColor(FLinearColor(1,.72,.43));
    Light->SetAttenuationRadius(950);
    Light->SetCastShadows(true);
    auto* Camera=World->SpawnActor<ACameraActor>(Origin+FVector(0,620,340),FRotator::ZeroRotator);
    auto* Lens=Camera->GetCameraComponent();
    Lens->bConstrainAspectRatio=false;
    auto& Post=Lens->PostProcessSettings;
    Post.bOverride_AutoExposureMethod=true;Post.AutoExposureMethod=AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure=true;Post.AutoExposureApplyPhysicalCameraExposure=false;
    Post.bOverride_AutoExposureBias=true;Post.AutoExposureBias=2.15f;
    Post.bOverride_MotionBlurAmount=true;Post.MotionBlurAmount=0;
    PC->SetViewTarget(Camera);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
    [Photo,Variant,Origin,Cam=TWeakObjectPtr<ACameraActor>(Camera),Torch=TWeakObjectPtr<APointLight>(Lamp)](float)
    {
        static int32 Index=0;
        static double Last=FPlatformTime::Seconds();
        static FString Out=TEXT("view,frame,ms,gpu,game\n");
        double Now=FPlatformTime::Seconds(),Ms=(Now-Last)*1000;Last=Now;
        if(!Cam.IsValid()||!Torch.IsValid())return false;
        int32 Frames=Photo?145:420;
        const int32 Pose=Index/Frames,Frame=Index%Frames;
        if(Frame==0){
            const FVector Eyes[]={{927,1157,1008},{218,357,260},{218,357,260},{431,176,250}};
            const FVector Lights[]={{0,230,200},{-208,212,182},{219,140,186},{-156,190,174}};
            const FVector Target=Pose==0?FVector(0,230,90):FVector(34,18,231);
            Cam->SetActorLocationAndRotation(Origin+Eyes[Pose],(Target-Eyes[Pose]).Rotation());
            Cam->GetCameraComponent()->SetFieldOfView(Pose==0?45.f:38.f);
            Torch->SetActorLocation(Origin+Lights[Pose]);
        }
        if(Frame==110){
            FRHIMemoryStats Mem;RHIGetMemoryStats(Mem);
            auto ViewportSize=GEngine->GameViewport->Viewport->GetSizeXY();
            UE_LOG(LogTemp,Display,TEXT("WALLSHOT %d %s %s %s ram=%lld vram=%lld"),Pose,*Cam->GetActorLocation().ToString(),
                 *Torch->GetActorLocation().ToString(),*ViewportSize.ToString(),int64(FPlatformMemory::GetStats().UsedPhysical),int64(Mem.UsedLocal));
            if(Photo)FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("%s-%d.png"),*Variant,Pose)),false,false);
        }
        if(!Photo&&Frame>=120)Out+=FString::Printf(TEXT("%d,%d,%.5f,%.5f,%.5f\n"),Pose,Frame,Ms,FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),FPlatformTime::ToMilliseconds(GGameThreadTime));
        if(++Index<Frames*4)return true;
        FFileHelper::SaveStringToFile(Out,*(FPaths::ProjectSavedDir()/TEXT("Wall.csv")));
        FPlatformMisc::RequestExit(false);
        return false;
    }));
}
static FAutoConsoleCommandWithWorld Command(TEXT("Lab.Measure"),TEXT("Matched wall views"),FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
}
