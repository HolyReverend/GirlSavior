#include "CoreMinimal.h"
#include "Expeditions/Rooms/GirlSaviorAbyssWallGeometry.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, Lab, "Lab");
#if WITH_EDITOR
#include "StaticMeshAttributes.h"
#include "MeshDescription.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/SavePackage.h"
#include "StaticMeshCompiler.h"
static FAutoConsoleCommand MakeAshlar(TEXT("Lab.Bake"),TEXT("Bake identical geometry"),FConsoleCommandDelegate::CreateLambda([](){
 const FString Name=TEXT("/Game/WallLab/SM_Ashlar");
 UPackage* Pkg=CreatePackage(*Name);
 auto* S=NewObject<UStaticMesh>(Pkg,TEXT("SM_Ashlar"),RF_Public|RF_Standalone);
 S->InitResources();
 S->AddSourceModel();
 auto& Build=S->GetSourceModel(0).BuildSettings;
 Build.bRecomputeNormals=false;Build.bRecomputeTangents=false;Build.bGenerateLightmapUVs=false;Build.bUseFullPrecisionUVs=true;
 auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Materials/Expeditions/MI_AbyssWall.MI_AbyssWall"));
 check(Mat);
 S->GetStaticMaterials().Add(FStaticMaterial(Mat,TEXT("Stone"),TEXT("Stone")));
 FMeshDescription M;
 FStaticMeshAttributes Attr(M);Attr.Register();
 auto Positions=Attr.GetVertexPositions();auto Normals=Attr.GetVertexInstanceNormals();auto UVs=Attr.GetVertexInstanceUVs();
 auto Colors=Attr.GetVertexInstanceColors();auto Tangents=Attr.GetVertexInstanceTangents();auto Signs=Attr.GetVertexInstanceBinormalSigns();
 UVs.SetNumChannels(2);
 auto Group=M.CreatePolygonGroup();Attr.GetPolygonGroupMaterialSlotNames()[Group]=TEXT("Stone");
 GirlSavior::AbyssWall::FMesh Data;
 verify(GirlSavior::AbyssWall::TryBuildSide(1200,GirlSavior::AbyssWall::ESideKind::Solid,GirlSavior::AbyssWall::EMotif::Plain,17,Data));
 TArray<FVertexInstanceID> Instances;
 for(int32 I=0;I<Data.Positions.Num();++I){
 auto V=M.CreateVertex();Positions[V]=FVector3f(Data.Positions[I]);auto ID=M.CreateVertexInstance(V);Instances.Add(ID);
 FVector N=Data.Normals[I];Normals[ID]=FVector3f(N);
 Tangents[ID]=FVector3f(FVector::CrossProduct(FMath::Abs(N.Z)<.99?FVector::UpVector:FVector::RightVector,N).GetSafeNormal()); Signs[ID]=1.f;
 const auto C=Data.Colors[I].ToFColor(false);FLinearColor L=C.ReinterpretAsLinear();
 Colors[ID]=FVector4f(L.R,L.G,L.B,L.A);
 UVs.Set(ID,0,FVector2f(Data.UVs[I]));UVs.Set(ID,1,FVector2f((Data.UVs[I]+FVector2D(791.,331.)*L.R)/256.));
 }
 for(int32 I=0;I<Data.Indices.Num();I+=3){
 TArray<FVertexInstanceID> Corners={Instances[Data.Indices[I]],Instances[Data.Indices[I+1]],Instances[Data.Indices[I+2]]};
 M.CreateTriangle(Group,Corners);
 }
 S->CreateMeshDescription(0,MoveTemp(M));S->CommitMeshDescription(0);
 S->GetNaniteSettings().bEnabled=true; S->GetNaniteSettings().bExplicitTangents=true;
 S->Build(false);FStaticMeshCompilingManager::Get().FinishAllCompilation();
 FAssetRegistryModule::AssetCreated(S);Pkg->MarkPackageDirty();
 FSavePackageArgs Save;Save.TopLevelFlags=RF_Public|RF_Standalone;
 const bool OK=UPackage::SavePackage(Pkg,S,*FPackageName::LongPackageNameToFilename(Name,TEXT(".uasset")),Save);
 UE_LOG(LogTemp,Display,TEXT("LAB_BAKE saved=%d valid=%d tris=%d"),OK,S->HasValidNaniteData(),S->GetNumNaniteTriangles());
}));
#endif
