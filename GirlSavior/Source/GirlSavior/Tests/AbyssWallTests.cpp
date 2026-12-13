#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camera/GirlSaviorCameraChannels.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorAbyssWallAssemblyTest, "GirlSavior.Expeditions.AbyssWalls.SavedModules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorAbyssWallAssemblyTest::RunTest(const FString& Parameters)
{
    const auto* Catalog = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraEncounterRebalancePacing.DA_ExpeditionAssembly_RescueLioraEncounterRebalancePacing"));
    const auto* Standard = Catalog ? Catalog->Standard.Get() : nullptr;
    if (!TestNotNull(TEXT("Saved metric connection standard"), Standard)) { return false; }
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Wall test world"), World)) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Door = World->SpawnActor<AGirlSaviorCombatDoor>();
    auto* Fade = GetDefault<AGirlSaviorExpeditionRoomModule>()->ClosedPanelMaterial.Get();
    if (!TestNotNull(TEXT("Gate"), Door) || !TestNotNull(TEXT("Gate fade"), Fade)) { return false; }
    Door->SetOpen(false);
    Door->EnableClosedPanelCameraFade(*Fade);
    TestTrue(TEXT("Generated panel responds to the near-floor samples"),
        Door->Visual->ComponentHasTag(GirlSaviorCamera::FadePanelTag) && Door->Visual->ComponentHasTag(TEXT("CameraFade")));
    for (bool bOpen : {false, true, false})
    {
        Door->SetOpen(bOpen);
        TArray<FHitResult> Hits;
        World->LineTraceMultiByChannel(Hits, FVector(-100, 0, 0), FVector(100, 0, 0), GirlSaviorCamera::OcclusionChannel);
        TestEqual(TEXT("Only closed panel participates in camera trace"), Hits.ContainsByPredicate([Door](const auto& Hit)
        {
            return Hit.GetComponent() == Door->Visual;
        }), !bOpen);
        TestTrue(TEXT("Bounds retain gameplay ownership"), Door->Bounds->IsQueryCollisionEnabled() == !bOpen
            && Door->Visual->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore);
        for (const FHitResult& Hit : Hits)
        {
            if (Hit.GetComponent() != Door->Visual) { continue; }
            const FVector Camera(-100, 0, 0);
            using namespace GirlSaviorCamera;
            TestTrue(TEXT("Panel between camera and hero fades"),
                ResolveForegroundFadeTarget(Hit, Camera, FVector(54, 0, 0), EOcclusionSample::WallOnly) == Door->Visual);
            TestNull(TEXT("Panel beyond hero stays solid"),
                ResolveForegroundFadeTarget(Hit, Camera, FVector(-54, 0, 0), EOcclusionSample::WallOnly));
        }
    }
    double TotalMs = 0;
    for (int32 HalfSpan : {600, 900, 1200})
    {
        const FString Suffix = HalfSpan == 600 ? TEXT("SmallStraight") : HalfSpan == 900 ? TEXT("MediumStraight") : TEXT("Straight");
        const FString Name = TEXT("BP_RescueRoomMetric") + Suffix;
        UClass* ModuleClass = LoadClass<AGirlSaviorExpeditionRoomModule>(nullptr,
            *FString::Printf(TEXT("/Game/Blueprints/Expeditions/Rooms/%s.%s_C"), *Name, *Name));
        if (!TestNotNull(Name, ModuleClass)) { return false; }
        for (int32 Yaw = 0; Yaw < 4; ++Yaw)
        {
            auto* Room = World->SpawnActor<AGirlSaviorExpeditionRoomModule>(ModuleClass,
                FVector(4000 * Yaw, HalfSpan * 12, 0), FRotator(0, 90 * Yaw, 0));
            if (!TestNotNull(TEXT("Placed room"), Room)) { return false; }
            TInlineComponentArray<UStaticMeshComponent*> Authored(Room);
            auto* Floor = Authored.FindByPredicate([](const auto* Mesh) { return Mesh->GetFName() == TEXT("Floor"); });
            if (!TestTrue(TEXT("Floor and saved material"), Floor && Cast<UMaterialInstanceConstant>(Room->WallMaterial)
                && Room->WallMaterial->GetName() == TEXT("MI_AbyssWall"))) { return false; }
            FGirlSaviorResolvedExpeditionRoom Placement;
            Placement.SlotId = TEXT("Walls.A");
            Placement.YawQuarterTurns = Yaw;
            Placement.ActiveOpeningIds = { TEXT("East") };
            FGirlSaviorResolvedExpeditionLayout Layout;
            Layout.Request.Seed = -37;
            Layout.WallCaps.Add({Placement.SlotId, TEXT("West")});
            auto& Link = Layout.Connections.AddDefaulted_GetRef();
            Link.Second = {Placement.SlotId, TEXT("East")};
            const auto Bind = [&]() { return Room->TryInstallStoneWalls(**Floor, Placement, *Standard, Layout); };
            const double Start = FPlatformTime::Seconds();
            if (!TestTrue(TEXT("East passage, West sealed"), Bind())) { return false; }
            TotalMs += (FPlatformTime::Seconds() - Start) * 1000;
            const auto CheckShell = [&]()
            {
                TInlineComponentArray<UProceduralMeshComponent*> Walls(Room);
                TestEqual(TEXT("One component per side"), Walls.Num(), 4);
                int32 Probes = 0;
                for (auto* Wall : Walls)
                {
                    TestTrue(TEXT("Visible stone, no gameplay geometry"), Wall->IsVisible()
                        && Wall->GetNumSections() == 1 && Wall->GetMaterial(0) == Room->WallMaterial
                        && Wall->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Wall->CanEverAffectNavigation());
                    for (USceneComponent* Probe : Wall->GetAttachChildren())
                    {
                        const auto* Box = Cast<UBoxComponent>(Probe);
                        TestTrue(TEXT("Camera-only child"), Box && Box->ComponentHasTag(GirlSaviorCamera::FadeParentTag)
                            && Box->GetCollisionResponseToChannel(GirlSaviorCamera::OcclusionChannel) == ECR_Overlap
                            && Box->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore && !Box->CanEverAffectNavigation());
                        ++Probes;
                    }
                }
                const bool bGate = Link.InsertKind == EGirlSaviorRoomInsert::Gate;
                TestEqual(TEXT("Camera boxes follow the opening shape"), Probes, bGate ? 6 : 10);
                for (auto* Part : Authored)
                {
                    if (Part->GetName().EndsWith(TEXT("Visual"))) { TestFalse(TEXT("Blockout suppressed"), Part->IsVisible()); }
                    if (Part->GetName().EndsWith(TEXT("Collision")))
                    {
                        TestTrue(TEXT("Physical blocker kept"), Part->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
                    }
                }
                const auto ProbeAt = [&](double X, double Z)
                {
                    TArray<FHitResult> Hits;
                    const FTransform Local = Room->GetActorTransform();
                    World->LineTraceMultiByChannel(Hits, Local.TransformPosition(FVector(0, 0, Z)),
                        Local.TransformPosition(FVector(X, 0, Z)), GirlSaviorCamera::OcclusionChannel);
                    return Hits.ContainsByPredicate([Room](const FHitResult& Hit)
                    {
                        return Hit.GetActor() == Room && Hit.GetComponent()->ComponentHasTag(GirlSaviorCamera::FadeParentTag);
                    });
                };
                TestFalse(TEXT("Open passage below reveal"), ProbeAt(HalfSpan + 10, 290));
                TestEqual(TEXT("Only gates have a rectangular lintel"), ProbeAt(HalfSpan + 10, 380), bGate);
                TestTrue(TEXT("Upper arch occludes"), ProbeAt(HalfSpan + 10, 490));
                TestTrue(TEXT("Capped side occludes"), ProbeAt(-HalfSpan - 10, 130));
                // At contact a 170 cm lateral foot sample reaches through the back wall.
                // Exercise both solid sides of the actual rotated kit, including warning rays.
                const FTransform Local = Room->GetActorTransform();
                for (double Sign : {-1., 1.})
                {
                    using namespace GirlSaviorCamera;
                    const FVector Hero = Local.TransformPosition(FVector(0, Sign * (HalfSpan - 75), 90));
                    const FVector Camera = Hero + Local.TransformVector(FVector(-900, -900, 920));
                    const FVector End = Hero + Local.TransformVector(FVector(-120, 120, -86));
                    TArray<FHitResult> Hits;
                    World->LineTraceMultiByChannel(Hits, Camera, End, OcclusionChannel);
                    const auto* WallHit = Hits.FindByPredicate([Room, Sign, &Local](const FHitResult& Hit)
                    {
                        const auto* Probe = Hit.GetComponent();
                        return Hit.GetActor() == Room && Probe && Probe->ComponentHasTag(FadeParentTag)
                            && Local.InverseTransformPosition(Probe->GetComponentLocation()).Y * Sign > 0;
                    });
                    if (!TestNotNull(TEXT("Offset ray really touches the selected wall"), WallHit)) { continue; }
                    for (auto Sample : {EOcclusionSample::BodyOrWarning, EOcclusionSample::WallOnly})
                    {
                        auto* Target = ResolveForegroundFadeTarget(*WallHit, Camera, Hero, Sample);
                        if (Sign > 0)
                        {
                            TestNull(TEXT("Rear wall remains full height at contact"), Target);
                        }
                        else
                        {
                            TestTrue(TEXT("Foreground wall still yields at contact"),
                                Target == WallHit->GetComponent()->GetAttachParent());
                        }
                    }
                }
            };
            CheckShell();
            TInlineComponentArray<UProceduralMeshComponent*> First(Room);
            Placement.ActiveOpeningIds.Add(TEXT("Missing"));
            TestFalse(TEXT("Reject unknown opening"), Bind());
            TestTrue(TEXT("Failed update preserves previous shell"), First.Num() == 4 && First[0]->IsRegistered());
            Placement.ActiveOpeningIds.Pop();
            Link.InsertKind = EGirlSaviorRoomInsert::Gate;
            TestTrue(TEXT("Rebind"), Bind());
            TestFalse(TEXT("Old side released"), First[0]->IsRegistered());
            CheckShell();
            auto* Side = Authored.FindByPredicate([](const auto* Mesh) { return Mesh->GetFName() == TEXT("NorthWallVisual"); });
            if (!TestNotNull(TEXT("North side"), Side)) { return false; }
            (*Side)->SetMobility(EComponentMobility::Movable);
            (*Side)->AddRelativeLocation(FVector(0, 10, 0));
            TestFalse(TEXT("Reject a kit with a mismatched inset"), Bind());
            CheckShell();
        }
    }
    AddInfo(FString::Printf(TEXT("12 first installations including registration %.2f ms total (Editor)"), TotalMs));
    return true;
}

#endif
