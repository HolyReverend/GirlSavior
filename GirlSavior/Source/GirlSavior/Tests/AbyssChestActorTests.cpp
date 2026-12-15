#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorChestActorTest, "GirlSavior.Expeditions.AbyssChests.RewardActor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorChestActorTest::RunTest(const FString& Parameters)
{
    UClass* Class = LoadClass<AGirlSaviorLootCache>(nullptr,
        TEXT("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache.BP_ExpeditionLootCache_C"));
    auto* Early = LoadObject<UGirlSaviorLootCacheDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_LootCache_ResourceGatheringEarly.DA_LootCache_ResourceGatheringEarly"));
    auto* Shared = LoadObject<UGirlSaviorLootCacheDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_LootCache_ResourceGatheringShared.DA_LootCache_ResourceGatheringShared"));
    if (!TestNotNull(TEXT("Saved Blueprint"), Class) || !TestNotNull(TEXT("Early data"), Early)
        || !TestNotNull(TEXT("Shared data"), Shared)) { return false; }
    TestTrue(TEXT("Different marked cache styles"), Early->ChestStyle == EGirlSaviorChestStyle::Supply
        && Shared->ChestStyle == EGirlSaviorChestStyle::Expedition);
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    TGuardValue<uint64> FrameGuard(GFrameCounter, GFrameCounter + 1);
    const auto Advance = [&]()
    {
        ++GFrameCounter;
        World->Tick(LEVELTICK_All, .125f);
    };

    double InstallMs = 0;
    float FirstOffset = -1;
    for (int32 Index = 0; Index < 6; ++Index)
    {
        auto* Cache = World->SpawnActor<AGirlSaviorLootCache>(Class, FVector(400*Index,0,0), FRotator(0,90*Index,0));
        if (!TestNotNull(TEXT("Spawn cache"), Cache)) { return false; }
        Cache->DispatchBeginPlay();
        Cache->CacheId = TEXT("ResourceGathering.Cache.Early");
        Cache->CacheDefinition = Early;
        const FGuid Run(46,1,2,3);
        const auto Style = static_cast<EGirlSaviorChestStyle>(Index);
        const double Start = FPlatformTime::Seconds();
        if (!TestTrue(TEXT("Install both parts"), Cache->TryInstallChestVisual(Run, Style))) { return false; }
        InstallMs += (FPlatformTime::Seconds()-Start)*1000;
        const auto FindPart = [&](FName Tag)
        {
            return Cache->FindComponentByTag<UProceduralMeshComponent>(Tag);
        };
        auto* Body = FindPart(TEXT("AbyssChestBody"));
        auto* Lid = FindPart(TEXT("AbyssChestLid"));
        if (!TestNotNull(TEXT("Body"), Body) || !TestNotNull(TEXT("Lid"), Lid)) { return false; }
        auto* Hinge = Lid->GetAttachParent();
        TestTrue(TEXT("Local mounts"), Body->GetAttachParent() == Cache->GetRootComponent()
            && Hinge && Hinge->GetFName() == TEXT("LidHinge") && Hinge->GetRelativeLocation().Equals(FVector(-32.5,0,42))
            && Lid->GetRelativeTransform().Equals(FTransform::Identity));
        TestTrue(TEXT("Original reach"), Cache->InteractionVolume->GetRelativeLocation().Equals(FVector(45,0,60))
            && Cache->InteractionVolume->GetUnscaledBoxExtent().Equals(FVector(31,43,60)));
        auto* Instance = Cast<UMaterialInstanceConstant>(Cache->ChestMaterial);
        if (!TestNotNull(TEXT("Saved chest material instance"), Instance)) { return false; }
        for (auto* Part : {Body, Lid})
        {
            TestTrue(TEXT("Visual only"), Part->GetNumSections() == 1 && !Part->IsQueryCollisionEnabled()
                && !Part->CanEverAffectNavigation() && Part->GetMaterial(0) == Instance
                && Instance->GetName() == TEXT("MI_AbyssChest"));
            const auto& Data = Part->GetCustomPrimitiveData().Data;
            if (!TestTrue(TEXT("Seed and family"), Data.Num() >= 2 && Data[1] == Index)) { return false; }
            if (FirstOffset < 0) { FirstOffset = Data[0]; }
            TestEqual(TEXT("Same run and ID regardless of orientation"), Data[0], FirstOffset);
        }
        TestTrue(TEXT("Idempotent"), Cache->TryInstallChestVisual(Run, Style) && FindPart(TEXT("AbyssChestLid")) == Lid);
        Lid->SetMaterial(0, Instance->GetMaterial());
        TestTrue(TEXT("Restoring a lid override keeps both meshes"), Cache->TryInstallChestVisual(Run, Style)
            && FindPart(TEXT("AbyssChestLid")) == Lid && FindPart(TEXT("AbyssChestBody")) == Body
            && Lid->GetMaterial(0) == Instance && Body->GetMaterial(0) == Instance);
        auto* Floor = FindObjectFast<UStaticMeshComponent>(Cache, TEXT("ChestFloor"));
        if (!TestNotNull(TEXT("Original floor"), Floor)) { return false; }
        TestFalse(TEXT("No duplicate case"), Floor->IsVisible());
        const auto Pose = [&](double Angle)
        {
            return Hinge->GetRelativeRotation().Quaternion().Equals(FRotator(Angle,0,0).Quaternion(), .001);
        };
        Cache->ApplyOpenedVisual(false, false);
        TestTrue(TEXT("Closed"), Pose(0));
        Cache->ApplyOpenedVisual(true, true);
        Advance();
        TestTrue(TEXT("Midpoint"), Pose(52.5));
        Cache->ApplyOpenedVisual(true, true);
        Advance();
        TestTrue(TEXT("Opened once"), Pose(105) && !Cache->IsActorTickEnabled());
        Cache->ApplyOpenedVisual(false, false);
        Cache->ApplyOpenedVisual(true, true);
        Advance();
        Cache->ApplyOpenedVisual(false, false);
        TestTrue(TEXT("Cold closed"), Pose(0) && !Cache->IsActorTickEnabled());
        Cache->ApplyOpenedVisual(true, true);
        Advance();
        Cache->SetActorHiddenInGame(true);
        Cache->ApplyOpenedVisual(true, false);
        TestTrue(TEXT("Cold open"), Pose(105) && !Cache->IsActorTickEnabled());
        TestTrue(TEXT("Replace while hidden"), Cache->TryInstallChestVisual(FGuid(46,2,2,3), Style)
            && Cache->IsHidden() && !IsValid(Body) && !IsValid(Lid) && Pose(105));
        TestTrue(TEXT("New run finish"), FindPart(TEXT("AbyssChestBody"))->GetCustomPrimitiveData().Data[0] != FirstOffset);
        TestEqual(TEXT("Two parts"), TInlineComponentArray<UProceduralMeshComponent*>(Cache).Num(), 2);
        auto* Finish = Cache->ChestMaterial.Get();
        Cache->ChestMaterial = Instance->GetMaterial();
        TestFalse(TEXT("Reject a directly assigned base material"), Cache->TryInstallChestVisual(Run, Style));
        Cache->ChestMaterial = nullptr;
        TestFalse(TEXT("Unavailable finish"), Cache->TryInstallChestVisual(Run, Style));
        TestTrue(TEXT("Box recovery"), Floor->IsVisible() && !Cache->FindComponentByClass<UProceduralMeshComponent>());
        Cache->ChestMaterial = Finish;
        if (!TestTrue(TEXT("Recover after fallback"), Cache->TryInstallChestVisual(Run, Style))) { return false; }
        Body = FindPart(TEXT("AbyssChestBody"));
        Lid = FindPart(TEXT("AbyssChestLid"));
        Cache->ApplyOpenedVisual(false, false);
        Cache->ApplyOpenedVisual(true, true);
        Advance();
        Cache->Destroy();
        TestTrue(TEXT("Teardown unregisters both moving and stationary parts"), !Body->IsRegistered() && !Lid->IsRegistered());
    }
    AddInfo(FString::Printf(TEXT("Six paired installations including registration %.3f ms"), InstallMs));
    return true;
}
#endif
