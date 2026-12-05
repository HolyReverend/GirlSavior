#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPreparation.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"

namespace
{
UGirlSaviorExpeditionDefinition* MakeGatheringDefinition(UGirlSaviorCombatLootProfile* Profile, FName SpecialMaterialId)
{
    using ERoomRule = EGirlSaviorExpeditionRoomRule;
    auto* Definition = NewObject<UGirlSaviorExpeditionDefinition>();
    Definition->Mode = EGirlSaviorExpeditionMode::ResourceGathering;
    Definition->RouteTopology = EGirlSaviorExpeditionRouteTopology::FixedTwoBranchResourceGathering;
    Definition->MissionId = TEXT("ResourceGathering.Fixture");
    Definition->DisplayName = FText::FromString(TEXT("Gathering fixture"));
    Definition->Description = FText::FromString(TEXT("Open the two marked caches."));
    Definition->LocationIcon = NewObject<UTexture2D>(Definition);
    Definition->EnemyRoles = {EGirlSaviorEnemyRole::Pursuer};
    Definition->DestinationMap = TSoftObjectPtr<UWorld>(
        FSoftObjectPath(TEXT("/Game/Maps/TestMaps/SupplyVault.SupplyVault")));
    Definition->Rooms = {
        {TEXT("Final"), ERoomRule::RewardRoom},
        {TEXT("Approach"), ERoomRule::PassThrough},
        {TEXT("Entry"), ERoomRule::PassThrough}
    };
    Definition->CombatLootProfile = Profile;
    Definition->ResourceGathering.ObjectiveId = TEXT("Gathering.OpenMarkedCaches");
    Definition->ResourceGathering.EarlyTargetCacheId = TEXT("Gathering.Cache.Early");
    Definition->ResourceGathering.SharedTargetCacheId = TEXT("Gathering.Cache.Shared");
    Definition->ResourceGathering.ObjectiveAwards = {
        {TEXT("MountingAssembly"), 1}, {SpecialMaterialId, 1}, {TEXT("BuildingMaterials"), 6}
    };
    return Definition;
}

UGirlSaviorCombatLootProfile* LoadWeaponGatheringProfile()
{
    return LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon"));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorResourceGatheringDefinitionTest,
    "GirlSavior.Expeditions.ResourceGathering.Definition", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorResourceGatheringDefinitionTest::RunTest(const FString& Parameters)
{
    auto* Weapon = LoadWeaponGatheringProfile();
    auto* Support = LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Support.DA_CombatLoot_Support"));
    if (!TestNotNull(TEXT("Saved Weapon loot profile"), Weapon) || !TestNotNull(TEXT("Saved Support loot profile"), Support))
    {
        return false;
    }

    auto* Definition = MakeGatheringDefinition(Weapon, TEXT("HardenedCore"));
    FText Error;
    TestTrue(TEXT("Weapon gathering accepts an unordered room manifest"), Definition->ValidateDefinition(Error));
    const auto Spec = Definition->MakeSpec();
    TestEqual(TEXT("First canonical award is BuildingMaterials"), Spec.ResourceGathering.ObjectiveAwards[0].MaterialId,
        FName(TEXT("BuildingMaterials")));
    TestFalse(TEXT("Gathering does not use Weapon Search replay"), Spec.CanReplayForResources());
    TestTrue(TEXT("Support gathering accepts its own materials"),
        MakeGatheringDefinition(Support, TEXT("ResonancePrism"))->ValidateDefinition(Error));

    auto Invalid = Spec;
    Invalid.ResourceGathering.EarlyTargetCacheId = NAME_None;
    TestFalse(TEXT("Missing early cache"), Invalid.ValidateResourceGathering(Error));
    Invalid = Spec;
    Invalid.ResourceGathering.SharedTargetCacheId = Invalid.ResourceGathering.EarlyTargetCacheId;
    TestFalse(TEXT("Reused target ID"), Invalid.ValidateResourceGathering(Error));
    Invalid = Spec;
    Invalid.ResourceGathering.SharedTargetCacheId = TEXT("cache id");
    TestFalse(TEXT("Unstable target ID"), Invalid.ValidateResourceGathering(Error));
    Invalid = Spec;
    Invalid.ResourceGathering.ObjectiveId = Invalid.Rooms[0].RoomId;
    TestFalse(TEXT("Objective and room share an ID"), Invalid.ValidateResourceGathering(Error));
    Invalid = Spec;
    const FGirlSaviorMaterialAward DuplicateAward = Invalid.ResourceGathering.ObjectiveAwards.Last();
    Invalid.ResourceGathering.ObjectiveAwards.Add(DuplicateAward);
    TestFalse(TEXT("Duplicate award"), Invalid.ValidateResourceGathering(Error));
    Invalid = Spec;
    Invalid.ResourceGathering.ObjectiveAwards[0].Count = 0;
    TestFalse(TEXT("Nonpositive award"), Invalid.ValidateResourceGathering(Error));
    Invalid = Spec;
    Invalid.ResourceGathering.ObjectiveAwards = {{TEXT("MissingMaterial"), 1}};
    TestFalse(TEXT("Unknown award material"), Invalid.ValidateResourceGathering(Error));
    Invalid = Spec;
    Invalid.ResourceGathering.ObjectiveAwards = {{TEXT("ResonancePrism"), 1}};
    TestFalse(TEXT("Support award on a Weapon profile"), Invalid.ValidateResourceGathering(Error));
    Invalid = Spec;
    Invalid.CombatLootProfile = nullptr;
    TestFalse(TEXT("Gathering without a profile"), Invalid.ValidateResourceGathering(Error));
    Invalid = Spec;
    Invalid.RouteTopology = EGirlSaviorExpeditionRouteTopology::Linear;
    TestFalse(TEXT("Gathering with a linear topology"), Invalid.ValidateResourceGathering(Error));
    Invalid = Spec;
    Invalid.Rooms[1].Rule = EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies;
    TestFalse(TEXT("Gathering route cannot add a mandatory combat door"), Invalid.ValidateResourceGathering(Error));
    Invalid = Spec;
    Invalid.Mode = EGirlSaviorExpeditionMode::CombatClear;
    TestFalse(TEXT("Gathering settings on Combat Clear"), Invalid.ValidateResourceGathering(Error));
    Invalid = Spec;
    Invalid.FixedPuzzleId = TEXT("Unrelated.Puzzle");
    TestFalse(TEXT("Gathering with an unrelated objective override"), Invalid.ValidateResourceGathering(Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorResourceGatheringLaunchTest,
    "GirlSavior.Expeditions.ResourceGathering.Launch", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorResourceGatheringLaunchTest::RunTest(const FString& Parameters)
{
    const auto* SavedCamp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    auto* Weapon = LoadWeaponGatheringProfile();
    if (!TestNotNull(TEXT("Saved Camp"), SavedCamp) || !TestNotNull(TEXT("Saved Weapon loot profile"), Weapon))
    {
        return false;
    }
    auto* Definition = MakeGatheringDefinition(Weapon, TEXT("HardenedCore"));
    auto* CampDefinition = DuplicateObject(SavedCamp, GetTransientPackage());
    auto* Catalog = NewObject<UGirlSaviorExpeditionCatalog>(CampDefinition);
    Catalog->Expeditions = {Definition};
    CampDefinition->ExpeditionCatalog = Catalog;

    FGirlSaviorCampPreparation Preparation;
    Preparation.Begin(*CampDefinition);
    FText Error;
    if (!TestTrue(TEXT("Starter Camp resolves the gathering card"),
        Preparation.SelectMission(Definition->MissionId, *CampDefinition, Error)))
    {
        AddInfo(Error.ToString());
        return false;
    }
    auto* Instance = NewObject<UGameInstance>();
    auto* Session = NewObject<UGirlSaviorExpeditionSessionSubsystem>(Instance);
    auto* Profile = NewObject<UGirlSaviorWeaponProfileSubsystem>(Instance);
    Profile->SetTestStorage(FGuid::NewGuid(), false, true);
    Session->SetWeaponProfileForTest(Profile);
    const auto MakeWorld = [Instance](const TSoftObjectPtr<UWorld>& Map, int32 Prefix)
    {
        const FString Name = UWorld::ConvertToPIEPackageName(Map.ToSoftObjectPath().GetLongPackageName(), Prefix);
        auto* World = UWorld::CreateWorld(EWorldType::PIE, false, NAME_None, CreatePackage(*Name));
        if (World)
        {
            World->SetGameInstance(Instance);
        }
        return World;
    };
    auto* CampWorld = MakeWorld(CampDefinition->CampMap, 64011);
    auto* RouteWorld = MakeWorld(Definition->DestinationMap, 64012);
    ON_SCOPE_EXIT
    {
        if (CampWorld) { CampWorld->DestroyWorld(false); }
        if (RouteWorld) { RouteWorld->DestroyWorld(false); }
    };
    if (!TestNotNull(TEXT("Camp travel fixture"), CampWorld) || !TestNotNull(TEXT("Route travel fixture"), RouteWorld))
    {
        return false;
    }
    FString Options;
    const auto Capture = [&Options](UWorld&, const TSoftObjectPtr<UWorld>&, const FString& Token)
    {
        Options = TEXT("?") + Token;
        return true;
    };
    Session->SetNextDispatchForTest(Capture);
    if (!TestTrue(TEXT("Fresh campaign departs with empty support"),
        Preparation.RequestExpeditionLaunch(*CampWorld, *CampDefinition, *Session, Error)))
    {
        AddInfo(Error.ToString());
        return false;
    }
    FGirlSaviorExpeditionLaunch Claimed;
    if (!TestTrue(TEXT("Trusted route claims the gathering departure"),
        Session->ClaimLaunch(*RouteWorld, Options, Claimed, Error) == EGirlSaviorExpeditionClaim::Claimed))
    {
        AddInfo(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Gathering retains its own mode with a new run ID and no replay flag"),
        Claimed.RunId.IsValid() && Claimed.MissionSpec.Mode == EGirlSaviorExpeditionMode::ResourceGathering
        && !Claimed.bReplayForResources);
    TestTrue(TEXT("Confirmed loadout contains the starter weapon and no support"),
        Claimed.WeaponSlots.ContainsByPredicate([](const FGirlSaviorResolvedWeaponSlot& Slot)
        {
            return Slot.WeaponId == GirlSavior::Weapons::GetStarterWeaponId();
        }) && Claimed.SupportSlots.IsEmpty());
    const FGuid FirstRunId = Claimed.RunId;
    Session->SetNextDispatchForTest(Capture);
    if (!TestTrue(TEXT("Fixture can return to Camp from recovery"),
        Session->EnterRecovery(*RouteWorld, FirstRunId, FText::GetEmpty()) && Session->RequestReturn(*RouteWorld, Error)))
    {
        return false;
    }
    Session->NotifyCampReady(*CampWorld);
    Session->SetNextDispatchForTest(Capture);
    TestTrue(TEXT("Later departure admits a different run ID"),
        Preparation.RequestExpeditionLaunch(*CampWorld, *CampDefinition, *Session, Error)
        && Session->ClaimLaunch(*RouteWorld, Options, Claimed, Error) == EGirlSaviorExpeditionClaim::Claimed
        && Claimed.RunId.IsValid() && Claimed.RunId != FirstRunId);
    return true;
}

#endif
