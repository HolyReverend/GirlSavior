#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGeneratedExpeditionLaunchTest, "GirlSavior.ExpeditionRoomSelection.Launch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGeneratedExpeditionLaunchTest::RunTest(const FString& Parameters)
{
    const auto* CampDefinition = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    const auto* Rescue = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora.DA_Expedition_RescueLiora"));
    if (!TestNotNull(TEXT("Saved Camp"), CampDefinition) || !TestNotNull(TEXT("Authored Liora card"), Rescue))
    {
        return false;
    }

    auto* Instance = NewObject<UGameInstance>();
    auto* Session = NewObject<UGirlSaviorExpeditionSessionSubsystem>(Instance);
    auto* Profile = NewObject<UGirlSaviorWeaponProfileSubsystem>(Instance);
    Profile->SetTestStorage(FGuid::NewGuid(), false, true);
    Session->SetWeaponProfileForTest(Profile);

    const TSoftObjectPtr<UWorld> Shell(FSoftObjectPath(TEXT("/Game/Maps/TestMaps/RescueLioraGenerated.RescueLioraGenerated")));
    const auto MakeWorld = [Instance](const TSoftObjectPtr<UWorld>& Map, int32 Prefix)
    {
        const FString Name = UWorld::ConvertToPIEPackageName(Map.ToSoftObjectPath().GetLongPackageName(), Prefix);
        auto* World = UWorld::CreateWorld(EWorldType::PIE, false, TEXT("GeneratedLaunchFixture"), CreatePackage(*Name));
        if (World)
        {
            World->SetGameInstance(Instance);
        }
        return World;
    };
    UWorld* Camp = MakeWorld(CampDefinition->CampMap, 64001);
    UWorld* Generated = MakeWorld(Shell, 64002);
    UWorld* Fixed = MakeWorld(Rescue->DestinationMap, 64003);
    ON_SCOPE_EXIT
    {
        for (auto* World : { Camp, Generated, Fixed })
        {
            if (World) { World->DestroyWorld(false); }
        }
    };
    if (!Camp || !Generated || !Fixed)
    {
        AddError(TEXT("Unable to create isolated launch worlds."));
        return false;
    }

    FText Error;
    int32 DispatchCount = 0;
    FString Options;
    TSoftObjectPtr<UWorld> Destination;
    const auto Capture = [&DispatchCount, &Options, &Destination](UWorld&, const TSoftObjectPtr<UWorld>& Map, const FString& Token)
    {
        ++DispatchCount;
        Options = TEXT("?") + Token;
        Destination = Map;
        return true;
    };
    const auto ResolveRescue = [Rescue, CampDefinition](FGirlSaviorExpeditionSelection& Selection, FText&)
    {
        Selection.Mission = Rescue->MakeSpec();
        Selection.ProgressionRules = CampDefinition->ProgressionRules;
        return true;
    };
    const auto Launch = [&]()
    {
        return Session->RequestLaunch(*Camp, *CampDefinition, ResolveRescue, Error);
    };
    Session->SetNextDispatchForTest(Capture);
    Session->SetGeneratedLaunchForTest(17, EGirlSaviorGeneratedLaunchFault::RejectPreflight);
    TestFalse(TEXT("Failure of generation and its fallback returns an error before travel"), Launch());
    TestTrue(TEXT("Camp stays idle with a diagnostic"), !Error.IsEmpty() && !Session->IsLaunchPendingFrom(*Camp) && DispatchCount == 0);

    Session->SetGeneratedLaunchForTest(17, EGirlSaviorGeneratedLaunchFault::None);
    if (!TestTrue(TEXT("The same confirmed Table selection can retry"), Launch()))
    {
        AddInfo(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Prepared launch targets the generated shell and holds input"), Destination == Shell
        && Session->ShouldHoldGeneratedInput(*Generated));
    TestFalse(TEXT("A second launch cannot replace the admitted record"), Launch());
    FGirlSaviorExpeditionLaunch Claimed;
    TestTrue(TEXT("An authored world cannot claim the generated token"),
        Session->ClaimLaunch(*Fixed, Options, Claimed, Error) == EGirlSaviorExpeditionClaim::Rejected);
    TestTrue(TEXT("Expected world claims exactly once"),
        Session->ClaimLaunch(*Generated, Options, Claimed, Error) == EGirlSaviorExpeditionClaim::Claimed);
    if (!TestTrue(TEXT("Trusted snapshot contains one generated record"), Claimed.AssemblyRecord.IsValid()
        && !Claimed.AssemblyRecord->bAuthoredFallback))
    {
        return false;
    }
    const FGuid GeneratedRun = Claimed.RunId;
    TestFalse(TEXT("Claim alone cannot start gameplay"), Session->CommitLaunch(*Generated, GeneratedRun, Error));
    TestFalse(TEXT("Wrong world cannot release the hold"), Session->AcknowledgeGeneratedLayout(*Fixed, GeneratedRun));
    TestFalse(TEXT("Stale run cannot release the hold"), Session->AcknowledgeGeneratedLayout(*Generated, FGuid::NewGuid()));
    TestTrue(TEXT("A duplicate claim leaves the original intact"),
        Session->ClaimLaunch(*Generated, Options, Claimed, Error) == EGirlSaviorExpeditionClaim::Duplicate);
    TestTrue(TEXT("Generated setup may enter safe recovery before admission"), Session->EnterRecovery(*Generated, GeneratedRun, Error));
    TestFalse(TEXT("Late readiness cannot commit a failed run"), Session->AcknowledgeGeneratedLayout(*Generated, GeneratedRun));
    TestTrue(TEXT("Recovery preserves the input hold and authorizes safe return"), Session->ShouldHoldGeneratedInput(*Generated)
        && Session->CanReturn(*Generated) && Profile->GetCampaignSave()->GetPendingExpeditionResult() == nullptr);
    Session->SetNextDispatchForTest(Capture);
    TestTrue(TEXT("Failed setup can return to Camp"), Session->RequestReturn(*Generated, Error));
    Session->NotifyCampReady(*Camp);

    Session->SetNextDispatchForTest(Capture);
    Session->SetGeneratedLaunchForTest(17, EGirlSaviorGeneratedLaunchFault::UseFallback);
    const auto MismatchedRescue = [Rescue, CampDefinition](FGirlSaviorExpeditionSelection& Selection, FText&)
    {
        Selection.Mission = Rescue->MakeSpec();
        Selection.ProgressionRules = CampDefinition->ProgressionRules;
        Selection.Mission.RescueChargeDurationSeconds += 1.f;
        return true;
    };
    const int32 DispatchesBeforeFallback = DispatchCount;
    TestFalse(TEXT("A selection that changes the authored objective timing stays at the Table"),
        Session->RequestLaunch(*Camp, *CampDefinition, MismatchedRescue, Error));
    TestEqual(TEXT("The stale selection did not dispatch"), DispatchCount, DispatchesBeforeFallback);

    const auto* VerifiedState = Profile->GetCampaignSave()->GetCommittedCampaignState();
    if (!TestNotNull(TEXT("The generated launch fixture has a committed campaign"), VerifiedState))
    {
        return false;
    }
    FGirlSaviorExpeditionLaunch FallbackCandidate;
    FallbackCandidate.RunId = FGuid::NewGuid();
    FallbackCandidate.MissionId = Rescue->MissionId;
    FallbackCandidate.MissionSpec = Rescue->MakeSpec();
    FallbackCandidate.ExpeditionMap = FallbackCandidate.MissionSpec.DestinationMap;
    FallbackCandidate.PermanentBuild.ExperienceRules = CampDefinition->ProgressionRules->ExperienceRules;
    auto MatchingFallback = FallbackCandidate;
    TestTrue(TEXT("The fallback owner accepts the same fixture with the authored objective timing"),
        GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(*VerifiedState, 17, {},
            EGirlSaviorGeneratedLaunchFault::UseFallback, MatchingFallback, Error));
    FallbackCandidate.MissionSpec.RescueChargeDurationSeconds += 1.f;
    TestFalse(TEXT("The fallback owner rejects different objective timing independently of Table admission"),
        GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(*VerifiedState, 17, {},
            EGirlSaviorGeneratedLaunchFault::UseFallback, FallbackCandidate, Error));
    Session->SetGeneratedLaunchForTest(17, EGirlSaviorGeneratedLaunchFault::UseFallback);
    if (!TestTrue(TEXT("Verified same-mission fallback can depart"), Launch()))
    {
        AddInfo(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Fallback retains the authored destination"), Destination == Rescue->DestinationMap);
    TestTrue(TEXT("Authored destination receives its fixed route and fallback record"),
        Session->ClaimLaunch(*Fixed, Options, Claimed, Error) == EGirlSaviorExpeditionClaim::Claimed
        && Claimed.AssemblyRecord.IsValid() && Claimed.AssemblyRecord->bAuthoredFallback
        && Claimed.AssemblyRecord->Layout.Rooms.Num() == 13 && !Session->ShouldHoldGeneratedInput(*Fixed));
    return true;
}

#endif
