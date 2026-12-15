#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/Puzzles/MagicShootingGallery.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchAssembly.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchLayout.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionTableGenerator.h"
#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"

namespace GirlSavior::ExpeditionAssembly
{
FGirlSaviorRuntimeExpeditionContent BuildTieredSideSlotForTest(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionAssemblyRequest& Request, bool bTransit, FName FamilyId);
}

namespace
{
using namespace GirlSavior::ExpeditionAssembly;
using namespace GirlSavior::ExpeditionSelection;

struct FGalleryTableLaunchFixture
{
    const UGirlSaviorExpeditionCatalog* Table = nullptr;
    const UGirlSaviorExpeditionDefinition* Card = nullptr;
    FGirlSaviorExpeditionLaunch Launch;
    FGirlSaviorCampaignState Campaign;

    bool Load(FName MissionId, FAutomationTestBase& Test)
    {
        const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
            TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
        FText Error;
        Table = Camp ? Camp->ExpeditionCatalog.Get() : nullptr;
        Card = Table ? Table->FindUniqueExpedition(MissionId, Error) : nullptr;
        if (!Test.TestTrue(TEXT("The saved Table card and its generated catalog are available"),
            Card && Camp->ProgressionRules && Card->LaunchPolicy.AssemblyCatalog.LoadSynchronous()))
        {
            return false;
        }

        Launch.RunId = FGuid::NewGuid();
        Launch.MissionId = MissionId;
        Launch.MissionDefinition = FSoftObjectPath(Card);
        Launch.MissionSpec = Card->MakeSpec();
        Launch.ExpeditionMap = Card->DestinationMap;
        Launch.CampMap = Camp->CampMap;
        Launch.WeaponTable = Camp->WeaponTable;
        Launch.PermanentBuild.ExperienceRules = Camp->ProgressionRules->ExperienceRules;
        return Test.TestTrue(TEXT("The normal Table resolves a valid type snapshot"),
            Camp->ExpeditionCatalog->TryResolveDepartureType(Launch.MissionSpec.Mode, Launch.TypeSnapshot, Error)
            && Launch.TypeSnapshot.IsValid());
    }


};

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGallerySelectionTest, "GirlSavior.ExpeditionRuntimeGeneration.GallerySelection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGallerySelectionTest::RunTest(const FString&)
{
    for (const int32 Tier : {1, 2, 3})
    {
        FGalleryTableLaunchFixture Fixture;
        if (!Fixture.Load(Tier == 1 ? TEXT("ResourceGathering.Weapon") : TEXT("Rescue.Liora"), *this)) { return false; }
        const int32 Level = Tier == 2 ? 5 : 10;
        Fixture.Campaign.Progression.BankedExperience = int64(Level - 1) * Fixture.Launch.PermanentBuild.ExperienceRules.ExperiencePerLevel;
        if (Tier == 3)
        {
            for (const FName Starter : {FName(TEXT("Pistol")), FName(TEXT("Shotgun")), FName(TEXT("AssaultRifle"))})
            {
                const auto* Row = Fixture.Launch.WeaponTable->FindRow<FGirlSaviorWeaponRow>(Starter, TEXT("GalleryTiming"));
                if (!Row || Row->ShotsPerSecond <= 0.f || Row->ProjectileSpeed <= 0.f)
                {
                    AddError(TEXT("Missing base starter timing"));
                    return false;
                }
                const double SecondArrival = 2. / Row->ShotsPerSecond + 600. / Row->ProjectileSpeed;
                AddInfo(FString::Printf(TEXT("GS54_TIMING starter=%s secondArrivalAtSixMetres=%.3f"), *Starter.ToString(), SecondArrival));
                TestTrue(TEXT("Two contacts fit even immediately after a shot"), SecondArrival < 2. && Row->MaxDistance >= 800.f);
            }
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorExportGallery54")))
        {
            using namespace GirlSavior::CampaignStorage;
            for (const FName Starter : {FName(TEXT("Pistol")), FName(TEXT("Shotgun")), FName(TEXT("AssaultRifle"))})
            {
                FBank Bank;
                Bank.CampaignId = FGuid::NewGuid();
                Bank.Generation = 1;
                Bank.State.UnlockedWeaponIds.AddUnique(Starter);
                Bank.State.ConfirmedLoadout.Slot1 = Starter;
                auto ProbeCampaign = Fixture.Campaign;
                ProbeCampaign.UnlockedWeaponIds = Bank.State.UnlockedWeaponIds;
                ProbeCampaign.ConfirmedLoadout = Bank.State.ConfirmedLoadout;
                auto Candidate = Fixture.Launch;
                FText Error;
                const int32 Seed = Tier == 3 ? 5 : 4;
                if (!TryPrepareRuntimeTableDeparture(Fixture.Table, ProbeCampaign, Seed, Candidate, Error)
                    || !Candidate.AssemblyRecord.IsValid() || !Candidate.AssemblyRecord->Layout.Rooms.ContainsByPredicate([Tier](const auto& Room)
                    {
                        return Room.RoleId == TEXT("MagicShootingGallery") && GirlSavior::Gallery::TierForVariant(Room.VariantId) == Tier;
                    }))
                {
                    AddError(FString::Printf(TEXT("Single-starter fixture no longer reaches gallery tier %d with %s and seed %d"),
                        Tier, *Starter.ToString(), Seed));
                    return false;
                }
                Bank.State.Progression.BankedExperience = Fixture.Campaign.Progression.BankedExperience;
                if (!TestTrue(TEXT("Camp round trip"), EncodeCampaignBank(Bank)
                    && DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Bank.Bytes}).Status == EBankStatus::Valid)) { return false; }
                const FString Id = Bank.CampaignId.ToString(EGuidFormats::Digits).ToLower();
                const FString Dir = FPaths::ProjectSavedDir() / TEXT("Gallery54") / FString::Printf(TEXT("Tier%d"),Tier) / Starter.ToString() / Id;
                if (!IFileManager::Get().MakeDirectory(*Dir,true)) { return false; }
                for (const TCHAR* Suffix : {TEXT("_A.sav"), TEXT("_B.sav")})
                {
                    const FString BankPath = Dir / (TEXT("CampaignTest_") + Id + Suffix);
                    TestTrue(TEXT("Write a fresh sample only"), FFileHelper::SaveArrayToFile(Bank.Bytes, *BankPath,
                        &IFileManager::Get(), FILEWRITE_NoReplaceExisting));
                }
                AddInfo(FString::Printf(TEXT("GS54_FIXTURE tier=%d dir=%s"),Tier,*Dir));
            }
        }

        bool bSawSpur = false;
        bool bSawTransit = false;
        for (int32 Seed = 1; Seed <= 48 && !(bSawSpur && bSawTransit); ++Seed)
        {
            auto Launch = Fixture.Launch;
            FText Error;
            if (!TryPrepareRuntimeTableDeparture(Fixture.Table, Fixture.Campaign, Seed, Launch, Error)
                || !Launch.AssemblyRecord.IsValid() || !Launch.AssemblyRecord->RuntimePlan.IsValid())
            {
                AddError(FString::Printf(TEXT("Table tier=%d seed=%d: %s"), Tier, Seed, *Error.ToString()));
                return false;
            }
            const auto& Record = *Launch.AssemblyRecord;
            const auto& Plan = *Record.RuntimePlan;
            const auto& Request = Record.Layout.Request;
            if (Seed == 1)
            {
                TestEqual(TEXT("Fixture supplies requested tier"), ResolveExpeditionContentTier(Request.Budget, false), Tier);
                auto* Partial = DuplicateObject(Fixture.Card->LaunchPolicy.AssemblyCatalog.Get(), GetTransientPackage());
                Partial->Variants.RemoveAll([Tier](const auto& Row)
                    { return GirlSavior::Gallery::TierForVariant(Row.VariantId) == Tier; });
                const auto CheckSlots = [this, &Request](const UGirlSaviorExpeditionAssemblyCatalog& Catalog, int32 ExpectedTier)
                {
                    for (const bool bTransit : {false, true})
                    {
                        const auto Content = BuildTieredSideSlotForTest(Catalog, Request, bTransit, TEXT("MagicShootingGallery"));
                        if (ExpectedTier == 0)
                        {
                            TestTrue(TEXT("No legal tier leaves the slot unavailable"),
                                Content.Modules.IsEmpty() && Content.CompatiblePayloads.IsEmpty());
                            continue;
                        }
                        TestTrue(TEXT("The highest admitted gallery tier alone enters both pools"),
                            !Content.Modules.IsEmpty() && Content.CompatiblePayloads.Num() == 1
                            && GirlSavior::Gallery::TierForVariant(Content.CompatiblePayloads[0].VariantId) == ExpectedTier
                            && !Content.Modules.ContainsByPredicate([&](const auto& Module)
                                { return Module.Payload.VariantId != Content.CompatiblePayloads[0].VariantId; }));
                    }
                };
                CheckSlots(*Fixture.Card->LaunchPolicy.AssemblyCatalog.Get(), Tier);
                CheckSlots(*Partial, Tier - 1);
            }

            int32 GalleryCount = 0;
            for (const auto& Room : Record.Layout.Rooms)
            {
                if (Room.RoleId != TEXT("MagicShootingGallery")) { continue; }
                ++GalleryCount;
                const bool bTransit = Room.VariantId.ToString().StartsWith(TEXT("Runtime.Transit."));
                const bool bSpur = Plan.Spurs.ContainsByPredicate([&Room](const auto& Spur)
                    { return !Spur.RoomIds.IsEmpty() && Spur.RoomIds.Last() == Room.SlotId; });
                const int32 RoomTier = GirlSavior::Gallery::TierForVariant(Room.VariantId);
                TestEqual(TEXT("Generated room selects highest budgeted gallery tier"), RoomTier,
                    ResolveExpeditionContentTier(Request.Budget, Room.bRiskBranch));
                TestTrue(TEXT("Variant matches placement and navigation"),
                    bTransit ? (!bSpur && Plan.PrimaryPath.Contains(Room.SlotId) && Room.ActiveOpeningIds.Num() == 2) : bSpur);
                bool& bSeenPlacement = bTransit ? bSawTransit : bSawSpur;
                if (!bSeenPlacement)
                {
                    AddInfo(FString::Printf(TEXT("GS54_WITNESS mission=%s seed=%d heroLevel=%d variant=%s yaw=%d rooms=%d"),
                        *Launch.MissionId.ToString(), Seed, Request.Budget.Progress.HeroLevel, *Room.VariantId.ToString(),
                        Room.YawQuarterTurns * 90, Record.Layout.Rooms.Num()));
                    bSeenPlacement = true;
                }
            }
            TestTrue(TEXT("The family appears at most once in the generated route"), GalleryCount <= 1);
        }
        TestTrue(TEXT("An admitted expedition contains the requested tier"), bSawSpur || bSawTransit);
        if (!bSawSpur || !bSawTransit)
        {
            AddInfo(FString::Printf(TEXT("Tier %d generated witness coverage spur=%d transit=%d"), Tier, bSawSpur, bSawTransit));
        }
    }
    return true;
}

#endif
