from pathlib import Path
import sys
a=Path(__file__).resolve().parent
b=a.parent/'AbyssWalls44/Bench/Instrumented'
s=a.parents[1]/'Source/GirlSavior'
r=s/'Expeditions/Rooms'
for path in [s/'GirlSavior.Build.cs',r/'GeneratedExpeditionPIEProbe.cpp',r/'GirlSaviorExpeditionLayoutMaterializer.cpp']:
    old=a/'Original'/path.name
    new=a/'Instrumented'/path.name
    if 'restore' in sys.argv:
        assert path.read_bytes()==new.read_bytes()
        path.write_bytes(old.read_bytes())
        continue
    for d in (old,new): d.parent.mkdir(exist_ok=True)
    if old.exists(): assert old.read_bytes()==path.read_bytes()
    old.write_bytes(path.read_bytes())
    t=path.read_text()
    if path.suffix=='.cs':
        t=t.replace('PrivateDependencyModuleNames.Add("ProceduralMeshComponent");','PrivateDependencyModuleNames.AddRange(new string[] { "ProceduralMeshComponent", "RHI", "RenderCore" });')
    elif 'Probe' in path.name:
        orig=(b/path.name).read_text()
        block=orig[orig.rindex('        if (bRecordMatches',0,orig.index('TEXT("BenchWallCost")')):orig.rindex('        if (bRecordMatches',0,orig.index('TEXT("GirlSaviorWitnessCombat")'))]
        block=block.replace('{-6140,-4800,90.15}', '{-6140,-4800,90.15},{5100,-10810,90.15},{5100,-10220,90.15}').replace('Index < 3600','Index < 5400')
        at=t.rindex('        if (bRecordMatches',0,t.index('TEXT("GirlSaviorWitnessCombat")'))
        t=t[:at]+block+t[at:]
        t=t.replace('#include "Algo/Compare.h"',orig[orig.index('#include "Algo/Compare.h"'):orig.index('#include "Blueprint/WidgetBlueprintLibrary.h"')])
    else:
        t='#include "ProceduralMeshComponent.h"\n#include "Engine/StaticMesh.h"\n#include "StaticMeshResources.h"\n'+t
        for start,end,who,label in [('if (Placement.RoleId == TEXT("BetrayingFloor"))','if (!Module->TryInstallStoneWalls','Module','Floor'),('if (!Module->TryInstallStoneWalls','if (!Meshes.ContainsByPredicate','Module','Wall'),('if (!Door->TryInstallAbyssGate','Gate = Door;','Door','Door')]:
            idx=t.index(start,t.index('Missing floor in module'))
            stop=t.index(end,idx)
            log='''UE_LOG(LogTemp, Display, TEXT("SETUPCOST LABEL %.6f"),(FPlatformTime::Seconds()-StartLABEL)*1000);
            '''
            if label=="Floor":
                log+='''if ((*Slab)->GetStaticMesh()->GetRenderData())
                UE_LOG(LogTemp,Display,TEXT("KIT Floor %s %d %d %lld"),*GetNameSafe((*Slab)->GetMaterial(0)),
                    int32((*Slab)->GetStaticMesh()->GetRenderData()->LODResources[0].GetNumTriangles()),
                    int32((*Slab)->GetStaticMesh()->GetRenderData()->LODResources[0].GetNumVertices()),
                    int64((*Slab)->GetStaticMesh()->GetResourceSizeBytes(EResourceSizeMode::Exclusive)));
            '''
            else:
                log+='''for(auto* PartMesh : TInlineComponentArray<UProceduralMeshComponent*>(OWNER))
                for(int32 PartSection=0; PartSection<PartMesh->GetNumSections(); ++PartSection)
                {
                    const auto* Data=PartMesh->GetProcMeshSection(PartSection);
                    UE_LOG(LogTemp,Display,TEXT("KIT LABEL %s %d %d %lld"),*GetNameSafe(PartMesh->GetMaterial(PartSection)),
                        Data->ProcIndexBuffer.Num()/3,Data->ProcVertexBuffer.Num(),
                        int64(Data->ProcIndexBuffer.GetAllocatedSize()+Data->ProcVertexBuffer.GetAllocatedSize()));
                }
            '''
            t=t[:idx]+'const double Start'+label+'=FPlatformTime::Seconds();\n        '+t[idx:stop]+log.replace('LABEL',label).replace('OWNER',who)+t[stop:]
    new.write_text(t)
    path.write_bytes(new.read_bytes())
    print(path)

