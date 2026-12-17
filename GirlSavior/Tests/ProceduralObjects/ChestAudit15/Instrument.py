from pathlib import Path
import sys
a=Path(__file__).parent.resolve()
s=a.parents[1]/'Source/GirlSavior'
lab=s/'Tests/ChestLab/ExpeditionChestLab.cpp'
dep=s/'GirlSavior.Build.cs'
for f in [lab,dep]:
 old=a/'Original'/f.name
 temp=a/'Bench'/f.name
 if 'restore' in sys.argv:
    assert f.read_bytes()==temp.read_bytes()
    f.write_bytes(old.read_bytes())
    continue
 assert old.read_bytes()==f.read_bytes()
 temp.parent.mkdir(exist_ok=True)
 code=old.read_text()
 if f==dep:
    code=code.replace('PrivateDependencyModuleNames.Add("ProceduralMeshComponent");','PrivateDependencyModuleNames.AddRange(new string[] { "ProceduralMeshComponent", "RHI", "RenderCore" });')
 else:
    code=code.replace('#if WITH_EDITOR','#if WITH_EDITOR || UE_BUILD_DEVELOPMENT\n#include "DynamicRHI.h"\n#include "RenderTimer.h"\n#include "UnrealClient.h"\n#include "ProceduralMeshComponent.h"\n#include "Expeditions/Loot/GirlSaviorChestGeometry.h"')
    code=code.replace('        Cache->TryInstallChestVisual(FGuid(46, 1','        const double InstallStart=FPlatformTime::Seconds();\n        Cache->TryInstallChestVisual(FGuid(46, 1')
    code=code.replace('        Chests.Add(Cache);',r'''        const double InstallMs=(FPlatformTime::Seconds()-InstallStart)*1000;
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
        UE_LOG(LogTemp,Display,TEXT("REWARD %d %d %d %lld %.6f %.6f"),Index,Tris,Verts,Bytes,InstallMs,(FPlatformTime::Seconds()-GenerateStart)*1000/128);''')
    code=code.replace('    Chests[0]->ChestMaterial->EnsureIsComplete();','#if WITH_EDITOR\n    Chests[0]->ChestMaterial->EnsureIsComplete();\n#endif')
    code=code.replace('        Component->SetAttenuationRadius(1500);','        Component->SetAttenuationRadius(1500);\n        return Lamp;').replace('    Light({300,','    auto* MainLamp=Light({300,')
    code=code[:code.index('    FTSTicker::')]+r'''    const bool Photos=FParse::Param(FCommandLine::Get(),TEXT("PhotoChest"));
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
        [Chests, Photos, Cam=TWeakObjectPtr<ACameraActor>(Camera), Lamp=TWeakObjectPtr<APointLight>(MainLamp), Origin,Eye](float)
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

'''+code[code.index('static FAutoConsoleCommandWithWorld'):]
    code=code.replace('MainLamp), Origin,Eye]', 'MainLamp)]')
 temp.write_text(code)
 f.write_bytes(temp.read_bytes())

