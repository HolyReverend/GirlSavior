#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camera/GirlSaviorCameraChannels.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorAbyssDoorTest, "GirlSavior.Expeditions.AbyssDoors.SharedGate",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorAbyssDoorTest::RunTest(const FString& Parameters)
{
    const auto* Catalog = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraEncounterRebalancePacing.DA_ExpeditionAssembly_RescueLioraEncounterRebalancePacing"));
    const auto* Standard = Catalog ? Catalog->Standard.Get() : nullptr;
    const auto* Defaults = GetDefault<AGirlSaviorExpeditionRoomModule>();
    auto* Material = Cast<UMaterialInstanceConstant>(Defaults->GateMaterial);
    auto* Panel = Cast<UMaterialInstanceConstant>(Defaults->ClosedPanelMaterial);
    if (!TestNotNull(TEXT("Saved standard"), Standard) || !TestNotNull(TEXT("Gate instance"), Material)
        || !TestNotNull(TEXT("Closed fallback instance"), Panel)) { return false; }
    TestEqual(TEXT("Closed fallback asset"), Panel->GetName(), FString(TEXT("MI_AbyssClosedPanel")));
    TestEqual(TEXT("Door instance"), Material->GetName(), FString(TEXT("MI_AbyssDoor")));
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Gate world"), World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    TGuardValue<uint64> FixtureFrame(GFrameCounter, GFrameCounter + 1);
    const auto AdvanceFrame = [&](float DeltaSeconds)
    {
        ++GFrameCounter;
        World->Tick(LEVELTICK_All, DeltaSeconds);
    };
    auto* TooSmall = DuplicateObject<UGirlSaviorRoomConnectionStandard>(Standard, World);
    TooSmall->InsertJambReserveCm = 29;
    double TotalMs = 0;
    for (int32 Yaw = 0; Yaw < 4; ++Yaw)
    {
        const FVector Center(800 * Yaw, 350, 150);
        auto* Door = World->SpawnActor<AGirlSaviorCombatDoor>(Center, FRotator(0, Yaw * 90., 0));
        if (!TestNotNull(TEXT("Gate"), Door)) { return false; }
        Door->bStartsOpen = false;
        Door->DispatchBeginPlay();
        Door->EnableClosedPanelCameraFade(*Defaults->ClosedPanelMaterial);
        const FName Id(TEXT("Route.Link.07"));
        TestFalse(TEXT("Reject undersized reserve"), Door->TryInstallAbyssGate(*TooSmall, Material, 10, Id));
        TestTrue(TEXT("Fallback remains"), Door->Visual->IsVisible() && Door->Visual->IsQueryCollisionEnabled());
        TestTrue(TEXT("Fallback keeps its editable instance"), Door->Visual->GetMaterial(0) == Panel);
        const auto Install = [&]() { return Door->TryInstallAbyssGate(*Standard, Material, 10, Id); };
        const double Start = FPlatformTime::Seconds();
        if (!TestTrue(TEXT("Fit saved opening"), Install())) { return false; }
        TotalMs += 1000 * (FPlatformTime::Seconds() - Start);
        auto* Surface = Door->FindComponentByClass<UProceduralMeshComponent>();
        if (!TestNotNull(TEXT("Gate surface"), Surface)) { return false; }
        TestTrue(TEXT("Single section with no gameplay collision"), Surface->GetNumSections() == 1
            && Surface->GetMaterial(0) == Material && !Surface->IsQueryCollisionEnabled()
            && !Surface->CanEverAffectNavigation() && !Door->Visual->IsVisible() && !Door->Visual->IsQueryCollisionEnabled());
        TestTrue(TEXT("Floor pivot"), Surface->GetComponentLocation().Equals(Center - FVector(0,0,150)));
        const auto Travel = [&]() { return Surface->GetCustomPrimitiveData().Data[1]; };
        const auto CheckThreshold = [&](bool bClosed)
        {
            for (double Sign : {-1., 1.})
            {
                const FVector Offset = Door->GetActorForwardVector() * Sign * 250;
                const FVector Near = Center + Offset;
                const FVector Far = Center - Offset;
                TestEqual(TEXT("Crosses"), Door->Crosses(Near, Far, 34.f), bClosed);
                for (auto Channel : {GirlSaviorCombatChannels::HeroProjectile,
                    GirlSaviorCombatChannels::EnemyProjectile, GirlSaviorCombatChannels::Occluder})
                {
                    TestEqual(TEXT("Shot or sight"), World->LineTraceTestByChannel(Near, Far, Channel), bClosed);
                }
                TestEqual(TEXT("Pawn clearance"), World->SweepTestByChannel(Near, Far, FQuat::Identity, ECC_Pawn,
                    FCollisionShape::MakeCapsule(34, 96)), bClosed);
                TArray<FHitResult> Hits;
                using namespace GirlSaviorCamera;
                World->LineTraceMultiByChannel(Hits, Near, Far, OcclusionChannel);
                TestEqual(TEXT("Frame camera probe"), Hits.Num(), 1);
                for (const auto& Hit : Hits)
                {
                    TestTrue(TEXT("Foreground cut"), ResolveForegroundFadeTarget(Hit, Near, Far,
                        EOcclusionSample::WallOnly) == Surface);
                    TestNull(TEXT("Rear contact"), ResolveForegroundFadeTarget(Hit, Near, Center + Offset * .22,
                        EOcclusionSample::BodyOrWarning));
                }
            }
        };
        CheckThreshold(true);
        TestEqual(TEXT("Closed pose"), Travel(), 0.f);
        int32 Changes = 0;
        const auto Handle = Door->OnOpenChanged.AddLambda([&Changes] { ++Changes; });
        Door->SetOpen(true);
        AdvanceFrame(.1f);
        const float Partial = Travel();
        TestTrue(TEXT("Opening pose"), Partial > 0 && Partial < 174);
        Door->SetOpen(true);
        TestTrue(TEXT("Idempotent"), Changes == 1 && Travel() == Partial);
        Door->SetOpen(false);
        TestTrue(TEXT("Cancelled"), Changes == 2 && Travel() == 0 && !Door->IsActorTickEnabled());
        Door->SetOpen(true);
        for (int32 Frame = 0; Frame < 8; ++Frame) { AdvanceFrame(.05f); }
        TestTrue(TEXT("Finished"), Travel() == 174 && !Door->IsActorTickEnabled());
        CheckThreshold(false);
        Door->RestoreOpenState(false);
        Door->SetOpen(true);
        AdvanceFrame(.05f);
        Door->RestoreOpenState(true);
        TestTrue(TEXT("Equal restore cancels active motion"), Travel() == 174 && !Door->IsActorTickEnabled());
        Door->RestoreOpenState(false);
        Door->RestoreOpenState(true);
        TestTrue(TEXT("Open restore skips motion"), Travel() == 174 && !Door->IsActorTickEnabled());
        Door->OnOpenChanged.Remove(Handle);
        TestFalse(TEXT("Invalid retry"), Door->TryInstallAbyssGate(*Standard, nullptr, 10, Id));
        TestTrue(TEXT("Old surface retained"), Surface->IsRegistered());
        const auto State = Surface->GetCustomPrimitiveData().Data;
        if (!TestTrue(TEXT("Reinstall"), Install())) { return false; }
        TestFalse(TEXT("Old surface removed"), Surface->IsRegistered());
        TInlineComponentArray<UProceduralMeshComponent*> Surfaces(Door);
        if (!TestEqual(TEXT("No duplicate leaf"), Surfaces.Num(), 1)) { return false; }
        Surface = Surfaces[0];
        TestTrue(TEXT("Same seed and pose"), State == Surface->GetCustomPrimitiveData().Data);
        Door->SetOpen(false);
        CheckThreshold(true);
        Door->SetOpen(true);
        Door->Destroy();
        TestFalse(TEXT("Destroy while opening"), Surface->IsRegistered());
    }
    AddInfo(FString::Printf(TEXT("Four gate installations including registration %.3f ms"), TotalMs));
    return true;
}

#endif
