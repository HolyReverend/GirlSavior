#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampConstruction.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorCampaignSlotStorage.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "UObject/StrongObjectPtr.h"

namespace GirlSavior::CampConstructionTests
{
namespace
{
using EBuilding = EGirlSaviorCampBuilding;
using EOfferState = EGirlSaviorCampConstructionOfferState;
using ENextAction = EGirlSaviorCampConstructionNextAction;
using GirlSavior::CampConstruction::EvaluateCampConstructionOffer;

const FName BuildingMaterials(TEXT("BuildingMaterials"));
const FName MountingAssembly(TEXT("MountingAssembly"));
const FName Liora(TEXT("Liora"));
const FName Ida(TEXT("Ida"));

UDataTable* MakeConstructionMaterialTable(UGirlSaviorCampDefinition& Camp)
{
    auto* Table = NewObject<UDataTable>(&Camp);
    Table->RowStruct = FGirlSaviorMaterialRow::StaticStruct();
    FGirlSaviorMaterialRow Row;
    Row.Group = EGirlSaviorMaterialGroup::Construction;
    Row.DisplayName = FText::FromString(TEXT("Building Materials"));
    Table->AddRow(BuildingMaterials, Row);
    Row.DisplayName = FText::FromString(TEXT("Mounting Assembly"));
    Row.DisplayOrder = 2;
    Table->AddRow(MountingAssembly, Row);
    return Table;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampConstructionRulesTest,
    "GirlSavior.Camp.Construction.Rules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampConstructionRulesTest::RunTest(const FString& Parameters)
{
    const TStrongObjectPtr<UGirlSaviorCampDefinition> Camp(NewObject<UGirlSaviorCampDefinition>());
    Camp->ConstructionMaterialTable = MakeConstructionMaterialTable(*Camp.Get());
    for (const FName HeroineId : {Liora, Ida})
    {
        auto* Heroine = NewObject<UGirlSaviorHeroineDefinition>(Camp.Get());
        Heroine->HeroineId = HeroineId;
        Camp->Roster.Add(Heroine);
    }

    FGirlSaviorCampaignState State;
    const auto CheckOffer = [this, &State, &Camp](const TCHAR* Scenario, EBuilding Building,
        int32 CurrentLevel, int32 TargetLevel, EOfferState ExpectedState, ENextAction ExpectedAction)
    {
        auto Offer = EvaluateCampConstructionOffer(State, *Camp.Get(), Building);
        const FString Label = FString::Printf(TEXT("%s %s"), Scenario,
            Building == EBuilding::ExpeditionTable ? TEXT("Table") : TEXT("Shelter"));
        TestEqual(Label + TEXT(" current level"), Offer.CurrentLevel, CurrentLevel);
        TestEqual(Label + TEXT(" target level"), Offer.TargetLevel, TargetLevel);
        TestEqual(Label + TEXT(" state"), Offer.State, ExpectedState);
        TestEqual(Label + TEXT(" next action"), Offer.NextAction, ExpectedAction);
        return Offer;
    };
    const auto CheckLine = [this](const TCHAR* Label, const FGirlSaviorCampConstructionOfferView& Offer,
        int32 Index, FName MaterialId, int32 Cost, int32 Stock, int32 Missing, int32 Remainder)
    {
        if (!TestTrue(FString(Label) + TEXT(" line exists"), Offer.Materials.IsValidIndex(Index)))
        {
            return;
        }
        const auto& Line = Offer.Materials[Index];
        TestEqual(FString(Label) + TEXT(" material"), Line.Cost.MaterialId, MaterialId);
        TestEqual(FString(Label) + TEXT(" price"), Line.Cost.Count, Cost);
        TestEqual(FString(Label) + TEXT(" stock"), Line.Stock, Stock);
        TestEqual(FString(Label) + TEXT(" missing"), Line.Missing, Missing);
        TestEqual(FString(Label) + TEXT(" remainder presence"), Line.RemainingAfterPurchase.IsSet(), Remainder >= 0);
        if (Remainder >= 0)
        {
            TestEqual(FString(Label) + TEXT(" remainder"), Line.RemainingAfterPurchase.Get(-1), Remainder);
        }
    };

    State.Warehouse = {{BuildingMaterials, 100}, {MountingAssembly, 100}};
    const auto FreshTable = CheckOffer(TEXT("Fresh campaign at 100/100"), EBuilding::ExpeditionTable,
        1, 2, EOfferState::RescueRequired, ENextAction::Rescue);
    TestEqual(TEXT("Fresh Table shows both costs"), FreshTable.Materials.Num(), 2);
    CheckLine(TEXT("Fresh Table materials"), FreshTable, 0, BuildingMaterials, 6, 100, 0, 94);
    CheckLine(TEXT("Fresh Table assembly"), FreshTable, 1, MountingAssembly, 1, 100, 0, 99);
    const auto FreshShelter = CheckOffer(TEXT("Fresh campaign at 100/100"), EBuilding::LivingShelter,
        0, 1, EOfferState::RescueRequired, ENextAction::Rescue);
    TestEqual(TEXT("Fresh Shelter shows only the building materials cost"), FreshShelter.Materials.Num(), 1);
    CheckLine(TEXT("Fresh Shelter materials"), FreshShelter, 0, BuildingMaterials, 6, 100, 0, 94);

    State.RescuedHeroineIds = {FName(TEXT("UnrelatedHeroine"))};
    CheckOffer(TEXT("Unrelated rescued ID"), EBuilding::ExpeditionTable, 1, 2,
        EOfferState::RescueRequired, ENextAction::Rescue);
    CheckOffer(TEXT("Unrelated rescued ID"), EBuilding::LivingShelter, 0, 1,
        EOfferState::RescueRequired, ENextAction::Rescue);
    State.RescuedHeroineIds = {Ida};
    CheckOffer(TEXT("Another rescued Camp heroine"), EBuilding::ExpeditionTable, 1, 2,
        EOfferState::RescueRequired, ENextAction::Rescue);
    CheckOffer(TEXT("Another rescued Camp heroine"), EBuilding::LivingShelter, 0, 1,
        EOfferState::Available, ENextAction::None);

    State.RescuedHeroineIds = {Liora};
    TestTrue(TEXT("Liora snapshot contains no modern rescue receipt"), State.RescueObjectiveReceipts.IsEmpty());
    struct FWalletCase
    {
        const TCHAR* Label;
        int32 BuildingStock;
        int32 AssemblyStock;
        EOfferState TableState;
        EOfferState ShelterState;
        int32 BuildingMissing;
        int32 AssemblyMissing;
        int32 BuildingRemainder;
        int32 AssemblyRemainder;
    };
    const FWalletCase WalletCases[] = {
        {TEXT("0/0 (absent stock keys)"), 0, 0, EOfferState::Unaffordable, EOfferState::Unaffordable, 6, 1, -1, -1},
        {TEXT("5/1"), 5, 1, EOfferState::Unaffordable, EOfferState::Unaffordable, 1, 0, -1, 0},
        {TEXT("6/0"), 6, 0, EOfferState::Unaffordable, EOfferState::Available, 0, 1, 0, -1},
        {TEXT("6/1"), 6, 1, EOfferState::Available, EOfferState::Available, 0, 0, 0, 0},
        {TEXT("8/0"), 8, 0, EOfferState::Unaffordable, EOfferState::Available, 0, 1, 2, -1}
    };
    for (const FWalletCase& Wallet : WalletCases)
    {
        State.Warehouse.Reset();
        if (Wallet.BuildingStock > 0)
        {
            State.Warehouse.Add(BuildingMaterials, Wallet.BuildingStock);
        }
        if (Wallet.AssemblyStock > 0)
        {
            State.Warehouse.Add(MountingAssembly, Wallet.AssemblyStock);
        }
        const auto Table = CheckOffer(Wallet.Label, EBuilding::ExpeditionTable, 1, 2, Wallet.TableState,
            Wallet.TableState == EOfferState::Available ? ENextAction::None : ENextAction::ResourceGathering);
        const auto Shelter = CheckOffer(Wallet.Label, EBuilding::LivingShelter, 0, 1, Wallet.ShelterState,
            Wallet.ShelterState == EOfferState::Available ? ENextAction::None : ENextAction::ResourceGathering);
        TestEqual(FString(Wallet.Label) + TEXT(" Table cost line count"), Table.Materials.Num(), 2);
        TestEqual(FString(Wallet.Label) + TEXT(" Shelter cost line count"), Shelter.Materials.Num(), 1);
        const FString TableMaterials = FString(Wallet.Label) + TEXT(" Table materials");
        const FString TableAssembly = FString(Wallet.Label) + TEXT(" Table assembly");
        const FString ShelterMaterials = FString(Wallet.Label) + TEXT(" Shelter materials");
        CheckLine(*TableMaterials, Table, 0, BuildingMaterials, 6, Wallet.BuildingStock,
            Wallet.BuildingMissing, Wallet.BuildingRemainder);
        CheckLine(*TableAssembly, Table, 1, MountingAssembly, 1, Wallet.AssemblyStock,
            Wallet.AssemblyMissing, Wallet.AssemblyRemainder);
        CheckLine(*ShelterMaterials, Shelter, 0, BuildingMaterials, 6, Wallet.BuildingStock,
            Wallet.BuildingMissing, Wallet.BuildingRemainder);
    }

    State.Warehouse.Reset();
    State.CampBuildings.LivingShelterLevel = 1;
    CheckOffer(TEXT("Shelter owned"), EBuilding::LivingShelter, 1, 1, EOfferState::Built, ENextAction::VisitLivingShelter);
    CheckOffer(TEXT("Shelter owned"), EBuilding::ExpeditionTable, 1, 2, EOfferState::Unaffordable,
        ENextAction::ResourceGathering);
    State.CampBuildings.ExpeditionTableLevel = 2;
    CheckOffer(TEXT("Table owned"), EBuilding::ExpeditionTable, 2, 2, EOfferState::Built, ENextAction::Expeditions);
    const auto Invalid = EvaluateCampConstructionOffer(State, *Camp.Get(), static_cast<EBuilding>(255));
    TestEqual(TEXT("Invalid building is unavailable"), Invalid.State, EOfferState::Unavailable);
    TestEqual(TEXT("Invalid building has no action"), Invalid.NextAction, ENextAction::None);
    TestTrue(TEXT("Invalid building has no costs"), Invalid.Materials.IsEmpty());
    const auto Offers = GirlSavior::CampConstruction::GetCampConstructionOffers();
    if (TestEqual(TEXT("Exactly two construction offers"), Offers.Num(), 2))
    {
        TestEqual(TEXT("Table is displayed first"), Offers[0].Building, EBuilding::ExpeditionTable);
        TestEqual(TEXT("Shelter is displayed second"), Offers[1].Building, EBuilding::LivingShelter);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampConstructionSavedCatalogTest,
    "GirlSavior.Camp.Construction.SavedCatalog", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampConstructionSavedCatalogTest::RunTest(const FString& Parameters)
{
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Saved Camp definition"), Camp))
    {
        return false;
    }
    const auto* ExpectedMaterialTable = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/Data/DataTables/DT_UpgradeMaterials.DT_UpgradeMaterials"));
    if (!TestNotNull(TEXT("Shared upgrade material table"), ExpectedMaterialTable))
    {
        return false;
    }
    TestTrue(TEXT("Saved Camp points to the shared upgrade material table"),
        Camp->ConstructionMaterialTable.Get() == ExpectedMaterialTable);
    FText Error;
    if (!TestTrue(TEXT("Saved Camp construction catalog validates"), Camp->ValidateConstructionMaterialTable(Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    const auto Offer = EvaluateCampConstructionOffer(FGirlSaviorCampaignState{}, *Camp, EBuilding::ExpeditionTable);
    TestEqual(TEXT("Saved Table has two material rows"), Offer.Materials.Num(), 2);
    for (const auto& Line : Offer.Materials)
    {
        const auto* Row = ExpectedMaterialTable->FindRow<FGirlSaviorMaterialRow>(Line.Cost.MaterialId,
            TEXT("Camp construction saved catalog test"));
        if (TestNotNull(TEXT("Projected cost references a saved row"), Row))
        {
            TestEqual(TEXT("Projected material uses saved display name"), Line.DisplayName.ToString(), Row->DisplayName.ToString());
            TestTrue(TEXT("Projected material uses saved icon"), Line.Icon.Get() == Row->Icon.Get());
        }
    }

    const TStrongObjectPtr<UGirlSaviorCampDefinition> BrokenCamp(DuplicateObject(Camp, GetTransientPackage()));
    BrokenCamp->ConstructionMaterialTable = MakeConstructionMaterialTable(*BrokenCamp.Get());
    const auto MissionIds = Camp->GetListedMissionIds();
    TestFalse(TEXT("Saved Camp lists missions"), MissionIds.IsEmpty());
    const auto CheckBrokenCatalog = [this, &BrokenCamp, &MissionIds](const TCHAR* Label)
    {
        FText ValidationError;
        TestFalse(FString(Label) + TEXT(" fails construction validation"),
            BrokenCamp->ValidateConstructionMaterialTable(ValidationError));
        TestFalse(FString(Label) + TEXT(" supplies a readable catalog error"), ValidationError.IsEmpty());
        FText MissionError;
        TestTrue(FString(Label) + TEXT(" preserves Table prerequisites"),
            BrokenCamp->ValidateTablePrerequisites(MissionError));
        TestTrue(FString(Label) + TEXT(" preserves saved mission list"),
            BrokenCamp->GetListedMissionIds() == MissionIds);
        FGirlSaviorExpeditionSpec Gathering;
        TestTrue(FString(Label) + TEXT(" preserves Resource Gathering mission resolution"),
            BrokenCamp->ResolveExpedition(TEXT("ResourceGathering.Weapon"), Gathering, MissionError));
        for (const EBuilding Building : {EBuilding::ExpeditionTable, EBuilding::LivingShelter})
        {
            const auto BrokenOffer = EvaluateCampConstructionOffer(FGirlSaviorCampaignState{}, *BrokenCamp.Get(), Building);
            TestEqual(FString(Label) + TEXT(" makes offer unavailable"), BrokenOffer.State, EOfferState::Unavailable);
            TestEqual(FString(Label) + TEXT(" has no next action"), BrokenOffer.NextAction, ENextAction::None);
            TestFalse(FString(Label) + TEXT(" explains why the offer is unavailable"), BrokenOffer.UnavailableReason.IsEmpty());
        }
    };

    BrokenCamp->ConstructionMaterialTable->RemoveRow(MountingAssembly);
    CheckBrokenCatalog(TEXT("Missing assembly row"));

    FGirlSaviorMaterialRow WrongGroup;
    WrongGroup.Group = EGirlSaviorMaterialGroup::Weapon;
    WrongGroup.DisplayName = FText::FromString(TEXT("Wrong group"));
    BrokenCamp->ConstructionMaterialTable->AddRow(MountingAssembly, WrongGroup);
    CheckBrokenCatalog(TEXT("Misgrouped assembly row"));

    BrokenCamp->ConstructionMaterialTable = nullptr;
    CheckBrokenCatalog(TEXT("Missing construction table reference"));
    FDataValidationContext ValidationContext;
    TestEqual(TEXT("Editor asset validation rejects a missing construction table"),
        BrokenCamp->IsDataValid(ValidationContext), EDataValidationResult::Invalid);

    if (!TestNotNull(TEXT("Saved Camp weapon table"), Camp->WeaponTable.Get()))
    {
        return false;
    }
    const TStrongObjectPtr<UGameInstance> Instance(NewObject<UGameInstance>());
    const TStrongObjectPtr<UGirlSaviorCampaignSaveSubsystem> Campaign(
        NewObject<UGirlSaviorCampaignSaveSubsystem>(Instance.Get()));
    Campaign->SetStorageForTests(MakeGirlSaviorMemoryCampaignSlotStorage(), FGuid::NewGuid(), false);
    ON_SCOPE_EXIT { Campaign->Deinitialize(); };
    if (!TestEqual(TEXT("Isolated campaign loads"),
        Campaign->EnsureCampaignLoaded(*Camp->WeaponTable, Error), EGirlSaviorCampaignLoadStatus::Ready))
    {
        AddError(Error.ToString());
        return false;
    }
    const FGuid CampaignId = Campaign->GetCampaignId();
    if (!TestTrue(TEXT("Set transient support roster override"),
        Campaign->SetRescuedHeroineIdsForTests(CampaignId, {Liora})))
    {
        return false;
    }
    TSet<FName> SupportRoster;
    TestTrue(TEXT("Support reads the overridden Liora ID"),
        Campaign->GetRescuedHeroineIds(CampaignId, SupportRoster) && SupportRoster.Contains(Liora));
    const auto* Committed = Campaign->GetCommittedCampaignState();
    if (!TestNotNull(TEXT("Construction receives a committed campaign snapshot"), Committed))
    {
        return false;
    }
    TestTrue(TEXT("Transient override leaves the committed rescued roster empty"), Committed->RescuedHeroineIds.IsEmpty());
    for (const EBuilding Building : {EBuilding::ExpeditionTable, EBuilding::LivingShelter})
    {
        const auto RestrictedOffer = EvaluateCampConstructionOffer(*Committed, *Camp, Building);
        TestEqual(TEXT("Transient support override leaves offer rescue-gated"), RestrictedOffer.State, EOfferState::RescueRequired);
        TestEqual(TEXT("Transient support override leaves rescue as next action"), RestrictedOffer.NextAction, ENextAction::Rescue);
    }
    TestFalse(TEXT("Fresh committed campaign has no Table II eligibility"), Campaign->HasExpeditionTableLevelTwo(CampaignId));
    TestFalse(TEXT("Mismatched campaign ID has no Table II eligibility"), Campaign->HasExpeditionTableLevelTwo(FGuid::NewGuid()));
    return true;
}
}

#endif
