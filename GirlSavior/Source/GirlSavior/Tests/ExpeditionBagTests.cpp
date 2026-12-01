#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Encounters/GirlSaviorExpeditionBagWidget.h"
#include "Engine/DataTable.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/AutomationTest.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionBagProjectionTest, "GirlSavior.Expedition.Loot.BagProjection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionBagProjectionTest::RunTest(const FString& Parameters)
{
    const auto* Materials = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/Data/DataTables/DT_UpgradeMaterials.DT_UpgradeMaterials"));
    const auto* Weapons = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DataTables/Weapons/DT_Weapons.DT_Weapons"));
    if (!TestNotNull(TEXT("Authored material table"), Materials) || !TestNotNull(TEXT("Authored weapon table"), Weapons))
    {
        return false;
    }
    const FName ShardId(TEXT("TwilightAlloyShard"));
    const FName CoreId(TEXT("HardenedCore"));
    const FName ShotgunId(TEXT("Shotgun"));
    const auto BuildView = [&](const FGirlSaviorRunBagState& Bag)
    {
        return UGirlSaviorExpeditionBagWidget::BuildView(Bag, *Materials, Weapons, ShardId);
    };

    const auto Empty = BuildView({});
    TestTrue(TEXT("Empty bag has no rows but retains its group icons"), Empty.Rows.IsEmpty()
        && Empty.OrdinaryMaterial.Icon && Empty.SpecialMaterial.Icon);
    TestEqual(TEXT("Empty ordinary counter"), Empty.OrdinaryMaterial.Count, 0);
    TestEqual(TEXT("Empty find counter"), Empty.IndividualFindCount, 0);

    FGirlSaviorRunBagState Filled;
    const auto MaterialIds = Materials->GetRowNames();
    for (const FName Id : MaterialIds)
    {
        Filled.MaterialCounts.Add(Id, 1);
    }
    Filled.MaterialCounts.Add(ShardId, 6);
    Filled.MaterialCounts.Add(TEXT("UnknownMaterial"), 9);
    Filled.IndividualFinds.Add({FGuid::NewGuid(), EGirlSaviorRunFindKind::Weapon, ShotgunId, TEXT("Test.Shotgun")});
    const auto View = BuildView(Filled);
    if (!TestEqual(TEXT("All authored materials and the weapon render once"), View.Rows.Num(), MaterialIds.Num() + 1))
    {
        return false;
    }
    TestEqual(TEXT("Selected ordinary material follows the first counter"), View.Rows[0].DefinitionId, ShardId);
    TestEqual(TEXT("Selected special material follows the second counter"), View.Rows[1].DefinitionId, CoreId);
    TestEqual(TEXT("Ordinary row and counter read the same state"), View.Rows[0].Count, View.OrdinaryMaterial.Count);
    TestEqual(TEXT("Six shards shown"), View.OrdinaryMaterial.Count, 6);
    TestEqual(TEXT("One weapon find shown"), View.IndividualFindCount, 1);
    TestEqual(TEXT("Weapon follows all material rows"), View.Rows.Last().DefinitionId, ShotgunId);
    TestEqual(TEXT("Weapon stays a single find"), View.Rows.Last().Count, 1);
    TSet<FName> VisibleMaterialIds;
    for (const auto& Row : View.Rows)
    {
        TestTrue(*FString::Printf(TEXT("%s is positive and named"), *Row.DefinitionId.ToString()),
            Row.Count > 0 && !Row.DisplayName.IsEmpty());
        if (const auto* Material = Materials->FindRow<FGirlSaviorMaterialRow>(Row.DefinitionId, TEXT("Bag projection"), false))
        {
            TestTrue(TEXT("Material keeps its full catalog name, icon and accessible description"),
                Row.DisplayName.EqualTo(Material->DisplayName) && Row.Icon == Material->Icon
                && Row.Description.EqualTo(Material->Description));
            TestFalse(TEXT("A material appears only once"), VisibleMaterialIds.Contains(Row.DefinitionId));
            VisibleMaterialIds.Add(Row.DefinitionId);
        }
    }
    TestEqual(TEXT("Every authored material appears"), VisibleMaterialIds.Num(), MaterialIds.Num());
    Filled.MaterialCounts.Add(ShardId, -1);
    TestEqual(TEXT("Nonpositive material has no row"), BuildView(Filled).Rows.Num(), MaterialIds.Num());

    const auto* Profile = LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon"));
    if (!TestNotNull(TEXT("Authored weapon loot profile"), Profile))
    {
        return false;
    }
    const FName RoomId(TEXT("Test.Storage"));
    const FGirlSaviorRunLootInit Init{FGuid::NewGuid(), TEXT("Test.Bag"), {RoomId}, Profile};
    auto* Live = NewObject<UGirlSaviorExpeditionLootComponent>();
    auto* Restored = NewObject<UGirlSaviorExpeditionLootComponent>();
    FText Error;
    if (!TestTrue(TEXT("Initialize the source bag"), Live->TryInitializeRun(Init, Error))
        || !TestTrue(TEXT("Commit a real combat unit"), Live->RecordCreditedOrdinaryKill(RoomId, EGirlSaviorEnemyRole::Shooter))
        || !TestTrue(TEXT("Restore the captured source bag"), Restored->TryRestoreRunLoot(Init, Live->CaptureRunLoot(), Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("Initial view reads restored loot"), BuildView(Restored->GetBagState()).OrdinaryMaterial.Count, 1);
    int32 RefreshedCount = 0;
    Restored->OnLootCommitted.AddLambda([&](const FGirlSaviorLootCommit&)
    {
        RefreshedCount = BuildView(Restored->GetBagState()).OrdinaryMaterial.Count;
    });
    TestTrue(TEXT("Award after restore"), Restored->RecordCreditedOrdinaryKill(RoomId, EGirlSaviorEnemyRole::Shooter));
    TestEqual(TEXT("The award event publishes the new view immediately"), RefreshedCount, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionBagInputAssetsTest, "GirlSavior.Expedition.Loot.BagInputAssets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionBagInputAssetsTest::RunTest(const FString& Parameters)
{
    const auto* Action = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_ShowExpeditionBag.IA_ShowExpeditionBag"));
    const auto* Context = LoadObject<UInputMappingContext>(nullptr,
        TEXT("/Game/Input/IMC_ExpeditionInteraction.IMC_ExpeditionInteraction"));
    const auto* WidgetClass = LoadClass<UGirlSaviorExpeditionBagWidget>(nullptr,
        TEXT("/Game/Blueprints/Combat/UI/WBP_ExpeditionBag.WBP_ExpeditionBag_C"));
    if (!TestNotNull(TEXT("Bag input action"), Action) || !TestNotNull(TEXT("Expedition mapping context"), Context)
        || !TestNotNull(TEXT("Authored bag widget"), WidgetClass))
    {
        return false;
    }
    TestTrue(TEXT("Bag uses an immediate digital hold action"), Action->ValueType == EInputActionValueType::Boolean
        && Action->Triggers.IsEmpty() && !Action->bTriggerWhenPaused);
    const auto* Mapping = Context->GetMappings().FindByPredicate([Action](const FEnhancedActionKeyMapping& Entry)
    {
        return Entry.Action == Action;
    });
    TestTrue(TEXT("Tab and the stable player-mappable name are authored"), Mapping && Mapping->Key == EKeys::Tab
        && Mapping->GetMappingName() == FName(TEXT("Expedition.ShowBag")));
    return true;
}

#endif
