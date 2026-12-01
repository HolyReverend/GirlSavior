#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampPreparation.h"
#include "Camp/GirlSaviorWeaponLoadoutWidget.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampDraftTest, "GirlSavior.Camp.Preparation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// Exercise the same native draft functions used by the expedition table.
bool FGirlSaviorCampDraftTest::RunTest(const FString& Parameters)
{
    TestNotNull(TEXT("Authored weapon screen retains its native Blueprint parent"),
        LoadClass<UGirlSaviorWeaponLoadoutWidget>(nullptr, TEXT("/Game/Blueprints/Camp/UI/WBP_WeaponLoadout.WBP_WeaponLoadout_C")));
    for (const TCHAR* Name : {TEXT("GirlSaviorWeaponLoadoutWidget"), TEXT("GirlSaviorWeaponProfileSubsystem"),
        TEXT("GirlSaviorWeaponSaveGame")})
    {
        const FString Path = FString(TEXT("/Script/GirlSavior.")) + Name;
        TestNotNull(*Path, LoadObject<UClass>(nullptr, *Path));
    }
    for (const TCHAR* Name : {TEXT("GirlSaviorWeaponLoadout"), TEXT("GirlSaviorMaterialAward"), TEXT("GirlSaviorRunFind"),
        TEXT("GirlSaviorExpeditionSettlementRequest"), TEXT("GirlSaviorExpeditionResultReport"), TEXT("GirlSaviorRescueObjectiveReceipt")})
    {
        const FString Path = FString(TEXT("/Script/GirlSavior.")) + Name;
        TestNotNull(*Path, LoadObject<UScriptStruct>(nullptr, *Path));
    }
    const auto* SavedCatalog = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Camp catalog loads"), SavedCatalog))
    {
        return false;
    }

    FText Error;
    if (!TestTrue(TEXT("The saved Camp and authored expedition catalog validate"), SavedCatalog->Validate(Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    auto* Catalog = DuplicateObject(SavedCatalog, GetTransientPackage());
    Catalog->ExpeditionCatalog = nullptr;

    const FName Slow(TEXT("StaticTrace"));
    const FName Rate(TEXT("MechanismOverdrive"));
    const FName Barrier(TEXT("TravelersBarrier"));
    FGirlSaviorCampPreparation Draft;
    Draft.Begin(*Catalog);
    TestEqual(TEXT("The only mission is preselected"), Draft.GetMissionId(), Catalog->MissionId);
    TestEqual(TEXT("A fresh draft is empty"), Draft.GetAbilityIds().Num(), 0);
    FGirlSaviorSupportOffer First;
    FGirlSaviorSupportOffer Second;
    TestTrue(TEXT("An empty draft can launch"), Draft.ResolveForLaunch(*Catalog, First, Second, Error));
    TestTrue(TEXT("An unknown card is refused"),
        Draft.ToggleAbility(*Catalog, TEXT("Unavailable")) == EGirlSaviorCampSelectionChange::Unavailable);
    TestTrue(TEXT("First card is selected"),
        Draft.ToggleAbility(*Catalog, Rate) == EGirlSaviorCampSelectionChange::Selected);
    TestTrue(TEXT("One card can launch"), Draft.ResolveForLaunch(*Catalog, First, Second, Error));
    Draft.ToggleAbility(*Catalog, Slow);
    TestTrue(TEXT("Two different cards can launch"), Draft.ResolveForLaunch(*Catalog, First, Second, Error));
    TestTrue(TEXT("A third card is rejected"),
        Draft.ToggleAbility(*Catalog, Barrier) == EGirlSaviorCampSelectionChange::Full);
    TestTrue(TEXT("Reselecting a picked card removes it"),
        Draft.ToggleAbility(*Catalog, Rate) == EGirlSaviorCampSelectionChange::Removed);
    TestTrue(TEXT("Removing slot one preserves the occupied second slot"),
        Draft.GetAbilityIds().Num() == 2 && Draft.GetAbilityIds()[0].IsNone() && Draft.GetAbilityIds()[1] == Slow);
    TestTrue(TEXT("Toggling a new card fills the first vacant slot"),
        Draft.ToggleAbility(*Catalog, Barrier) == EGirlSaviorCampSelectionChange::Selected);
    TestEqual(TEXT("Replacement occupies the first slot"), Draft.GetAbilityIds()[0], Barrier);
    TestEqual(TEXT("Second slot keeps its original card"), Draft.GetAbilityIds()[1], Slow);
    TestTrue(TEXT("Replacement creates a valid pair"), Draft.ResolveForLaunch(*Catalog, First, Second, Error));
    Draft.ToggleAbility(*Catalog, Slow);
    Draft.ToggleAbility(*Catalog, Rate);
    TestTrue(TEXT("The last distinct pair also validates"), Draft.ResolveForLaunch(*Catalog, First, Second, Error));

    Draft.Begin(*Catalog);
    TestTrue(TEXT("The second slot accepts a heroine by itself"), Draft.TryAssignSupportSlot(*Catalog, 1, Rate));
    TestFalse(TEXT("The other slot rejects the same heroine"), Draft.TryAssignSupportSlot(*Catalog, 0, Rate));
    TestTrue(TEXT("Sparse selection launches"), Draft.ResolveForLaunch(*Catalog, First, Second, Error));
    TestTrue(TEXT("The first slot stays empty"), First.Heroine == nullptr);
    TestTrue(TEXT("The second slot has the selected heroine"), Second.Heroine != nullptr);
    TestTrue(TEXT("An empty ID cannot toggle a sparse slot"),
        Draft.ToggleAbility(*Catalog, NAME_None) == EGirlSaviorCampSelectionChange::Unavailable);
    TestTrue(TEXT("An unavailable card cannot fill a sparse slot"),
        Draft.ToggleAbility(*Catalog, TEXT("Unavailable")) == EGirlSaviorCampSelectionChange::Unavailable);
    TestTrue(TEXT("A toggle fills slot one after assigning slot two explicitly"),
        Draft.ToggleAbility(*Catalog, Slow) == EGirlSaviorCampSelectionChange::Selected
        && Draft.GetAbilityIds().Num() == 2 && Draft.GetAbilityIds()[0] == Slow && Draft.GetAbilityIds()[1] == Rate);
    TestTrue(TEXT("Explicit removal preserves the other toggle assignment"), Draft.TryAssignSupportSlot(*Catalog, 0, NAME_None)
        && Draft.GetAbilityIds().Num() == 2 && Draft.GetAbilityIds()[0].IsNone() && Draft.GetAbilityIds()[1] == Rate);
    TestTrue(TEXT("Removing the second slot clears the selection"), Draft.TryAssignSupportSlot(*Catalog, 1, NAME_None));
    TestTrue(TEXT("No occupied slots remain"), Draft.GetAbilityIds().IsEmpty());

    const FName ValidSeed[] = {Barrier, Slow};
    Draft.Begin(*Catalog, ValidSeed);
    TestEqual(TEXT("A valid remembered pair seeds the draft"), Draft.GetAbilityIds().Num(), 2);
    const FName InvalidSeed[] = {Rate, Rate};
    Draft.Begin(*Catalog, InvalidSeed);
    TestTrue(TEXT("An invalid remembered pair is discarded atomically"), Draft.GetAbilityIds().IsEmpty());

    auto* ChangedCatalog = DuplicateObject(Catalog, GetTransientPackage());
    Draft.Begin(*ChangedCatalog, ValidSeed);
    ChangedCatalog->MissionId = TEXT("ChangedMission");
    TestFalse(TEXT("A mismatched mission cannot launch"),
        Draft.ResolveForLaunch(*ChangedCatalog, First, Second, Error));
    return true;
}

#endif
