#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorAbyssFloorTest, "GirlSavior.Expeditions.AbyssFloor.SavedModuleBindings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorAbyssFloorTest::RunTest(const FString& Parameters)
{
    const auto* Catalog = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraEncounterRebalancePacing.DA_ExpeditionAssembly_RescueLioraEncounterRebalancePacing"));
    const auto* Standard = Catalog ? Catalog->Standard.Get() : nullptr;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Floor test world"), World)) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    if (!TestNotNull(TEXT("Saved opening standard"), Standard)) { return false; }

    for (int32 HalfSpanCm : {600, 900, 1200})
    {
        const FString Suffix = HalfSpanCm == 600 ? TEXT("SmallStraight") :
            HalfSpanCm == 900 ? TEXT("MediumStraight") : TEXT("Straight");
        const FString Name = TEXT("BP_RescueRoomMetric") + Suffix;
        UClass* ModuleClass = LoadClass<AGirlSaviorExpeditionRoomModule>(nullptr,
            *FString::Printf(TEXT("/Game/Blueprints/Expeditions/Rooms/%s.%s_C"), *Name, *Name));
        if (!TestNotNull(Name, ModuleClass)) { return false; }
        for (int32 Yaw = 0; Yaw < 4; ++Yaw)
        {
            auto* Module = World->SpawnActor<AGirlSaviorExpeditionRoomModule>(
                ModuleClass, FVector::ZeroVector, FRotator(0, 90 * Yaw, 0));
            if (!TestNotNull(TEXT("Placed module"), Module)) { return false; }
            TInlineComponentArray<UStaticMeshComponent*> Meshes(Module);
            auto* Slot = Meshes.FindByPredicate([](const auto* Mesh) { return Mesh->GetFName() == TEXT("Floor"); });
            if (!TestTrue(TEXT("Saved floor and material"), Slot && Cast<UMaterialInstanceConstant>((*Slot)->GetMaterial(0))
                && (*Slot)->GetMaterial(0)->GetName() == TEXT("MI_AbyssFloor"))) { return false; }
            auto& Floor = **Slot;
            FGirlSaviorResolvedExpeditionRoom Placement;
            Placement.YawQuarterTurns = Yaw;
            Placement.ActiveOpeningIds = {TEXT("East")};
            const auto Bind = [&](int32 Seed) { return Module->TryConfigureStoneFloor(Floor, Placement, *Standard, Seed); };
            if (!TestTrue(TEXT("East connected, West capped"), Bind(-2))) { return false; }
            const auto Original = Floor.GetCustomPrimitiveData().Data;
            if (!TestTrue(TEXT("Both parameter vectors present"), Original.Num() >= 7)) { return false; }
            TestTrue(TEXT("Room half span and clear half width match the kit"),
                Original[0] == HalfSpanCm && Original[1] == HalfSpanCm && Original[2] == 170.f);
            TestEqual(TEXT("Only the rotated active side receives a sill"), Original[4], float(1 << Yaw));
            TestTrue(TEXT("Signed seed retains all bits"), Original[5] == 65534.f && Original[6] == 65535.f);
            TestTrue(TEXT("Other run changes both seed halves"), Bind(1)
                && Floor.GetCustomPrimitiveData().Data[5] == 1.f && Floor.GetCustomPrimitiveData().Data[6] == 0.f);
            TestTrue(TEXT("Same placement restores exact inputs"), Bind(-2) && Original == Floor.GetCustomPrimitiveData().Data);
            Placement.ActiveOpeningIds.Add(TEXT("Unknown"));
            TestFalse(TEXT("Reject unknown side"), Bind(0));
            TestTrue(TEXT("Rejected binding is atomic"), Original == Floor.GetCustomPrimitiveData().Data);
            Placement.ActiveOpeningIds[1] = TEXT("West");
            TestTrue(TEXT("Opposing doors"), Bind(0) && Floor.GetCustomPrimitiveData().Data[4] == (Yaw % 2 ? 10.f : 5.f));
            TestTrue(TEXT("Walkable slab unchanged"), Floor.GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block
                && FMath::IsNearlyZero(Floor.Bounds.GetBox().Max.Z, 0.01));
        }
    }
    return true;
}

#endif
