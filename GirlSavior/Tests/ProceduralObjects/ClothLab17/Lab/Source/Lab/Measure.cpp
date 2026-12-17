#if !WITH_EDITOR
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
#include "ImageUtils.h"
#include "ImageCore.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ClothShape.inl"
using namespace ClothStudy;
static UMaterialInstance* Mat(FString Key){
 auto* M=LoadObject<UMaterialInstance>(nullptr,*(TEXT("/Game/Cloth/MI_")+Key+TEXT(".MI_")+Key)); check(M);return M;
}
static FString File(FString N){return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/N);}
struct FStudy{
 int32 O=0,K=-1,V=0,J=0,Frame=0;
 bool Photo=false,Clip=false,Reverse=false;
 UProceduralMeshComponent* Panel=nullptr;
 UPointLightComponent *Key=nullptr,*Rim=nullptr;
 FCloth S;
 FString Id,Shot,Out=TEXT("id,frame,ms,gpu,cpu,gen,vertices,tri,bytes,vat,ram\n");
 double Start=0,Gen=0;
 int64 Bytes=0,Vat=0;
 void Bake(UMaterialInstanceDynamic* M){
  FCloth Sim; Sim.Init(O,5);
  TArray<FFloat16Color> A,B;
  for(int i=-144;i<72;i++){
   Sim.Step(((i+144)%72)/24.,1./24.);
   if(i<0)continue;
   for(int n=0;n<S.P.Num();n++){
    A.Emplace(FLinearColor(Sim.P[n]-S.P[n])); B.Emplace(FLinearColor(Sim.N[n]));
   }
  }
  Vat=16LL*A.Num();
  auto Set=[&](FName Name,const TArray<FFloat16Color>& Data){
   auto* Tex=UTexture2D::CreateTransient(S.P.Num(),72,PF_FloatRGBA,NAME_None,TConstArrayView64<uint8>((const uint8*)Data.GetData(),Data.Num()*sizeof(FFloat16Color)));
   Tex->SRGB=false;Tex->NeverStream=true;Tex->Filter=TF_Bilinear;Tex->UpdateResource();M->SetTextureParameterValue(Name,Tex);
  };
  Set(TEXT("Offsets"),A);Set(TEXT("Normals"),B);
 }
 void Setup(){
  J=Reverse?12-K:K;
  Id=FString::FromInt(O)+TEXT("-")+(J<7?FString::Chr('A'+J):TEXT("M")+FString::FromInt(J-7));
  V=J<7?J:1;
  FString Name=J>=7?Id.Right(2):V==2?TEXT("C"):V==3||V==4?TEXT("D"):V==6?TEXT("G"):TEXT("M1");
  auto* Base=Mat(Name);
  double T=FPlatformTime::Seconds();
  S=FCloth();S.Init(O,V==6?5:V);Vat=0;
  auto* MI=UMaterialInstanceDynamic::Create(Base,Panel);
  if(V==6)Bake(MI);
  if(V==4)MI->SetScalarParameterValue(TEXT("Amplitude"),.32f);
  Panel->SetMaterial(0,MI);
  TArray<FVector2D> Lookup;
  for(int n=0;n<S.P.Num();n++){double X=(n+.5)/S.P.Num(),Hi=FMath::FloorToDouble(X*1024.)/1024.;Lookup.Emplace(Hi,X-Hi);}
  Panel->CreateMeshSection_LinearColor(0,S.P,S.I,S.N,S.UV,Lookup,{},{},S.C,S.T,false,false);
  auto* Sec=Panel->GetProcMeshSection(0);
  Bytes=Sec->ProcVertexBuffer.GetAllocatedSize()+Sec->ProcIndexBuffer.GetAllocatedSize();
  Gen=(FPlatformTime::Seconds()-T)*1000;
  Key->SetIntensity(3000);Rim->SetIntensity(2100);
  Frame=(Photo||Clip)?-48:-144; if((Photo||Clip)&&(V==4||V==5))for(int i=-144;i<-48;i++)S.Step(((i+144)%72)/24.,1./24.);
  UE_LOG(LogTemp,Display,TEXT("Study %s %d verts"),*Id,S.P.Num());
 }
 bool Tick(){
  int End=Photo?48:Clip?72:144;
  if(K<0||Frame>=End){
   if(++K==13){
    FFileHelper::SaveStringToFile(Out,*File(TEXT("Cloth.csv")));FPlatformMisc::RequestExit(false);return false;
   }
   Setup();
  }
  if(Photo&&Frame==24){Key->SetIntensity(650);Rim->SetIntensity(6800);}
  int Phase=(Frame+144)%72;
  if(Photo&&Frame>=9)Phase=9;
  double Now=FPlatformTime::Seconds(),Ms=(Now-Start)*1000;Start=Now;
  if((!Photo||Frame<=9)&&V!=6&&((V!=2&&V!=3)||O==0)){
   S.Step(Phase/24.,1./24.);Panel->UpdateMeshSection_LinearColor(0,S.P,S.N,S.UV,S.C,S.T,false);
  }
  if(V>=2&&V!=5)Panel->SetCustomPrimitiveDataFloat(0,Phase/24.f);
  double Cpu=(FPlatformTime::Seconds()-Now)*1000;
  if(Frame>=0){
   if(Clip){Shot=File(FString::Printf(TEXT("%s-%02d.jpg"),*Id,Frame));FScreenshotRequest::RequestScreenshot(false);}
   else if(Photo){if(Frame==22||Frame==47)FScreenshotRequest::RequestScreenshot(File(Id+(Frame==22?TEXT("-0.png"):TEXT("-1.png"))),false,false);}
   else{
    static double Ram=0;if(!Frame)Ram=FPlatformMemory::GetStats().UsedPhysical/1048576.;
    Out+=FString::Printf(TEXT("%s,%d,%.6f,%.6f,%.7f,%.5f,%d,%d,%lld,%lld,%.1f\n"),*Id,Frame,Ms,FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),Cpu,Gen,S.P.Num(),S.I.Num()/3,Bytes,Vat,Ram);
   }
  }
  Frame++;return true;
 }
};

static void Run(UWorld* W){
 auto D=MakeShared<FStudy>();
 FParse::Value(FCommandLine::Get(),TEXT("Study="),D->O);
 D->Photo=FParse::Param(FCommandLine::Get(),TEXT("Photo"));
 D->Clip=FParse::Param(FCommandLine::Get(),TEXT("Clip"));
 D->Reverse=FParse::Param(FCommandLine::Get(),TEXT("Reverse"));
 int O=D->O;
 FVector Root(0,0,5000);
 auto* A=W->SpawnActor<AActor>();
 auto* P=NewObject<UProceduralMeshComponent>(A);A->SetRootComponent(P);P->RegisterComponent();P->SetWorldLocation(Root);P->SetBoundsScale(3);P->SetCustomPrimitiveDataFloat(1,float(O));D->Panel=P;
 auto Parts=Props(O,0);
 Parts.Add({{0,0,-6},{2000,2000,12},{0,0,0},{.075f,.049f,.052f},false});
 Parts.Add({{-340,0,300},{10,2000,700},{0,0,0},{.084f,.064f,.09f},false});
 for(auto& Part:Parts){
 auto* Mesh=NewObject<UStaticMeshComponent>(A);
 Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Part.Sphere?TEXT("/Engine/BasicShapes/Sphere.Sphere"):TEXT("/Engine/BasicShapes/Cube.Cube")));
 auto* M=UMaterialInstanceDynamic::Create(Mat(TEXT("Prop")),Mesh);M->SetVectorParameterValue(TEXT("Tint"),Part.Color);Mesh->SetMaterial(0,M);
 Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Mesh->RegisterComponent();Mesh->SetWorldTransform(FTransform(Part.Rotation,Root+Part.Center,Part.Size/100.));
 }
 auto Light=[&](FVector Pos,FLinearColor Color,float Power){
 auto* L=CastChecked<UPointLightComponent>(W->SpawnActor<APointLight>(Root+Pos,FRotator::ZeroRotator)->GetLightComponent());
 L->SetMobility(EComponentMobility::Movable);L->SetIntensityUnits(ELightUnits::Lumens);L->SetIntensity(Power);L->SetLightColor(Color);L->SetAttenuationRadius(950);L->SetSourceRadius(24);return L;};
 D->Key=Light({205,-162,245},{1,.76f,.55f},3000);D->Rim=Light({-162,98,214},{1,.52f,.25f},2100);
 Light({145,200,170},{.43f,.58f,1},1250);
 double Z[]={110,95,115,53,92},Width[]={500,535,505,315,430},El[]={12,24,12,23,12};
 FVector Offset=FRotator(El[O],16,0).Vector()*Width[O]*2.05;
 auto* Cam=W->SpawnActor<ACameraActor>(Root+FVector(0,0,Z[O])+Offset,(-Offset).Rotation());
 auto* Lens=Cam->GetCameraComponent();Lens->SetFieldOfView(30);auto& Post=Lens->PostProcessSettings;
 Post.bOverride_AutoExposureMethod=true;Post.AutoExposureMethod=AEM_Manual;
 Post.bOverride_AutoExposureApplyPhysicalCameraExposure=true;Post.AutoExposureApplyPhysicalCameraExposure=false;
 Post.bOverride_AutoExposureBias=true;Post.AutoExposureBias=-2.65f;
 Post.bOverride_MotionBlurAmount=true;Post.MotionBlurAmount=0;
 W->GetFirstPlayerController()->SetViewTarget(Cam);
 if(D->Clip)UGameViewportClient::OnScreenshotCaptured().AddLambda([D](int32 X,int32 Y,const TArray<FColor>& Pixels){
 TArray64<uint8> Jpeg;verify(FImageUtils::CompressImage(Jpeg,TEXT("jpg"),FImageView(Pixels.GetData(),X,Y),93));FFileHelper::SaveArrayToFile(Jpeg,*D->Shot);});
 FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([D](float){return D->Tick();}));
}
static FAutoConsoleCommandWithWorld Command(TEXT("Lab.Measure"),TEXT("Cloth study"),FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
#endif
