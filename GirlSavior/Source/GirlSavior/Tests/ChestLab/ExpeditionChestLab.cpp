#if WITH_EDITOR
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"

namespace ExpeditionChestLab
{
using V = FVector;
struct FSurface
{
    TArray<V> Vertices, Normals;
    TArray<int32> Indices;
    void Quad(V A,V B,V C,V D,V Out)
    {
        if (V::DotProduct((B-A)^(C-A),Out) < 0) Swap(B,D);
        int32 I=Vertices.Num();
        Vertices.Append({A,B,C,D});
        for(int J=0;J<4;++J) Normals.Add(Out.GetSafeNormal());
        Indices.Append({I,I+2,I+1,I,I+3,I+2});
    }
};
enum EFinish { Oak, Chestnut, Grain, Bronze, Edge, Paint, Leather, Dark, Count };
struct FAssembly
{
    FSurface Faces[Count];
    // Loft four octagonal rings to chamfer both the corners and the perimeter.
    void Block(int M,V Center,V Size,double Bevel=.45,FRotator Rotation=FRotator::ZeroRotator)
    {
        V Half=Size*.5;
        double B=FMath::Min(Bevel,Half.GetMin()*.8);
        V P[4][8];
        for(int R=0;R<4;++R)
        {
            double Inset=(R==0||R==3)?B:0;
            double X=Half.X-Inset,Y=Half.Y-Inset,K=B*.75;
            double Z=(R<2?-1:1)*(Half.Z-B+Inset);
            V Ring[]={{X,Y-K,Z},{X-K,Y,Z},{-X+K,Y,Z},{-X,Y-K,Z},{-X,-Y+K,Z},{-X+K,-Y,Z},{X-K,-Y,Z},{X,-Y+K,Z}};
            for(int I=0;I<8;++I) P[R][I]=Center+Rotation.RotateVector(Ring[I]);
        }
        V Up=Rotation.RotateVector(V::UpVector);
        for(int I=0;I<8;++I)
        {
            int J=(I+1)%8;
            for(int R=0;R<3;++R)
            {
                V A=P[R][I],B1=P[R][J],D=P[R+1][I];
                Faces[M].Quad(A,B1,P[R+1][J],D,(B1-A)^(D-A));
            }
        }
        for(int R:{0,3})
            for(int I=1;I<=5;I+=2)
                Faces[M].Quad(P[R][0],P[R][I],P[R][I+1],P[R][I+2],R?Up:-Up);
    }
    void Stud(V Center,V Axis,double Radius)
    {
        V U,W;
        Axis.FindBestAxisVectors(U,W);
        auto Rim=[&](int I){double A=I*UE_DOUBLE_PI/6;return U*cos(A)+W*sin(A);};
        for(int I=0;I<12;++I)
        {
            V A=Rim(I),B=Rim(I+1),Tip=Center+Axis*Radius*.55;
            Faces[Edge].Quad(Center+A*Radius,Center+B*Radius,Tip+B*Radius*.6,Tip+A*Radius*.6,A+B+Axis);
            Faces[Edge].Quad(Tip+A*Radius*.6,Tip+B*Radius*.6,Tip,Tip,Axis);
        }
    }
    void Mount(AActor& Owner,USceneComponent* Parent)
    {
        const uint32 Colors[]={0x734939,0x815042,0x502f27,0xb46a32,0xedab56,0xffb444,0x542619,0x382a39};
        auto* Mesh=NewObject<UProceduralMeshComponent>(&Owner);
        Mesh->SetupAttachment(Parent);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
        auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        for(int I=0;I<Count;++I)
        {
            auto& F=Faces[I];
            if(F.Vertices.IsEmpty()) continue;
            Mesh->CreateMeshSection(I,F.Vertices,F.Indices,F.Normals,{},TArray<FColor>(),{},false);
            auto* Mat=UMaterialInstanceDynamic::Create(Base,Mesh);
            Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(Colors[I]|0xff000000)));
            Mesh->SetMaterial(I,Mat);
        }
        Mesh->RegisterComponent();
    }
};

void Dress(AGirlSaviorLootCache& Cache)
{
    USceneComponent* Hinge=nullptr;
    for(auto* Component:Cache.GetComponents())
        if(Component->GetFName()==TEXT("LidHinge")) Hinge=Cast<USceneComponent>(Component);
    if(!Hinge || Cache.FindComponentByClass<UProceduralMeshComponent>()) return;
    for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(&Cache)) Part->SetVisibility(false);
    FAssembly Body,Lid;
    FRandomStream Random(71);
    Body.Block(Dark,{0,0,4},{64,100,6});
    for(int I=0;I<5;++I)
    {
        double X=6.5+13*I;
        Lid.Block(I%2,{X,0,5},{12.96,102,10},.65);
        Body.Block(Oak,{X-32.5,0,7},{12.9,92,2});
        for(int J=0;J<13;++J)
            Lid.Block(Grain,{X+Random.FRandRange(-5,5),Random.FRandRange(-38,38),10.02},{.16,Random.FRandRange(3,19),.08},.03);
    }
    for(int S:{-1,1})
    {
        double Side=S*1.;
        for(int I=0;I<4;++I)
        {
            double Z=10.4+I*9;
            Body.Block(I%2,{29.5*Side,0,Z},{6,100,8.98});
            Body.Block(I%2,{0,47*Side,Z},{53,6,8.98});
            for(int J=0;J<10;++J)
                Body.Block(Grain,{32.52*Side,Random.FRandRange(-39,39),Z+Random.FRandRange(-3,3)},{.09,Random.FRandRange(3,17),.16},.03);
        }
        double Y=Side*34;
        Lid.Block(Bronze,{32.5,Y,10.8},{67,8,2},.65);
        for(double X:{5.,60.}) Lid.Stud({X,Y,11.8},V::UpVector,1.65);
        for(double Sign:{-1.,1.})
        {
            Body.Block(Bronze,{32.9*Sign,Y,23},{2.5,8,38},.75);
            Body.Block(Bronze,{28*Sign,45*Side,6},{13,13,12},1.6);
            Body.Stud({34.5*Sign,45*Side,6},{Sign,0,0},1.7);
            Lid.Block(Bronze,{32.5+33*Sign,Y,5},{2.6,8,10},.55);
            for(double Z:{11.,34.}) Body.Stud({34.15*Sign,Y,Z},{Sign,0,0},1.45);
            Body.Block(Bronze,{12*Sign,51*Side,30},{6,3,8},1);
            Body.Stud({12*Sign,52.5*Side,30},{0,Side,0},1.5);
            Body.Block(Bronze,{-32.8,Sign*18,41},{5,13,5},1.4);
        }
        for(int I=-4;I<=4;++I)
        {
            double T=I*.30;
            Body.Block(Leather,{13*sin(T),54*Side,31-14*cos(T)},{5.1,3,3.8},.6,FRotator(FMath::RadiansToDegrees(T),0,0));
        }
        for(double X:{23.,43.})
            Lid.Block(Paint,{X,Side*13,10.14},{7,32,.14},.05,FRotator(0,Side*31,0));
    }
    Lid.Block(Bronze,{66.7,0,-1},{4,22,12},1.5);
    Lid.Block(Edge,{66.8,0,6},{5,23,4},1.45);
    Lid.Block(Dark,{68.75,0,-1},{.3,7,7},.1,FRotator(0,0,45));
    Lid.Block(Edge,{69,0,-1},{.4,5,5},.1,FRotator(0,0,45));
    for(double Side:{-1.,1.})
        for(double Vertical:{-1.,1.})
            Lid.Block(Dark,{68.82,Side*7,Vertical*1.82-1},{.32,.68,5.25},.08,FRotator(0,0,Side*Vertical*45));
    Body.Mount(Cache,Cache.GetRootComponent());
    Lid.Mount(Cache,Hinge);
    UE_LOG(LogTemp,Display,TEXT("ChestLab dressed %s %s"),*Cache.CacheId.ToString(),*GetNameSafe(Cache.CacheDefinition));
}

void Start(UWorld* World)
{
    if(!World || !World->IsGameWorld()) return;
    for(TActorIterator<AGirlSaviorLootCache> It(World);It;++It)
        if(It->CacheDefinition && (It->CacheDefinition->GetName()==TEXT("DA_LootCache_ResourceGatheringShared") ||
            It->CacheDefinition->GetName()==TEXT("DA_LootCache_ResourceGatheringFinal"))) Dress(**It);
    if(!FParse::Param(FCommandLine::Get(),TEXT("ChestStudio"))) return;
    auto* PC=World->GetFirstPlayerController();
    if(!PC) return;
    V Origin(0,0,18000);
    auto* Cache=World->SpawnActor<AGirlSaviorLootCache>(Origin,FRotator::ZeroRotator);
    Cache->CacheDefinition=LoadObject<UGirlSaviorLootCacheDefinition>(nullptr,TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_LootCache_ResourceGatheringShared.DA_LootCache_ResourceGatheringShared"));
    Dress(*Cache);
    FAssembly Ground;
    Ground.Block(Dark,{0,0,-6},{2000,2000,12});
    Ground.Mount(*Cache,Cache->GetRootComponent());
    V Eye=Origin+V(293,155,190);
    auto* Camera=World->SpawnActor<ACameraActor>(Eye,(Origin+V(0,0,49)-Eye).Rotation());
    auto* Lens=Camera->GetCameraComponent();
    Lens->SetFieldOfView(40);
    Lens->bConstrainAspectRatio=false;
    auto& Post=Lens->PostProcessSettings;
    Post.bOverride_AutoExposureMethod=true;
    Post.AutoExposureMethod=AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
    Post.AutoExposureApplyPhysicalCameraExposure=false;
    Post.bOverride_AutoExposureBias=true;
    Post.AutoExposureBias=1.65f;
    PC->SetViewTarget(Camera);
    PC->ConsoleCommand(TEXT("showflag.HUD 0"));
    auto Light=[&](V Position,FLinearColor Color,float Power)
    {
        auto* Lamp=World->SpawnActor<APointLight>(Origin+Position,FRotator::ZeroRotator);
        auto* L=CastChecked<UPointLightComponent>(Lamp->GetLightComponent());
        L->SetMobility(EComponentMobility::Movable);
        L->SetLightColor(Color);
        L->SetIntensity(Power);
        L->SetSourceRadius(24);
    };
    Light({135,105,155},{1,.76f,.53f},1650);
    Light({45,-155,100},{.52f,.61f,1},850);
    Light({-115,-45,130},{1,.55f,.29f},920);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
        [Weak=TWeakObjectPtr<AGirlSaviorLootCache>(Cache),Time=0.f,Step=0](float Delta) mutable
        {
            if(!Weak.IsValid()) return false;
            Time+=Delta;
            if(Time<3) return true;
            Time=0;
            if(Step==1) Weak->ApplyOpenedVisual(true,true);
            else if(Step==3) { FPlatformMisc::RequestExit(false); return false; }
            else FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("ChestLab")/(Step?TEXT("Open.png"):TEXT("Closed.png"))),false,false);
            ++Step;
            return true;
        }));
}
static FAutoConsoleCommandWithWorld Command(TEXT("GirlSavior.ChestLab"),TEXT("Dress expedition chests in this play world"),FConsoleCommandWithWorldDelegate::CreateStatic(&Start));
}
#endif
