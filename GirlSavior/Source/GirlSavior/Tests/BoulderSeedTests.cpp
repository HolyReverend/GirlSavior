#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchAssembly.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchLayout.h"
#include "Expeditions/Rooms/GirlSaviorSlimeLayout.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorBoulderSeedSearch, "GirlSavior.Boulder.Seeds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorBoulderSeedSearch::RunTest(const FString&)
{
    const TCHAR* CommandLine = FCommandLine::Get();
    if (!FParse::Param(CommandLine, TEXT("BoulderSeedSearch")))
    {
        return true;
    }

    struct FCase
    {
        const TCHAR* Name;
        const TCHAR* Mission;
        bool bReplay = false;
        int32 TableLevel = 1;
    };
    constexpr FCase Cases[] = {
        {TEXT("Borderland"), TEXT("ResourceGathering.Borderland")},
        {TEXT("Hunt"), TEXT("Hunt.Stonebreaker")},
        {TEXT("Gathering"), TEXT("ResourceGathering.Weapon")},
        {TEXT("Recon"), TEXT("Reconnaissance.Borderland"), false, 2},
        {TEXT("Liora"), TEXT("Rescue.Liora")},
        {TEXT("Vault"), TEXT("WeaponSearch.Shotgun")},
        {TEXT("Guardroom"), TEXT("WeaponSearch.AssaultRifle")},
        {TEXT("VaultReplay"), TEXT("WeaponSearch.Shotgun"), true},
        {TEXT("GuardroomReplay"), TEXT("WeaponSearch.AssaultRifle"), true},
    };
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    const auto* Table = Camp ? Camp->ExpeditionCatalog.Get() : nullptr;
    if (!TestTrue(TEXT("Normal expedition table exists"), Table && Camp->ProgressionRules)) { return false; }

    int32 SeedCount = 64;
    FParse::Value(CommandLine, TEXT("BoulderSeedCount="), SeedCount);
    int32 FirstSeed = 0;
    FParse::Value(CommandLine, TEXT("BoulderFirstSeed="), FirstSeed);
    const auto& Rules = Camp->ProgressionRules->ExperienceRules;
    const bool bListMixedLayouts = FParse::Param(CommandLine, TEXT("BoulderMixedLayouts"));
    TSet<FName> FoundVariants;
    for (int32 Level = 1; Level <= Rules.MaximumLevel && FoundVariants.Num() < 4; ++Level)
    {
        for (const FCase& Scenario : Cases)
        {
            FText Error;
            if (bListMixedLayouts && (Level != 8 || FCString::Strcmp(Scenario.Name, TEXT("Liora")) != 0)) continue;
            const auto* Card = Table->FindUniqueExpedition(Scenario.Mission, Error);
            if (!TestNotNull(Scenario.Mission, Card)) { return false; }
            FGirlSaviorExpeditionLaunch Baseline;
            Baseline.RunId = FGuid::NewGuid();
            Baseline.MissionId = Scenario.Mission;
            Baseline.MissionDefinition = FSoftObjectPath(Card);
            Baseline.MissionSpec = Card->MakeSpec();
            Baseline.ExpeditionMap = Card->DestinationMap;
            Baseline.CampMap = Camp->CampMap;
            Baseline.WeaponTable = Camp->WeaponTable;
            Baseline.PermanentBuild.ExperienceRules = Rules;
            Baseline.bReplayForResources = Scenario.bReplay;
            if (!TestTrue(Scenario.Mission,
                Table->TryResolveDepartureType(Baseline.MissionSpec.Mode, Baseline.TypeSnapshot, Error)))
            {
                return false;
            }

            FGirlSaviorCampaignState Campaign;
            Campaign.CampBuildings.ExpeditionTableLevel = Scenario.TableLevel;
            Campaign.Progression.BankedExperience = int64(Level - 1) * Rules.ExperiencePerLevel;
            Campaign.UnlockedWeaponIds.AddUnique(GirlSavior::Weapons::GetStarterWeaponId());
            Campaign.UnlockedRegionIds.AddUnique(Baseline.MissionSpec.RegionId);
            if (Scenario.bReplay) { Campaign.UnlockedWeaponIds.AddUnique(Baseline.MissionSpec.RewardWeaponId); }
            if (Baseline.MissionSpec.Mode == EGirlSaviorExpeditionMode::Hunt)
            {
                Campaign.HuntTargetId = GirlSavior::Weapons::GetStarterWeaponId();
                Campaign.RescuedHeroineIds.AddUnique(Baseline.MissionSpec.Hunt.RequiredRescuedHeroineId);
            }
            if (Baseline.MissionSpec.Mode == EGirlSaviorExpeditionMode::HeroineRescue)
            {
                Campaign.CompletedExpeditionTeachingMissionIds.Add(Baseline.MissionId);
            }

            for (int32 Seed = FirstSeed; Seed < FirstSeed + SeedCount && FoundVariants.Num() < 4; ++Seed)
            {
                auto Launch = Baseline;
                if (!GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(Table, Campaign, Seed, Launch, Error)
                    || !Launch.AssemblyRecord.IsValid() || !Launch.ValidateMission(Error))
                {
                    if (Seed == 0)
                    {
                        AddInfo(FString::Printf(TEXT("Boulder seed search %s level %d: %s"),
                            Scenario.Name, Level, *Error.ToString()));
                    }
                    continue;
                }
                const auto& Layout = Launch.AssemblyRecord->Layout;
                for (const auto& Room : Layout.Rooms)
                {
                    if (Room.RoleId != TEXT("RollingBoulder") || (!bListMixedLayouts && FoundVariants.Contains(Room.VariantId)))
                    {
                        continue;
                    }
                    FGirlSaviorSlimeLayout Fit;
                    if (!TestTrue(TEXT("Generated room resolves directional boulder placement"),
                        GirlSavior::ExpeditionAssembly::TryResolveRollingBoulderLayout(Layout, Room, 2400., Fit)))
                    {
                        continue;
                    }
                    FoundVariants.Add(Room.VariantId);
                    AddInfo(FString::Printf(TEXT("BoulderSeed case=%s level=%d seed=%d variant=%s yaw=%.1f room=%s rooms=%d"),
                        Scenario.Name, Level, Seed, *Room.VariantId.ToString(), Fit.SlimeToRoom.Rotator().Yaw,
                        *Room.SlotId.ToString(), Layout.Rooms.Num()));
                }
            }
            if (FoundVariants.Num() == 4) { break; }
        }
    }
    if (bListMixedLayouts) return TestTrue(TEXT("Mixed route sample"),FoundVariants.Contains(TEXT("Runtime.RollingBoulder.III")));
    return TestEqual(TEXT("All rolling boulder variants found"), FoundVariants.Num(), 4);
}

#endif
