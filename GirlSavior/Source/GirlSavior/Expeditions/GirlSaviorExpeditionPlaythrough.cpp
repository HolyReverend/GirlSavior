#if WITH_EDITOR || UE_BUILD_DEVELOPMENT

// Keep the development console probe in the runtime module sources so a Development game can run it.
#include "Blueprint/SlateBlueprintLibrary.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Components/Button.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Encounters/GirlSaviorExpeditionBagWidget.h"
#include "Encounters/GirlSaviorLootFeedWidget.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "InputKeyEventArgs.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"
#include "Camp/GirlSaviorWeaponLoadoutWidget.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "Save/GirlSaviorWeaponSaveGame.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"

namespace GirlSavior::WeaponExpeditionPlaythrough
{
DEFINE_LOG_CATEGORY_STATIC(LogWeaponExpeditionPlaythrough, Log, All);

const FName ShotgunMission(TEXT("WeaponSearch.Shotgun"));
const FName RifleMission(TEXT("WeaponSearch.AssaultRifle"));
const FName SettlementTrialMission(TEXT("Playtest.ExpeditionSettlement"));
constexpr const TCHAR* SettlementTrialMap = TEXT("/Game/Maps/TestMaps/ExpeditionSettlementTrial");
const FName ShotgunId(TEXT("Shotgun"));
const FName RifleId(TEXT("AssaultRifle"));
const FName TrainingCacheId(TEXT("SupplyVault.TrainingCache"));
const FName PracticeStoneId(TEXT("PracticeStone"));

enum class EProbeMode : uint8 { Write, Read, Edges, LegacyWrite, LegacyRead };
enum class EScenario : uint8 { Final, EarlyEmpty, DefeatWithWeapon, EarlyWithWeapon };
enum class EStep : uint8
{
    CampArrival, TablePrompt, Cards, Loadout, Preparation, PendingLaunch, Entry, BypassIntroduction, CheckBagInput, ClearRoom,
    CheckLockedCache, LockedCachePressed, Pickup, PickupPressed, OpenCache, CachePressed, RetryCache, CacheRepeated,
    CheckLockedTrainingCache, LockedTrainingCachePressed, OpenTrainingCache, TrainingCachePressed,
    RetryTrainingCache, TrainingCacheRepeated,
    CacheFirePressed, CacheDashing, CheckFullBag, RestoreBagView, CheckLootFeed,
    VerifyLootBacktrack, RevisitCache, WalkToExit, ExitPressed, Outcome
};

enum class EBagInputStep : uint8
{
    InitialPress, InitialOpen, PauseOpenBag, AfterPause, FocusPress, FocusOpen, FocusLost, FocusRestored,
    RemapReady, OldKeyPressed, RemappedOpen, ReleaseRemappedBag, RemappedReleased, DefaultRestored, ClickThrough, WaitForShot
};

enum class EFeedStep : uint8 { Arrivals, Capture, CloseBag, PressBag, ReopenBag, Pause, FirstExpiry, FinalExpiry };

const FName FeedFixtureMaterials[] = {TEXT("PracticeStone"), TEXT("EmberCrystal"), TEXT("HardenedCore"),
    TEXT("EchoThread"), TEXT("ResonancePrism"), TEXT("BarrierBronzePlate")};

#if WITH_DEV_AUTOMATION_TESTS
enum class ESaveRetryStep : uint8 { Disabled, ArmWriteFailure, VerifyWriteFailure, VerifyPendingWrite, Completed };
#endif

struct FSearch
{
    FName MissionId;
    FName RewardId;
    const TCHAR* MapPackage;
    EScenario Scenario;
    bool bReplayForResources = false;
    bool bGenerated = false;
};

bool IsCampWorld(const UWorld& World)
{
    return UWorld::RemovePIEPrefix(World.GetPackage()->GetName()) == TEXT("/Game/Maps/TestMaps/CampPrototype");
}

bool SendViewportKey(APlayerController& Player, const FKey& Key, EInputEvent Event)
{
    const auto* LocalPlayer = Player.GetLocalPlayer();
    auto* Client = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
    const FInputDeviceId Keyboard = FInputDeviceId::CreateFromInternalId(0);
    if (!Client || !Client->Viewport || !GEngine || GEngine->GetLocalPlayerFromInputDevice(Client, Keyboard) != LocalPlayer)
    {
        return false;
    }
    Client->InputKey(FInputKeyEventArgs(Client->Viewport, Keyboard, Key, Event, FPlatformTime::Cycles64()));
    return true;
}

void FocusGameViewport(APlayerController& Player)
{
    const auto* LocalPlayer = Player.GetLocalPlayer();
    const auto Viewport = LocalPlayer && LocalPlayer->ViewportClient
        ? LocalPlayer->ViewportClient->GetGameViewportWidget() : nullptr;
    if (Viewport && FSlateApplication::IsInitialized())
    {
        auto& Slate = FSlateApplication::Get();
        if (const auto Window = Slate.FindWidgetWindow(Viewport.ToSharedRef()))
        {
            Window->BringToFront(true);
        }
        Slate.SetAllUserFocus(Viewport, EFocusCause::SetDirectly);
    }
}

const UGirlSaviorLootFeedWidget* FindLootFeed(const APlayerController& Player)
{
    const auto* HUD = Cast<AGirlSaviorCombatHUD>(Player.GetHUD());
    const auto* Vitals = HUD ? HUD->GetVitalsWidget() : nullptr;
    return Vitals ? Vitals->GetLootFeedWidget() : nullptr;
}

class FPlaythrough
{
public:
    FPlaythrough(UWorld& World, EProbeMode Mode, FGuid ProfileId, FGuid SaveRetryNamespace)
        : Instance(World.GetGameInstance()), ProbeMode(Mode)
    {
        bAllowBackgroundInput = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorExpeditionTestBackgroundInput"));
        bTrial = Mode == EProbeMode::Write && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorSettlementTrial"));
        bLeaveResultsUnread = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorLeaveResultsUnread"));
        bExpectUnreadResult = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorExpectUnreadResult"));
        FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorResultsCaptureDir="), ResultsCaptureDir);
        bVerifyFeed = Mode == EProbeMode::Write && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorTestLootFeed"));
        bVerifyGeneratedSearches = !bTrial && (Mode == EProbeMode::Write || Mode == EProbeMode::Read || Mode == EProbeMode::Edges)
            && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorTestGeneratedWeaponSearches"));
        bVerifyResourceReplay = (Mode == EProbeMode::Write || Mode == EProbeMode::Read)
            && (bVerifyGeneratedSearches || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorTestResourceReplay")));
        bVerifyCombatLoot = Mode == EProbeMode::Write
            && (bVerifyFeed || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorTestCombatLoot")));
        bVerifyCaches = (Mode == EProbeMode::Write || Mode == EProbeMode::Edges)
            && (bVerifyFeed || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorTestLootCache")));
        bVerifyTrainingCache = Mode == EProbeMode::Write
            && (bVerifyGeneratedSearches || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorTestTrainingCache")));
        bVerifyBag = Mode == EProbeMode::Write
            && (bVerifyFeed || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorTestExpeditionBag")));
        if (bVerifyBag)
        {
            FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorBagCaptureDir="), BagCaptureDir);
        }
        if (bVerifyCaches && Mode == EProbeMode::Write)
        {
            FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorLootCaptureDir="), LootCaptureDir);
        }
        if ((Mode == EProbeMode::LegacyWrite || Mode == EProbeMode::LegacyRead) && !PrepareLegacyFixture(ProfileId))
        {
            return;
        }
#if WITH_DEV_AUTOMATION_TESTS
        if (SaveRetryNamespace.IsValid())
        {
            auto* Profile = Instance.IsValid() ? Instance->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>() : nullptr;
            if (!Check(Profile != nullptr, TEXT("The extraction save probe has an isolated weapon profile")))
            {
                return;
            }
            Profile->SetTestStorage(SaveRetryNamespace, false, true);
            SaveRetryStep = ESaveRetryStep::ArmWriteFailure;
            SaveRetryTicker = FTSTicker::GetCoreTicker().AddTicker(
                FTickerDelegate::CreateRaw(this, &FPlaythrough::TickPendingExtractionSave));
        }
#endif
        if (bTrial)
        {
            Searches = {
                {SettlementTrialMission, NAME_None, SettlementTrialMap, EScenario::EarlyEmpty},
                {SettlementTrialMission, NAME_None, SettlementTrialMap, EScenario::Final},
                {SettlementTrialMission, NAME_None, SettlementTrialMap, EScenario::EarlyWithWeapon}
            };
        }
        else if (Mode == EProbeMode::Write)
        {
            Searches = {
                {ShotgunMission, ShotgunId, TEXT("/Game/Maps/TestMaps/SupplyVault"), EScenario::Final},
                {RifleMission, RifleId, TEXT("/Game/Maps/TestMaps/AbandonedGuardroom"), EScenario::Final}
            };
            if (bVerifyResourceReplay)
            {
                FSearch ShotgunReplay = Searches[0];
                FSearch RifleReplay = Searches[1];
                ShotgunReplay.bReplayForResources = true;
                RifleReplay.bReplayForResources = true;
                Searches.Add(ShotgunReplay);
                Searches.Add(RifleReplay);
            }
        }
        else if (Mode == EProbeMode::Edges)
        {
            Searches = {
                {ShotgunMission, ShotgunId, TEXT("/Game/Maps/TestMaps/SupplyVault"), EScenario::EarlyEmpty},
                bVerifyCaches ? FSearch{ShotgunMission, ShotgunId, TEXT("/Game/Maps/TestMaps/SupplyVault"), EScenario::DefeatWithWeapon}
                    : FSearch{RifleMission, RifleId, TEXT("/Game/Maps/TestMaps/AbandonedGuardroom"), EScenario::DefeatWithWeapon},
                {RifleMission, RifleId, TEXT("/Game/Maps/TestMaps/AbandonedGuardroom"), EScenario::EarlyWithWeapon}
            };
        }
        if (bVerifyGeneratedSearches)
        {
            for (auto& Search : Searches)
            {
                Search.bGenerated = true;
                Search.MapPackage = Search.MissionId == ShotgunMission
                    ? TEXT("/Game/Maps/TestMaps/SupplyVaultGenerated")
                    : TEXT("/Game/Maps/TestMaps/AbandonedGuardroomGenerated");
            }
        }
        Advance(EStep::CampArrival);
        TickHandle = FWorldDelegates::OnWorldPostActorTick.AddRaw(this, &FPlaythrough::Tick);
    }

    ~FPlaythrough()
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
        FTSTicker::RemoveTicker(FeedPauseTicker);
#if WITH_DEV_AUTOMATION_TESTS
        FTSTicker::RemoveTicker(SaveRetryTicker);
#endif
        SetProbeInputController(nullptr);
    }

private:
    bool PrepareLegacyFixture(const FGuid& ProfileId)
    {
        using namespace GirlSavior::CampaignStorage;
        const FString Suffix = ProfileId.ToString(EGuidFormats::Digits);
        const FString CampaignPrefix = TEXT("CampaignTest_") + Suffix;
        LegacySlotA = TEXT("WeaponProfileTest_") + Suffix + TEXT("_A");
        LegacySlotB = TEXT("WeaponProfileTest_") + Suffix + TEXT("_B");
        CampaignSlotA = CampaignPrefix + TEXT("_A");
        CampaignSlotB = CampaignPrefix + TEXT("_B");

        FText Error;
        const auto Storage = MakeGirlSaviorLocalCampaignSlotStorage(CampaignPrefix, Error);
        if (!Storage)
        {
            UE_LOG(LogWeaponExpeditionPlaythrough, Error, TEXT("Legacy fixture storage: %s"), *Error.ToString());
            return Check(false, TEXT("Open the isolated legacy fixture namespace before using the table"));
        }

        auto CampaignA = Storage->Read(CampaignSlotA);
        const auto CampaignB = Storage->Read(CampaignSlotB);
        if (ProbeMode == EProbeMode::LegacyWrite)
        {
            if (!Check(CampaignA.Status == EGirlSaviorSlotReadStatus::Missing
                && CampaignB.Status == EGirlSaviorSlotReadStatus::Missing
                && Storage->Read(LegacySlotA).Status == EGirlSaviorSlotReadStatus::Missing
                && Storage->Read(LegacySlotB).Status == EGirlSaviorSlotReadStatus::Missing,
                TEXT("Both campaign banks and both legacy banks are missing before fixture seeding")))
            {
                return false;
            }
            auto* LegacySave = NewObject<UGirlSaviorWeaponSaveGame>();
            LegacySave->Generation = 5;
            LegacySave->UnlockedWeaponIds = {TEXT("Pistol")};
            LegacySave->ConfirmedLoadout.Slot1 = TEXT("Pistol");
            if (!Check(UGameplayStatics::SaveGameToMemory(LegacySave, LegacyBytesA)
                && UGameplayStatics::SaveDataToSlot(LegacyBytesA, LegacySlotA, 0),
                TEXT("Write the older legacy v1 bank A with only the pistol")))
            {
                return false;
            }

            LegacySave->Generation = 6;
            LegacySave->UnlockedWeaponIds = {TEXT("Pistol"), ShotgunId, RifleId};
            LegacySave->ConfirmedLoadout.Slot1 = NAME_None;
            LegacySave->ConfirmedLoadout.Slot2 = RifleId;
            LegacySave->ConfirmedLoadout.Slot3 = ShotgunId;
            if (!Check(UGameplayStatics::SaveGameToMemory(LegacySave, LegacyBytesB)
                && UGameplayStatics::SaveDataToSlot(LegacyBytesB, LegacySlotB, 0),
                TEXT("Write the newest legacy v1 bank B with all three weapons and an empty slot one")))
            {
                return false;
            }
        }
        else
        {
            const FBank Campaign = DecodeCampaignBank(MoveTemp(CampaignA));
            if (!Check(Campaign.Status == EBankStatus::Valid && Campaign.Generation == 1
                && CampaignB.Status == EGirlSaviorSlotReadStatus::Missing,
                TEXT("Restart finds only the imported generation-one campaign before opening the table")))
            {
                return false;
            }
            CampaignBytesBeforeRead = Campaign.Bytes;
        }

        FBank LegacyA = DecodeLegacyBank(Storage->Read(LegacySlotA));
        FBank LegacyB = DecodeLegacyBank(Storage->Read(LegacySlotB));
        if (!Check(LegacyA.Status == EBankStatus::Valid && LegacyA.Generation == 5
            && LegacyB.Status == EBankStatus::Valid && LegacyB.Generation == 6,
            TEXT("Both legacy v1 banks decode at their expected generations")))
        {
            return false;
        }
        if (ProbeMode == EProbeMode::LegacyWrite)
        {
            return Check(LegacyBytesA == LegacyA.Bytes && LegacyBytesB == LegacyB.Bytes,
                TEXT("Both seeded legacy banks read back byte-for-byte before import"));
        }
        LegacyBytesA = MoveTemp(LegacyA.Bytes);
        LegacyBytesB = MoveTemp(LegacyB.Bytes);
        return true;
    }

    bool VerifyLegacyFixture(const UGirlSaviorCampPreparationWidget& Modal, const UGirlSaviorWeaponProfileSubsystem& Profile)
    {
        const auto& Owned = Profile.GetUnlockedWeaponIds();
        const auto& Loadout = Profile.GetConfirmedLoadout();
        const auto* Campaign = Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
        const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
        if (!Check(Owned.Num() == 3 && Owned.Contains(TEXT("Pistol")) && Owned.Contains(RifleId) && Owned.Contains(ShotgunId)
            && Loadout.Slot1.IsNone() && Loadout.Slot2 == RifleId && Loadout.Slot3 == ShotgunId
            && Modal.GetConfigureButton()->GetIsEnabled() && State && State->ExpeditionReceipts.IsEmpty()
            && Campaign->GetGeneration() == 1,
            TEXT("Both search cards are complete and generation one has all weapons, ordered slots and no expedition receipts")))
        {
            return false;
        }

        TArray<uint8> ReadA;
        TArray<uint8> ReadB;
        if (!Check(UGameplayStatics::LoadDataFromSlot(ReadA, LegacySlotA, 0) && ReadA == LegacyBytesA
            && UGameplayStatics::LoadDataFromSlot(ReadB, LegacySlotB, 0) && ReadB == LegacyBytesB,
            TEXT("Both legacy banks remain byte-for-byte unchanged after opening the table")))
        {
            return false;
        }
        UE_LOG(LogWeaponExpeditionPlaythrough, Display, TEXT("E3 LEGACY CRC32 A=%08X bytes=%d B=%08X bytes=%d"),
            FCrc::MemCrc32(ReadA.GetData(), ReadA.Num()), ReadA.Num(),
            FCrc::MemCrc32(ReadB.GetData(), ReadB.Num()), ReadB.Num());

        TArray<uint8> CampaignBytes;
        if (!Check(UGameplayStatics::LoadDataFromSlot(CampaignBytes, CampaignSlotA, 0)
            && !UGameplayStatics::DoesSaveGameExist(CampaignSlotB, 0),
            TEXT("Only campaign bank A exists after opening the table")))
        {
            return false;
        }
        return ProbeMode == EProbeMode::LegacyWrite || Check(CampaignBytes == CampaignBytesBeforeRead,
            TEXT("Opening the table after restart leaves the imported campaign bytes unchanged"));
    }

    bool VerifyExtractionReceipts(int32 ExpectedCount = 2)
    {
        const auto* Campaign = Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
        const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
        if (!Check(State && State->ExpeditionReceipts.Num() == ExpectedCount,
            TEXT("Camp sees the expected number of durable expedition receipts")))
        {
            return false;
        }

        const auto* Shotgun = State->ExpeditionReceipts.FindByPredicate([](const FGirlSaviorExpeditionReceipt& Receipt)
        {
            return Receipt.MissionId == ShotgunMission && Receipt.ExtractedWeaponId == ShotgunId;
        });
        const auto* Rifle = State->ExpeditionReceipts.FindByPredicate([](const FGirlSaviorExpeditionReceipt& Receipt)
        {
            return Receipt.MissionId == RifleMission && Receipt.ExtractedWeaponId == RifleId;
        });
        if (!Check(Shotgun && Rifle && Shotgun->RunId.IsValid() && Rifle->RunId.IsValid() && Shotgun->RunId != Rifle->RunId,
            TEXT("The shotgun and rifle receipts match their missions and have distinct run IDs")))
        {
            return false;
        }
        if (ExpectedCount == 4)
        {
            const auto& ShotgunReplay = State->ExpeditionReceipts[2];
            const auto& RifleReplay = State->ExpeditionReceipts[3];
            TMap<FName, int32> Credits;
            for (const auto& Receipt : State->ExpeditionReceipts)
            {
                for (const auto& Material : Receipt.ResourceCredits)
                {
                    Credits.FindOrAdd(Material.Key) += Material.Value;
                }
            }
            return Check(ShotgunReplay.MissionId == ShotgunMission && RifleReplay.MissionId == RifleMission
                && ShotgunReplay.ExtractedWeaponId.IsNone() && RifleReplay.ExtractedWeaponId.IsNone()
                && ShotgunReplay.ResourceCredits.Num() >= 2 && RifleReplay.ResourceCredits.Num() >= 2
                && State->Warehouse.OrderIndependentCompareEqual(Credits),
                TEXT("Both resource-only receipts and their exact warehouse totals survive campaign reload"));
        }
        return true;
    }

    bool VerifyEdgeReceipts()
    {
        const auto* Campaign = Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
        const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
        if (!Check(State && State->ExpeditionReceipts.Num() == 3, TEXT("All three terminal outcomes have durable receipts")))
        {
            return false;
        }
        const auto& Receipts = State->ExpeditionReceipts;
        return Check(Receipts[0].MissionId == ShotgunMission && Receipts[0].Outcome == EGirlSaviorExpeditionOutcome::Extracted
            && Receipts[0].ExtractedWeaponId.IsNone() && Receipts[1].MissionId == Searches[1].MissionId
            && Receipts[1].Outcome == EGirlSaviorExpeditionOutcome::Defeated && Receipts[1].ExtractedWeaponId.IsNone()
            && Receipts[2].MissionId == RifleMission && Receipts[2].Outcome == EGirlSaviorExpeditionOutcome::Extracted
            && Receipts[2].ExtractedWeaponId == RifleId, TEXT("Empty exit, defeat and rifle extraction persisted in order"))
            && (!bVerifyCaches || Check(Receipts[1].ResourceCredits.Num() == 1
                && Receipts[1].ResourceCredits.FindRef(TEXT("TwilightAlloyShard")) == 1,
                TEXT("Defeat credits one of two shards and rounds the single unique cache material down to zero")));
    }

    void Advance(EStep Next)
    {
        Step = Next;
        const bool bGeneratedTravel = Searches.IsValidIndex(SearchIndex) && Searches[SearchIndex].bGenerated
            && Next >= EStep::PendingLaunch;
        const double TimeoutSeconds = Next == EStep::ClearRoom ? (bGeneratedTravel ? 120.0 : 65.0)
            : (bGeneratedTravel ? 75.0 : 25.0);
        Deadline = FPlatformTime::Seconds() + TimeoutSeconds;
        NextPathQueryAt = 0.0;
        PathDestination = FVector::ZeroVector;
        PathPoints.Reset();
        bLastPathComplete = false;
    }

    bool Check(bool bPass, const TCHAR* Label)
    {
        ++Checks;
        if (!bPass)
        {
            UE_LOG(LogWeaponExpeditionPlaythrough, Error, TEXT("E3 FAIL search=%d step=%d %s"), SearchIndex, int32(Step), Label);
            Finish(false);
            return false;
        }
        UE_LOG(LogWeaponExpeditionPlaythrough, Display, TEXT("E3 PASS search=%d %s"), SearchIndex, Label);
        return true;
    }

    void Finish(bool bPass)
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
        TickHandle.Reset();
        FTSTicker::RemoveTicker(FeedPauseTicker);
        FeedPauseTicker.Reset();
#if WITH_DEV_AUTOMATION_TESTS
        FTSTicker::RemoveTicker(SaveRetryTicker);
        SaveRetryTicker.Reset();
#endif
        SetProbeInputController(nullptr);
        UE_LOG(LogWeaponExpeditionPlaythrough, Display, TEXT("E3 RESULT %s mode=%d checks=%d returns=%d"),
            bPass ? TEXT("PASS") : TEXT("FAIL"), int32(ProbeMode), Checks, SearchIndex);
        if (!GIsEditor)
        {
            FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1, TEXT("WeaponExpeditionPlaythrough"));
        }
    }

    bool Click(UButton* Button, const TCHAR* Label)
    {
        if (!Check(Button && Button->GetIsEnabled(), Label))
        {
            return false;
        }
        Button->OnClicked.Broadcast();
        return true;
    }

    void Tick(UWorld* World, ELevelTick, float)
    {
        if (!World || !World->IsGameWorld() || World->GetGameInstance() != Instance.Get())
        {
            return;
        }
        auto* Player = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
        if (bAllowBackgroundInput && Player != ProbeInputController.Get())
        {
            SetProbeInputController(Player);
        }
        auto* Hero = Player ? Cast<AGirlSaviorCharacter>(Player->GetPawn()) : nullptr;
        if (FPlatformTime::Seconds() > Deadline)
        {
            const auto* LocalPlayer = Player ? Player->GetLocalPlayer() : nullptr;
            const FViewport* Viewport = LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->Viewport : nullptr;
            UE_LOG(LogWeaponExpeditionPlaythrough, Error,
                TEXT("E3 timeout map=%s pawn=%s focus=%d foreground=%d gameplay=%d moveKeys=%d"), *World->GetMapName(),
                Hero ? *Hero->GetActorLocation().ToString() : TEXT("none"), Viewport && Viewport->HasFocus(),
                Viewport && Viewport->IsForegroundWindow(), Player && Player->CanUseGameplayInput(), HeldMoveKeys.Num());
            if (bVerifyGeneratedSearches && Searches.IsValidIndex(SearchIndex))
            {
                const auto& Search = Searches[SearchIndex];
                UE_LOG(LogWeaponExpeditionPlaythrough, Error,
                    TEXT("Step30 timeout mission=%s expectedMap=%s generated=%d replay=%d destination=%s nextWaypoint=%s remainingWaypoints=%d completePath=%d"),
                    *Search.MissionId.ToString(), Search.MapPackage, Search.bGenerated, Search.bReplayForResources,
                    *PathDestination.ToString(), PathPoints.IsEmpty() ? TEXT("none") : *PathPoints[0].ToString(),
                    PathPoints.Num(), bLastPathComplete);
            }
            Check(false, TEXT("The expected action completes before the step deadline"));
            return;
        }
        auto* Profile = Instance->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
        if (!Hero || !Profile)
        {
            return;
        }
        if (auto* Camp = Cast<AGirlSaviorCampPlayerController>(Player))
        {
            TickCamp(*World, *Camp, *Hero, *Profile);
        }
        else if (Searches.IsValidIndex(SearchIndex))
        {
            TickRoute(*World, *Player, *Hero, *Profile);
        }
    }

    void SetProbeInputController(AGirlSaviorPlayerController* Player)
    {
        if (auto* Previous = ProbeInputController.Get())
        {
            Previous->SetAllowBackgroundViewportInputForTest(false);
        }
        ProbeInputController = Player;
        if (Player)
        {
            Player->SetAllowBackgroundViewportInputForTest(true);
        }
    }

    void TickCamp(UWorld& World, AGirlSaviorCampPlayerController& Camp, AGirlSaviorCharacter& Hero,
        UGirlSaviorWeaponProfileSubsystem& Profile)
    {
        TActorIterator<AGirlSaviorExpeditionTable> Table(&World);
        const auto* Modal = Cast<UGirlSaviorCampPreparationWidget>(Camp.GetModalWidget());
        const FSearch* Search = Searches.IsValidIndex(SearchIndex) ? &Searches[SearchIndex] : nullptr;
        if (auto* ResultWidget = Cast<UGirlSaviorExpeditionResultsWidget>(Camp.GetModalWidget()))
        {
            const auto* Campaign = Profile.GetCampaignSave();
            const auto* Receipt = Campaign ? Campaign->GetPendingExpeditionResult() : nullptr;
            if (!Receipt || !ResultWidget->HasRequiredControls())
            {
                return;
            }
            if (!ResultsCaptureDir.IsEmpty() && LastCapturedResult != Receipt->RunId)
            {
                if (ResultCapturePending != Receipt->RunId)
                {
                    ResultCapturePending = Receipt->RunId;
                    ResultCaptureReadyAt = FPlatformTime::Seconds() + 0.25;
                }
                if (FPlatformTime::Seconds() < ResultCaptureReadyAt)
                {
                    return;
                }
                LastCapturedResult = Receipt->RunId;
                const FString FileName = FString::Printf(TEXT("ExpeditionResults_%d.png"), SearchIndex);
                FScreenshotRequest::RequestScreenshot(ResultsCaptureDir / FileName, true, false, false, FIntRect(), true);
                return;
            }
            if (bExpectUnreadResult)
            {
                if (!Check(Receipt->bHasFullReport && !Camp.CanUseGameplayInput(), TEXT("Restart opens the original unread Camp report")))
                {
                    return;
                }
                bExpectUnreadResult = false;
            }
            if (Search && (Step == EStep::Outcome || Step == EStep::ExitPressed))
            {
                if (!CheckOutcome(*Receipt, Profile, *Search))
                {
                    return;
                }
                ++SearchIndex;
                if (bLeaveResultsUnread && SearchIndex == Searches.Num())
                {
                    if (Check(Campaign->GetPendingExpeditionResult() == Receipt, TEXT("Last report stays unread after the write run"))
                        && VerifyExtractionReceipts(Searches.Num()))
                    {
                        Finish(true);
                    }
                    return;
                }
                Advance(EStep::CampArrival);
            }
            ResultWidget->OnAcknowledge.ExecuteIfBound();
            if (Check(!Campaign->GetPendingExpeditionResult(), TEXT("Camp report is acknowledged without awarding again")))
            {
                Advance(EStep::CampArrival);
            }
            return;
        }
        switch (Step)
        {
        case EStep::CampArrival:
            if (Table && Camp.CanUseGameplayInput())
            {
                if (bExpectUnreadResult)
                {
                    Check(false, TEXT("Restart must open the unread Camp report before enabling gameplay"));
                    return;
                }
                FVector Position = Table->GetInteractionLocation() + FVector(-115, -65, 0);
                Position.Z = Hero.GetActorLocation().Z;
                Hero.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
                if (auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Camp.PlayerCameraManager))
                {
                    Camera->RequestFollowSnap();
                }
                Advance(EStep::TablePrompt);
            }
            else
            {
                FocusGameViewport(Camp);
            }
            break;
        case EStep::TablePrompt:
            if (Table && Camp.GetDisplayedTarget() == *Table && SendViewportKey(Camp, EKeys::E, IE_Pressed))
            {
                Advance(EStep::Cards);
            }
            break;
        case EStep::Cards:
            if (!Modal || Camp.GetCurrentPage() != EGirlSaviorCampPage::Missions)
            {
                break;
            }
            SendViewportKey(Camp, EKeys::E, IE_Released);
            if (!VerifyCards(*Modal, Profile))
            {
                return;
            }
            if (!Search)
            {
                if (bTrial)
                {
                    Finish(true);
                    return;
                }
                if (ProbeMode == EProbeMode::LegacyWrite || ProbeMode == EProbeMode::LegacyRead)
                {
                    if (VerifyLegacyFixture(*Modal, Profile))
                    {
                        Finish(true);
                    }
                    return;
                }
                const auto& OwnedWeapons = Profile.GetUnlockedWeaponIds();
                const auto& Loadout = Profile.GetConfirmedLoadout();
                const bool bCanPrepare = Modal->GetConfigureButton()->GetIsEnabled();
                const bool bPassed = ProbeMode == EProbeMode::Edges
                    ? Check(OwnedWeapons.Num() == 2 && OwnedWeapons.Contains(RifleId) && !OwnedWeapons.Contains(ShotgunId)
                        && bCanPrepare, TEXT("Only the early-extracted rifle is owned and the empty-exit shotgun search is available"))
                    : Check(OwnedWeapons.Num() == 3 && OwnedWeapons.Contains(ShotgunId) && OwnedWeapons.Contains(RifleId)
                        && bCanPrepare && Loadout.Slot1 == TEXT("Pistol") && Loadout.Slot2 == ShotgunId && Loadout.Slot3.IsNone(),
                        TEXT("Both owned rewards remain available as resource runs with the same confirmed slots"));
                if (bPassed && (ProbeMode != EProbeMode::Read || VerifyExtractionReceipts(bVerifyResourceReplay ? 4 : 2))
                    && (ProbeMode != EProbeMode::Write || Searches.Num() < 4 || VerifyExtractionReceipts(Searches.Num()))
                    && (ProbeMode != EProbeMode::Edges || VerifyEdgeReceipts()))
                {
                    Finish(true);
                }
                return;
            }
            if (SearchIndex == 0 && !Check(Profile.GetUnlockedWeaponIds().Num() == 1
                && Profile.GetUnlockedWeaponIds().Contains(TEXT("Pistol")), TEXT("Fresh profile owns only the pistol")))
            {
                return;
            }
            if (!bTrial && ProbeMode == EProbeMode::Write && SearchIndex == 1 && Profile.GetConfirmedLoadout().Slot2 != ShotgunId)
            {
                Camp.OpenWeaponLoadout();
                Advance(EStep::Loadout);
                break;
            }
            SelectAndPrepare(Camp, *Modal, *Search);
            break;
        case EStep::Loadout:
            if (const auto* Editor = Cast<UGirlSaviorWeaponLoadoutWidget>(Camp.GetModalWidget()))
            {
                if (Click(Editor->GetCardButton(ShotgunId), TEXT("The extracted shotgun is selectable in the weapon editor"))
                    && Click(Editor->GetSlotButton(1), TEXT("Assign the shotgun to slot two"))
                    && Click(Editor->GetConfirmButton(), TEXT("Confirm the next expedition loadout")))
                {
                    Advance(EStep::Cards);
                }
            }
            break;
        case EStep::Preparation:
            if (Modal && Camp.GetCurrentPage() == EGirlSaviorCampPage::Preparation)
            {
                StartSelectedMission(Camp, *Modal, Profile);
            }
            break;
        default:
            break;
        }
    }

    bool VerifyCards(const UGirlSaviorCampPreparationWidget& Modal, const UGirlSaviorWeaponProfileSubsystem& Profile)
    {
        const auto& Cards = Modal.GetExpeditionCardViews();
        if (bVerifyGeneratedSearches)
        {
            for (const auto& Search : {FSearch{ShotgunMission, ShotgunId, nullptr, EScenario::Final},
                FSearch{RifleMission, RifleId, nullptr, EScenario::Final}})
            {
                const auto* Card = Cards.FindByPredicate([&Search](const auto& Entry) { return Entry.MissionId == Search.MissionId; });
                const auto ExpectedStatus = Profile.GetUnlockedWeaponIds().Contains(Search.RewardId)
                    ? EGirlSaviorExpeditionCardStatus::Completed : EGirlSaviorExpeditionCardStatus::Available;
                if (!Check(Card && Card->LocationIcon && !Card->RewardName.IsEmpty() && Card->Status == ExpectedStatus,
                    TEXT("The ordinary Table shows the weapon card and actual ownership")))
                {
                    return false;
                }
            }
            return true;
        }
        const int32 FirstRegularCard = bTrial ? 1 : 0;
        if (!Check(Cards.Num() == FirstRegularCard + 4
            && Cards[FirstRegularCard].MissionId == ShotgunMission
            && Cards[FirstRegularCard + 1].MissionId == RifleMission
            && Cards[FirstRegularCard + 2].MissionId == FName(TEXT("Rescue.Liora"))
            && Cards[FirstRegularCard + 3].MissionId == FName(TEXT("Hunt.Stonebreaker")),
            TEXT("The regular Table cards retain their order, followed by the Hunt")))
        {
            return false;
        }
        if (bTrial)
        {
            return Check(Cards[0].MissionId == SettlementTrialMission
                && Cards[0].Status == EGirlSaviorExpeditionCardStatus::Available && Cards[0].RewardName.IsEmpty(),
                TEXT("The trial is available through the real table with no weapon reward"));
        }
        return Check(Cards[0].LocationIcon && Cards[1].LocationIcon && Cards[0].LocationIcon != Cards[1].LocationIcon
            && !Cards[0].DisplayName.IsEmpty() && !Cards[1].DisplayName.IsEmpty()
            && !Cards[0].Description.IsEmpty() && !Cards[1].Description.IsEmpty()
            && !Cards[0].EnemyLabels.IsEmpty() && !Cards[1].EnemyLabels.IsEmpty()
            && !Cards[0].RewardName.IsEmpty() && !Cards[1].RewardName.IsEmpty()
            && (Cards[0].Status == EGirlSaviorExpeditionCardStatus::Completed) == Profile.GetUnlockedWeaponIds().Contains(ShotgunId)
            && (Cards[1].Status == EGirlSaviorExpeditionCardStatus::Completed) == Profile.GetUnlockedWeaponIds().Contains(RifleId),
            TEXT("Cards display distinct art, mission information, rewards and actual ownership"));
    }

    void SelectAndPrepare(AGirlSaviorCampPlayerController& Camp, const UGirlSaviorCampPreparationWidget& Modal, const FSearch& Search)
    {
        auto* Card = Modal.GetExpeditionCard(Search.MissionId);
        if (Click(Card ? Card->GetActivationButton() : nullptr, TEXT("Select the requested card through its UMG button"))
            && Check(Modal.GetSelectedExpeditionMissionId() == Search.MissionId && Camp.GetDraft().GetMissionId() == Search.MissionId,
                TEXT("The card and travel draft agree on the selected mission"))
            && Click(Modal.GetConfigureButton(), TEXT("Open preparation for the selected mission")))
        {
            Advance(EStep::Preparation);
        }
    }

    void StartSelectedMission(AGirlSaviorCampPlayerController& Camp, const UGirlSaviorCampPreparationWidget& Modal,
        const UGirlSaviorWeaponProfileSubsystem& Profile)
    {
        if (!Check(Camp.GetDraft().GetAbilityIds().IsEmpty() && Modal.GetLaunchButton()
            && Modal.GetLaunchButton()->GetIsEnabled(), TEXT("The weapon expedition can launch without support")))
        {
            return;
        }
        RunLoadout = Profile.GetConfirmedLoadout();
        if (Click(Modal.GetLaunchButton(), TEXT("Launch the selected expedition from preparation")))
        {
            Advance(EStep::PendingLaunch);
        }
    }

    bool MoveTo(UWorld& World, AGirlSaviorCharacter& Hero, const FVector& Destination, double StopDistanceCm)
    {
        const FVector Position = Hero.GetActorLocation();
        const bool bGenerated = Searches.IsValidIndex(SearchIndex) && Searches[SearchIndex].bGenerated;
        if (FVector::DistSquared2D(Position, Destination) <= FMath::Square(StopDistanceCm))
        {
            ApplyRouteMovement(Hero, FVector::ZeroVector, bGenerated);
            return true;
        }
        const double Now = World.GetTimeSeconds();
        if (Now >= NextPathQueryAt || !Destination.Equals(PathDestination, bGenerated ? 50.0 : 90.0))
        {
            NextPathQueryAt = Now + (bGenerated ? 0.45 : 0.75);
            PathDestination = Destination;
            PathPoints.Reset();
            FVector PathGoal = Destination;
            if (bGenerated)
            {
                const auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
                FNavLocation NavGoal;
                if (Navigation && Navigation->ProjectPointToNavigation(Destination, NavGoal, FVector(100.0, 100.0, 250.0)))
                {
                    PathGoal = NavGoal.Location;
                }
            }
            const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(&World, Position, PathGoal, &Hero);
            bLastPathComplete = Path && Path->IsValid() && !Path->IsPartial();
            if (bLastPathComplete)
            {
                PathPoints = Path->PathPoints;
            }
        }
        const double WaypointReachCm = bGenerated ? 70.0 : 100.0;
        while (!PathPoints.IsEmpty() && FVector::DistSquared2D(Position, PathPoints[0]) < FMath::Square(WaypointReachCm))
        {
            PathPoints.RemoveAt(0);
        }
        // The ward may start off the navmesh. Use direct movement for nearby targets until a path becomes available.
        if (bGenerated && PathPoints.IsEmpty() && FVector::DistSquared2D(Position, Destination) > FMath::Square(1250.0))
        {
            ApplyRouteMovement(Hero, FVector::ZeroVector, bGenerated);
            return false;
        }
        const FVector NextPosition = PathPoints.IsEmpty() ? Destination : PathPoints[0];
        ApplyRouteMovement(Hero, NextPosition - Position, bGenerated);
        return false;
    }

    void ApplyRouteMovement(AGirlSaviorCharacter& Hero, const FVector& WaypointDelta, bool bGenerated)
    {
        const FVector Direction = WaypointDelta.GetSafeNormal2D();
        if (!bGenerated)
        {
            SetMovementKeys(Hero, Direction);
            return;
        }

        auto* Player = Cast<APlayerController>(Hero.GetController());
        const auto* Camera = Player ? Cast<AGirlSaviorPlayerCameraManager>(Player->PlayerCameraManager) : nullptr;
        auto* Input = Player ? Cast<UEnhancedPlayerInput>(Player->PlayerInput) : nullptr;
        const auto* MoveAction = FindObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
        if (!Camera || !Input || !MoveAction)
        {
            Check(false, TEXT("Generated-route movement uses the bound Axis2D action"));
            return;
        }
        if (!HeldMoveKeys.IsEmpty())
        {
            SetMovementKeys(Hero, FVector::ZeroVector);
        }

        // Preserve the path's direction at angled joins, where keyboard rounding can steer into a wall.
        const FVector SteeredDirection = Direction * FMath::Min(1.0, WaypointDelta.Size2D() / 100.0);
        const FVector2D Intent(FVector::DotProduct(SteeredDirection, Camera->ToWorldMoveIntent(FVector2D(1, 0))),
            FVector::DotProduct(SteeredDirection, Camera->ToWorldMoveIntent(FVector2D(0, 1))));
        Input->InjectInputForAction(MoveAction, FInputActionValue(Intent));
    }

    void SetMovementKeys(AGirlSaviorCharacter& Hero, const FVector& WorldDirection)
    {
        auto* Player = Cast<APlayerController>(Hero.GetController());
        const auto* Camera = Player ? Cast<AGirlSaviorPlayerCameraManager>(Player->PlayerCameraManager) : nullptr;
        if (!Camera)
        {
            return;
        }
        const double Right = FVector::DotProduct(WorldDirection, Camera->ToWorldMoveIntent(FVector2D(1, 0)));
        const double Forward = FVector::DotProduct(WorldDirection, Camera->ToWorldMoveIntent(FVector2D(0, 1)));
        const FKey Keys[] = {EKeys::A, EKeys::D, EKeys::S, EKeys::W};
        const bool Pressed[] = {Right < -0.4, Right > 0.4, Forward < -0.4, Forward > 0.4};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
        {
            const bool bWasPressed = HeldMoveKeys.Contains(Keys[Index]);
            // Initial viewport activation after travel can flush a key the probe still wants held.
            const bool bShouldResendPress = Pressed[Index] && !Player->IsInputKeyDown(Keys[Index]);
            if ((Pressed[Index] != bWasPressed || bShouldResendPress)
                && SendViewportKey(*Player, Keys[Index], Pressed[Index] ? IE_Pressed : IE_Released))
            {
                if (Pressed[Index])
                {
                    HeldMoveKeys.Add(Keys[Index]);
                }
                else
                {
                    HeldMoveKeys.Remove(Keys[Index]);
                }
            }
        }
    }

    void TickRoute(UWorld& World, AGirlSaviorPlayerController& Player, AGirlSaviorCharacter& Hero,
        UGirlSaviorWeaponProfileSubsystem& Profile)
    {
        TActorIterator<AGirlSaviorCombatEncounter> EncounterIt(&World);
        auto* Encounter = EncounterIt ? *EncounterIt : nullptr;
        auto* Route = Encounter ? Encounter->GetBoundExpeditionRoute() : nullptr;
        const FSearch& Search = Searches[SearchIndex];
        const bool bExpectedDefeat = Search.Scenario == EScenario::DefeatWithWeapon && Step == EStep::Outcome;
        if (Encounter && Encounter->GetRunState() == EGirlSaviorRunState::Defeated
            && (Step < EStep::PickupPressed || (bVerifyGeneratedSearches && !bExpectedDefeat)))
        {
            UE_LOG(LogWeaponExpeditionPlaythrough, Error, TEXT("E3 defeat pawn=%s lastShotTime=%.2f remainingEnemies=%d"),
                *Hero.GetActorLocation().ToString(), Hero.GetFireComponent()->GetNextShotGameTime(), Encounter->GetLivingEnemies().Num());
            Check(false, TEXT("The hero survived the expected route combat"));
            return;
        }
        const bool bCheckingLostBagFocus = Step == EStep::CheckBagInput && BagInputStep == EBagInputStep::FocusLost;
        if (!Encounter || !Route || (!bCheckingLostBagFocus && !Player.CanUseGameplayInput() && Step < EStep::ExitPressed))
        {
            if (Encounter && Encounter->GetRunState() == EGirlSaviorRunState::Recovery)
            {
                UE_LOG(LogWeaponExpeditionPlaythrough, Error, TEXT("E3 premature recovery %s"), *Encounter->GetRecoveryMessage().ToString());
                Check(false, TEXT("The saved route binds its authored scene"));
            }
            else
            {
                FocusGameViewport(Player);
            }
            return;
        }
        switch (Step)
        {
        case EStep::PendingLaunch:
            if (CheckRouteLaunch(World, *Encounter, *Route, Search))
            {
                const auto& Loot = Encounter->GetExpeditionLoot();
                if (bVerifyFeed)
                {
                    const auto* Feed = FindLootFeed(Player);
                    if (!Check(Feed && Feed->GetClass()->GetFName() == FName(TEXT("WBP_LootFeed_C"))
                        && Feed->GetEntries().IsEmpty() && Feed->GetVisibility() == ESlateVisibility::Collapsed,
                        TEXT("The authored loot feed starts collapsed and never carries previous run rows")))
                    {
                        return;
                    }
                }
                if (bVerifyBag)
                {
                    const auto* HUD = Cast<AGirlSaviorCombatHUD>(Player.GetHUD());
                    const auto* Bag = HUD ? HUD->GetExpeditionBagWidget() : nullptr;
                    if (!Check(!Player.IsExpeditionBagHeld() && Bag && Bag->IsVisible() && !Bag->IsBagPanelVisible()
                        && Bag->GetDisplayedBagView().Rows.IsEmpty(),
                        TEXT("The authored compact bag starts empty without a retained hold on either route")))
                    {
                        return;
                    }
                }
                if (!Check(Loot.HasActiveRun() && Loot.GetBagState().MaterialCounts.IsEmpty()
                    && Loot.GetBagState().IndividualFinds.IsEmpty()
                    && Route->IsResourceReplay() == Search.bReplayForResources,
                    TEXT("Both routes admit fresh loot and match the requested hunt or resource replay")))
                {
                    return;
                }
                if (ShouldProbeCache(Search))
                {
                    const auto Snapshot = Loot.CaptureRunLoot();
                    const auto* Cache = Snapshot.Caches.Find(GetFinalCacheId(Search));
                    if (!Check(Snapshot.Caches.Num() == Route->LootCaches.Num() && Cache && !Cache->bOpened && Cache->ResolvedAwards.Num() == 1
                        && Cache->ResolvedAwards[0].Count == 1 && Loot.GetBagState().IndividualFinds.IsEmpty(),
                        TEXT("The final cache starts closed with its original preselected reward")))
                    {
                        return;
                    }
                    ExpectedCacheMaterialId = Cache->ResolvedAwards[0].MaterialId;
                }
                if (Search.bReplayForResources)
                {
                    const auto* Campaign = Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
                    const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
                    if (!Check(State && Profile.GetUnlockedWeaponIds().Contains(Search.RewardId)
                        && Route->GetPendingWeaponId().IsNone() && !Route->WeaponPickup->VisualMesh->IsVisible(),
                        TEXT("The repeat keeps the owned weapon in the profile and hides the world pickup")))
                    {
                        return;
                    }
                    WarehouseBeforeReplay = State->Warehouse;
                }
                CombatPassageWaypoint = 0;
                Advance(EStep::Entry);
                if (!bTrial && ProbeMode == EProbeMode::Write && SearchIndex == 1)
                {
                    bSelectingExtractedShotgun = Check(SendViewportKey(Player, EKeys::Two, IE_Pressed),
                        TEXT("Send Key 2 to equip the extracted shotgun"));
                }
            }
            break;
        case EStep::Entry:
        {
            if (bSelectingExtractedShotgun)
            {
                SendViewportKey(Player, EKeys::Two, IE_Released);
                bSelectingExtractedShotgun = false;
                if (!Check(Hero.GetFireComponent()->GetActiveWeaponSlot() == 1,
                    TEXT("Key 2 equips the extracted shotgun in the rifle expedition")))
                {
                    return;
                }
            }
            const FVector EntryCenter = Route->GetEntryRoom()->GetActorLocation();
            const FVector EntryApproach = Search.bGenerated ? EntryCenter + FVector(600.0, 0.0, 0.0) : EntryCenter;
            if (Search.bGenerated && Encounter->GetRunState() == EGirlSaviorRunState::Waiting)
            {
                // The protected spawn is outside the navmesh. Its straight egress was already admitted by the materializer.
                SetMovementKeys(Hero, (EntryApproach - Hero.GetActorLocation()).GetSafeNormal2D());
                break;
            }
            if (MoveTo(World, Hero, EntryApproach, 100.0)
                && Encounter->GetRunState() == EGirlSaviorRunState::Active)
            {
                if (Search.bGenerated && (Search.Scenario == EScenario::EarlyEmpty || Search.Scenario == EScenario::DefeatWithWeapon))
                {
                    Advance(EStep::BypassIntroduction);
                }
                else
                {
                    Advance(bVerifyBag && SearchIndex == 0 && Search.Scenario == EScenario::Final ? EStep::CheckBagInput
                        : (Search.Scenario == EScenario::EarlyEmpty ? EStep::WalkToExit : EStep::ClearRoom));
                }
            }
            break;
        }
        case EStep::BypassIntroduction:
        {
            const auto* EntryRoom = Route->GetEntryRoom();
            const auto* Introduction = EntryRoom && EntryRoom->Neighbors.Num() == 1
                ? EntryRoom->Neighbors[0].Room.Get() : nullptr;
            if (!Introduction)
            {
                Check(false, TEXT("The generated entry leads to its separate introduction"));
                return;
            }
            const FVector Lane[] = { FVector(-850, 0, 0), FVector(-850, 525, 0), FVector(850, 525, 0), FVector(850, 0, 0) };
            const FVector Target = Introduction->GetActorLocation() + Lane[CombatPassageWaypoint];
            if (MoveTo(World, Hero, Target, 65.0) && ++CombatPassageWaypoint == UE_ARRAY_COUNT(Lane))
            {
                Advance(Search.Scenario == EScenario::EarlyEmpty ? EStep::WalkToExit : EStep::ClearRoom);
            }
            break;
        }
        case EStep::CheckBagInput:
            TickBagInputProbe(World, Player, Hero);
            break;
        case EStep::ClearRoom:
            ClearRequiredEnemies(World, Player, Hero, *Encounter, *Route);
            break;
        case EStep::CheckLockedCache:
        case EStep::LockedCachePressed:
        case EStep::OpenCache:
        case EStep::CachePressed:
        case EStep::RetryCache:
        case EStep::CacheRepeated:
        case EStep::CacheFirePressed:
        case EStep::CacheDashing:
        case EStep::RevisitCache:
            TickCacheProbe(World, Player, Hero, *Encounter, *Route, Search);
            break;
        case EStep::CheckLockedTrainingCache:
        case EStep::LockedTrainingCachePressed:
        case EStep::OpenTrainingCache:
        case EStep::TrainingCachePressed:
        case EStep::RetryTrainingCache:
        case EStep::TrainingCacheRepeated:
            TickTrainingCache(World, Player, Hero, *Encounter, *Route, Search);
            break;
        case EStep::CheckFullBag:
        case EStep::RestoreBagView:
            TickBagLayoutProbe(World, Player, *Encounter, Hero, Search);
            break;
        case EStep::CheckLootFeed:
            TickLootFeedProbe(World, Player, *Encounter, *Route, Hero, Search);
            break;
        case EStep::Pickup:
            if (MoveTo(World, Hero, Route->WeaponPickup->GetActorLocation(), 42.0)
                && (Search.bReplayForResources
                    ? Check(Route->GetInteractionView(Hero).Prompt.IsEmpty(), TEXT("The old pickup position has no weapon prompt"))
                    : Route->WeaponPickup->IsPawnInReach(Hero))
                && SendViewportKey(Player, EKeys::E, IE_Pressed))
            {
                Advance(EStep::PickupPressed);
            }
            break;
        case EStep::PickupPressed:
            SendViewportKey(Player, EKeys::E, IE_Released);
            if (Search.bReplayForResources)
            {
                if (Check(Route->GetPendingWeaponId().IsNone()
                    && Encounter->GetExpeditionLoot().GetBagState().IndividualFinds.IsEmpty()
                    && Profile.GetUnlockedWeaponIds().Contains(Search.RewardId) && IsLoadoutUnchanged(Profile),
                    TEXT("Pressing E at the old pickup creates no weapon find and retains the owned weapon")))
                {
                    Advance(ShouldProbeTrainingCache(Search) ? EStep::OpenTrainingCache : EStep::OpenCache);
                }
                break;
            }
            if (!Check(Route->GetPendingWeaponId() == Search.RewardId && !Profile.GetUnlockedWeaponIds().Contains(Search.RewardId),
                TEXT("E picks up the weapon and the profile stays locked until extraction")))
            {
                return;
            }
            if (!Check(IsLoadoutUnchanged(Profile), TEXT("Pickup does not change the confirmed weapon slots")))
            {
                return;
            }
            if (bVerifyFeed && SearchIndex == 0 && !CheckWeaponFeed(Player, *Encounter))
            {
                return;
            }
            if (ShouldProbeTrainingCache(Search))
            {
                Advance(EStep::OpenTrainingCache);
                break;
            }
            if (ShouldProbeCache(Search))
            {
                Advance(EStep::OpenCache);
                break;
            }
            FinishPickup(Hero, Search);
            break;
        case EStep::VerifyLootBacktrack:
            if (MoveTo(World, Hero, Route->EarlyExtraction->GetActorLocation(), 85.0)
                && (!bVerifyCombatLoot || CheckSupplyVaultLoot(*Encounter, TEXT("The run retains two shards after backtracking through storage"))))
            {
                Advance(ShouldProbeCache(Search) ? EStep::RevisitCache : EStep::WalkToExit);
            }
            break;
        case EStep::WalkToExit:
        {
            auto* Point = Search.Scenario == EScenario::Final ? Route->FinalExtraction.Get() : Route->EarlyExtraction.Get();
            if (MoveTo(World, Hero, Point->GetActorLocation(), 42.0) && Point->IsPawnInReach(Hero))
            {
                if (Search.bReplayForResources)
                {
                    ReplayRunId = Encounter->GetCampRunId();
                    ReplayMaterials = Encounter->GetExpeditionLoot().GetBagState().MaterialCounts;
                }
#if WITH_DEV_AUTOMATION_TESTS
                if (SaveRetryStep == ESaveRetryStep::ArmWriteFailure)
                {
                    Profile.SetTestWriteFailure(true);
                    PriorExitStatus = Route->GetInteractionView(Hero).Status;
                    SaveRetryStep = ESaveRetryStep::VerifyWriteFailure;
                }
#endif
                if (SendViewportKey(Player, EKeys::E, IE_Pressed))
                {
                    Advance(EStep::ExitPressed);
                }
            }
            break;
        }
        case EStep::ExitPressed:
            SendViewportKey(Player, EKeys::E, IE_Released);
            Advance(EStep::Outcome);
            break;
        case EStep::Outcome:
#if WITH_DEV_AUTOMATION_TESTS
            if (SaveRetryStep == ESaveRetryStep::VerifyWriteFailure)
            {
                if (!PriorExitStatus.EqualTo(Route->GetInteractionView(Hero).Status)
                    || Encounter->GetRunState() != EGirlSaviorRunState::Active)
                {
                    if (Check(Encounter->GetRunState() == EGirlSaviorRunState::Active && !World.IsPaused()
                        && Route->GetPendingWeaponId() == Search.RewardId
                        && !Profile.GetUnlockedWeaponIds().Contains(Search.RewardId) && IsLoadoutUnchanged(Profile),
                        TEXT("A verified failed write leaves active gameplay, the carried item and ownership unchanged")))
                    {
                        Profile.SetTestWriteFailure(false);
                        Profile.SetTestReadbackUnavailable(true);
                        SaveRetryStep = ESaveRetryStep::VerifyPendingWrite;
                        Advance(EStep::WalkToExit);
                    }
                }
                break;
            }
            if (SaveRetryStep == ESaveRetryStep::VerifyPendingWrite)
            {
                break;
            }
#endif
            break;
        default:
            break;
        }
    }

#if WITH_DEV_AUTOMATION_TESTS
    bool TickPendingExtractionSave(float)
    {
        if (SaveRetryStep != ESaveRetryStep::VerifyPendingWrite || Step != EStep::Outcome)
        {
            return true;
        }
        // The normal world probe stops ticking while the outcome panel owns the pause.

        auto* GameInstance = Instance.Get();
        auto* World = GameInstance ? GameInstance->GetWorld() : nullptr;
        auto* Player = World ? Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController()) : nullptr;
        auto* HUD = Player ? Cast<AGirlSaviorCombatHUD>(Player->GetHUD()) : nullptr;
        auto* OutcomeWidget = HUD ? HUD->GetOutcomeWidget() : nullptr;
        if (!World || !OutcomeWidget || !OutcomeWidget->IsOutcomePanelVisible())
        {
            if (FPlatformTime::Seconds() <= Deadline)
            {
                return true;
            }
            SaveRetryTicker.Reset();
            return Check(false, TEXT("The extraction write retry panel appears"));
        }

        SaveRetryTicker.Reset();
        TActorIterator<AGirlSaviorCombatEncounter> EncounterIt(World);
        auto* Encounter = EncounterIt ? *EncounterIt : nullptr;
        auto* Route = Encounter ? Encounter->GetBoundExpeditionRoute() : nullptr;
        auto* Profile = GameInstance->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
        const FName RewardId = Searches[SearchIndex].RewardId;
        if (!Check(Encounter && Route && Profile && World->IsPaused()
            && Encounter->GetRunState() == EGirlSaviorRunState::ExtractionSavePending
            && !Player->CanUseGameplayInput() && !Encounter->CanReturnToCamp()
            && Route->GetPendingWeaponId() == RewardId && !Profile->GetUnlockedWeaponIds().Contains(RewardId)
            && IsLoadoutUnchanged(*Profile), TEXT("Unknown extraction write pauses combat and keeps the carried item private")))
        {
            return false;
        }

        Profile->SetTestReadbackUnavailable(false);
        if (!Click(OutcomeWidget->GetRetryButton(), TEXT("Verify the pending save through the extraction overlay")))
        {
            return false;
        }
        SaveRetryStep = ESaveRetryStep::Completed;
        Check(!World->IsPaused() && Encounter->GetRunState() == EGirlSaviorRunState::Succeeded
            && Route->GetPendingWeaponId().IsNone() && Profile->GetUnlockedWeaponIds().Contains(RewardId)
            && IsLoadoutUnchanged(*Profile), TEXT("Verified extraction resumes the result flow and publishes the carried weapon once"));
        return false;
    }
#endif

    bool CheckRouteLaunch(const UWorld& World, const AGirlSaviorCombatEncounter& Encounter,
        const AGirlSaviorExpeditionRoute& Route, const FSearch& Search)
    {
        const auto RunId = Encounter.GetCampRunId();
        const FString MapPackage = UWorld::RemovePIEPrefix(World.GetPackage()->GetName());
        if (!Check(Encounter.IsCampOrigin() && RunId.IsValid() && Route.MissionId == Search.MissionId
            && MapPackage == Search.MapPackage, TEXT("The Table opens the expected weapon map and binds its run token")))
        {
            return false;
        }
        RequiredCombatRoomId = Search.MissionId == ShotgunMission ? FName(TEXT("Supply.Storage")) : NAME_None;
        if (!bVerifyGeneratedSearches)
        {
            return Check(Encounter.Rooms.Num() == 3, TEXT("The original test route binds three rooms"));
        }
        const auto* Session = Instance->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
        const auto* Launch = Session ? Session->GetAdmittedLaunch(World, RunId) : nullptr;
        const auto* Record = Launch ? Launch->AssemblyRecord.Get() : nullptr;
        if (!Check(Launch && Launch->bReplayForResources == Search.bReplayForResources
            && Launch->MissionSpec.RewardWeaponId == Search.RewardId
            && (Search.bGenerated ? (Record && Launch->IsGeneratedLayout() && Record->RunId == RunId
                && Record->Layout.Rooms.Num() == Encounter.Rooms.Num() && Encounter.Rooms.Num() > 3)
                : (!Record && Encounter.Rooms.Num() == 3)),
            TEXT("Both weapon-location modes use the admitted layout")))
        {
            return false;
        }
        UE_LOG(LogWeaponExpeditionPlaythrough, Display,
            TEXT("Step30 route mission=%s map=%s run=%s generated=%d replay=%d seed=%d shape=%s rooms=%d"),
            *Search.MissionId.ToString(), *MapPackage, *RunId.ToString(), Search.bGenerated, Search.bReplayForResources,
            Record ? Record->Layout.Request.Seed : 0, Record ? *Record->Layout.ShapeId.ToString() : TEXT("none"),
            Encounter.Rooms.Num());

        const auto FindPlanRoom = [Record](FName RoleId) -> FName
        {
            const auto* Room = Record ? Record->Layout.Rooms.FindByPredicate([RoleId](const auto& Entry)
                { return Entry.RoleId == RoleId; }) : nullptr;
            return Room ? Room->SlotId : NAME_None;
        };
        if (Search.bGenerated)
        {
            RequiredCombatRoomId = FindPlanRoom(TEXT("RequiredEncounter"));
        }
        const bool bShotgun = Search.MissionId == ShotgunMission;
        const FName FixedCacheRoom = bShotgun ? FName(TEXT("Supply.Cache")) : FName(TEXT("Guard.Armory"));
        const auto* FinalCache = FindRouteCache(Route, GetFinalCacheId(Search));
        const auto* TrainingCache = FindRouteCache(Route, TrainingCacheId);
        const FName PassageSourceId = bShotgun ? FName(TEXT("SupplyVault.Generated.Passage2"))
            : FName(TEXT("AbandonedGuardroom.Generated.Passage2"));
        const auto* Supply = Record && Record->RuntimePlan
            ? Record->RuntimePlan->RoomBindings.FindByPredicate([PassageSourceId](const auto& Binding)
                { return Binding.SourceId == PassageSourceId; }) : nullptr;
        const auto* SupplyCache = Supply ? FindRouteCache(Route, FName(*(PassageSourceId.ToString() + TEXT(".SupplyCache")))) : nullptr;
        return Check(Route.GetRequiredEnemyCount() == 3 && (!Search.bGenerated || !RequiredCombatRoomId.IsNone())
            && Route.LootCaches.Num() == (bShotgun ? 2 : 1) + int32(SupplyCache != nullptr)
            && (!Supply || (SupplyCache && !SupplyCache->bRequiresObjective && SupplyCache->RequiredRoomId == Supply->RoomId))
            && FinalCache && FinalCache->RequiredRoomId == (Search.bGenerated ? FindPlanRoom(TEXT("FinalExit")) : FixedCacheRoom)
            && (bShotgun ? (TrainingCache && TrainingCache->RequiredRoomId ==
                (Search.bGenerated ? FindPlanRoom(TEXT("WeaponFind")) : FixedCacheRoom)) : !TrainingCache),
            TEXT("The clear group and cache bindings match this map and card"));
    }

    void ClearRequiredEnemies(UWorld& World, AGirlSaviorPlayerController& Player, AGirlSaviorCharacter& Hero,
        AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route)
    {
        const FSearch& Search = Searches[SearchIndex];
        if (bVerifyFeed && !bSawCombatFeed && SearchIndex == 0)
        {
            const auto& Loot = Encounter.GetExpeditionLoot();
            if (Loot.GetBagState().MaterialCounts.FindRef(Loot.GetOrdinaryMaterialId()) > 0)
            {
                bSawCombatFeed = CheckMaterialFeed(Player, Loot, Loot.GetOrdinaryMaterialId(), 1,
                    TEXT("A real credited kill immediately shows its catalog icon and +1 while the bag is held"));
                if (!bSawCombatFeed)
                {
                    return;
                }
                CaptureBag(TEXT("FeedCombat.png"));
            }
        }
        AGirlSaviorEnemyCharacter* Target = nullptr;
        AGirlSaviorEnemyCharacter* NearbyOptionalEnemy = nullptr;
        const FVector HeroLocation = Hero.GetActorLocation();
        for (auto* Enemy : Encounter.GetLivingEnemies())
        {
            if (Route.IsRequiredEnemy(*Enemy))
            {
                if (!Target || Hero.GetSquaredDistanceTo(Enemy) < Hero.GetSquaredDistanceTo(Target))
                {
                    Target = Enemy;
                }
            }
            else if (Hero.GetSquaredDistanceTo(Enemy) < FMath::Square(385.0))
            {
                NearbyOptionalEnemy = Enemy;
            }
        }
        if (!Target)
        {
            SetMovementKeys(Hero, FVector::ZeroVector);
            SendViewportKey(Player, EKeys::LeftMouseButton, IE_Released);
            bFireHeld = false;
            const auto& Loot = Encounter.GetExpeditionLoot();
            if (Check(Hero.GetFireComponent()->GetNextShotGameTime() > 0.0,
                TEXT("Required enemies and the gate were cleared by actual weapon shots"))
                && Check(Loot.GetBagState().MaterialCounts.FindRef(Loot.GetOrdinaryMaterialId()) > 0,
                    TEXT("Credited combat kills award ordinary material on the active route"))
                && (!bVerifyCombatLoot || Search.MissionId != ShotgunMission
                    || CheckSupplyVaultLoot(Encounter, TEXT("Three required Supply Vault kills award two shards"))))
            {
                if (bVerifyBag && SearchIndex == 0)
                {
                    const auto* HUD = Cast<AGirlSaviorCombatHUD>(Player.GetHUD());
                    const auto* Bag = HUD ? HUD->GetExpeditionBagWidget() : nullptr;
                    if (!Check(Bag && Bag->IsBagPanelVisible() && Bag->GetDisplayedBagView().OrdinaryMaterial.Count == 2,
                        TEXT("Walking, aiming and fighting with Tab held refreshes the open bag and counter")))
                    {
                        return;
                    }
                }
                Advance(bTrial ? EStep::OpenCache
                    : (!Search.bReplayForResources && ShouldProbeTrainingCache(Search) ? EStep::CheckLockedTrainingCache
                        : (ShouldProbeCache(Search) && !Search.bReplayForResources ? EStep::CheckLockedCache : EStep::Pickup)));
            }
            return;
        }
        if (NearbyOptionalEnemy && Searches[SearchIndex].Scenario != EScenario::DefeatWithWeapon)
        {
            Target = NearbyOptionalEnemy;
        }
        else if (!Search.bGenerated && CombatPassageWaypoint < 2)
        {
            const FVector DirectionToHall = (Encounter.Rooms[1]->GetActorLocation()
                - Route.GetEntryRoom()->GetActorLocation()).GetSafeNormal2D();
            const double OffsetCm = CombatPassageWaypoint == 0 ? -180.0 : 220.0;
            const FVector Waypoint = Route.EarlyExtraction->GetActorLocation() + DirectionToHall * OffsetCm;
            if (MoveTo(World, Hero, Waypoint, 65.0))
            {
                ++CombatPassageWaypoint;
            }
            return;
        }
        const FVector TargetLocation = Target->GetActorLocation();
        FCollisionQueryParams SightQuery(SCENE_QUERY_STAT(ExpeditionProbeEnemySight), false, &Hero);
        SightQuery.AddIgnoredActor(Target);
        const bool bHasSight = !World.LineTraceTestByChannel(HeroLocation, TargetLocation, ECC_Visibility, SightQuery);
        const double DistanceSquared = FVector::DistSquared2D(HeroLocation, TargetLocation);
        const bool bUsingShotgun = Hero.GetFireComponent()->GetWeaponSlotId(Hero.GetFireComponent()->GetActiveWeaponSlot()) == ShotgunId;
        const double FiringRange = bUsingShotgun ? 480.0 : 820.0;
        if (!bHasSight || DistanceSquared > FMath::Square(FiringRange))
        {
            MoveTo(World, Hero, TargetLocation, 110.0);
        }
        else if (DistanceSquared < FMath::Square(235.0))
        {
            SetMovementKeys(Hero, (HeroLocation - TargetLocation).GetSafeNormal2D());
        }
        else
        {
            SetMovementKeys(Hero, FVector::ZeroVector);
        }
        FVector2D Screen = FVector2D::ZeroVector;
        int32 ViewportWidth = 0;
        int32 ViewportHeight = 0;
        Player.GetViewportSize(ViewportWidth, ViewportHeight);
        const bool bAimInsideViewport = bHasSight && Player.ProjectWorldLocationToScreen(TargetLocation, Screen)
            && Screen.X >= 0.0 && Screen.X < ViewportWidth && Screen.Y >= 0.0 && Screen.Y < ViewportHeight;
        if (bAimInsideViewport)
        {
            Player.SetMouseLocation(FMath::RoundToInt(Screen.X), FMath::RoundToInt(Screen.Y));
        }
        const double Now = World.GetTimeSeconds();
        if (bFireHeld && (!bAimInsideViewport || Now >= NextFireInputAt))
        {
            SendViewportKey(Player, EKeys::LeftMouseButton, IE_Released);
            bFireHeld = false;
        }
        else if (!bFireHeld && bAimInsideViewport && Now >= Hero.GetFireComponent()->GetNextShotGameTime())
        {
            bFireHeld = SendViewportKey(Player, EKeys::LeftMouseButton, IE_Pressed);
            NextFireInputAt = Now + 0.30;
        }
    }

    bool ShouldProbeCache(const FSearch& Search) const
    {
        return Search.Scenario == EScenario::Final || (bTrial && Search.Scenario == EScenario::EarlyWithWeapon)
            || (bVerifyCaches && Search.Scenario == EScenario::DefeatWithWeapon);
    }

    bool ShouldProbeTrainingCache(const FSearch& Search) const
    {
        return bVerifyTrainingCache && Search.MissionId == ShotgunMission && Search.Scenario == EScenario::Final;
    }

    FName GetFinalCacheId(const FSearch& Search) const
    {
        return bTrial ? FName(TEXT("SettlementTrial.FinalCache"))
            : (Search.MissionId == ShotgunMission ? FName(TEXT("SupplyVault.FinalCache")) : FName(TEXT("AbandonedGuardroom.FinalCache")));
    }

    static AGirlSaviorLootCache* FindRouteCache(const AGirlSaviorExpeditionRoute& Route, FName CacheId)
    {
        const auto* Cache = Route.LootCaches.FindByPredicate([CacheId](const TObjectPtr<AGirlSaviorLootCache>& Entry)
        {
            return IsValid(Entry) && Entry->CacheId == CacheId;
        });
        return Cache ? Cache->Get() : nullptr;
    }

    void TickTrainingCache(UWorld& World, AGirlSaviorPlayerController& Player, AGirlSaviorCharacter& Hero,
        const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorExpeditionRoute& Route, const FSearch& Search)
    {
        const auto* Cache = FindRouteCache(Route, TrainingCacheId);
        if (!Cache || !Cache->bRequiresObjective || (!bVerifyGeneratedSearches && Cache->RequiredRoomId != TEXT("Supply.Cache")))
        {
            Check(false, TEXT("The mapped route must bind the objective-gated training cache"));
            return;
        }
        const auto& Loot = Encounter.GetExpeditionLoot();
        const int32 Stones = Loot.GetBagState().MaterialCounts.FindRef(PracticeStoneId);
        switch (Step)
        {
        case EStep::CheckLockedTrainingCache:
        case EStep::OpenTrainingCache:
        {
            const FVector Approach = Cache->InteractionVolume->GetComponentLocation();
            if (MoveTo(World, Hero, Approach, 20.0) && Cache->IsPawnInReach(Hero)
                && SendViewportKey(Player, EKeys::E, IE_Pressed))
            {
                Advance(Step == EStep::CheckLockedTrainingCache ? EStep::LockedTrainingCachePressed : EStep::TrainingCachePressed);
            }
            break;
        }
        case EStep::LockedTrainingCachePressed:
            SendViewportKey(Player, EKeys::E, IE_Released);
            if (Check(Stones == 0 && !Loot.IsCacheOpened(TrainingCacheId), TEXT("The training cache gives nothing before weapon pickup")))
            {
                Advance(ShouldProbeCache(Search) ? EStep::CheckLockedCache : EStep::Pickup);
            }
            break;
        case EStep::TrainingCachePressed:
            SendViewportKey(Player, EKeys::E, IE_Released);
            if (Check(Stones == 3 && Loot.IsCacheOpened(TrainingCacheId),
                TEXT("Mapped E opens the training cache for exactly three stones")))
            {
                Advance(EStep::RetryTrainingCache);
            }
            break;
        case EStep::RetryTrainingCache:
            if (SendViewportKey(Player, EKeys::E, IE_Pressed))
            {
                Advance(EStep::TrainingCacheRepeated);
            }
            break;
        case EStep::TrainingCacheRepeated:
            SendViewportKey(Player, EKeys::E, IE_Released);
            if (Check(Stones == 3 && Loot.IsCacheOpened(TrainingCacheId), TEXT("Repeated E cannot grant a second training cache award")))
            {
                if (ShouldProbeCache(Search))
                {
                    Advance(EStep::OpenCache);
                }
                else
                {
                    FinishPickup(Hero, Search);
                }
            }
            break;
        default:
            checkNoEntry();
        }
    }

    void FinishPickup(AGirlSaviorCharacter& Hero, const FSearch& Search)
    {
        if (Search.Scenario == EScenario::DefeatWithWeapon)
        {
            FGirlSaviorDamageSpec Lethal;
            Lethal.Physical = 10000.f;
            Lethal.Delivery = EGirlSaviorDamageDelivery::Area;
            Lethal.SourceFaction = EGirlSaviorFaction::Enemy;
            Hero.GetDamageReceiver()->ResolveDamage(Lethal);
            Advance(EStep::Outcome);
            return;
        }
        const bool bBacktrack = Search.MissionId == ShotgunMission && !Search.bReplayForResources
            && (bVerifyCaches || bVerifyCombatLoot);
        Advance(bBacktrack ? EStep::VerifyLootBacktrack : EStep::WalkToExit);
    }

    bool HasExpectedCacheAndFind(const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorLootCache& Cache,
        const FSearch& Search) const
    {
        const auto& Loot = Encounter.GetExpeditionLoot();
        const auto& Bag = Loot.GetBagState();
        return Loot.IsCacheOpened(Cache.CacheId) && Bag.MaterialCounts.FindRef(ExpectedCacheMaterialId) == 1
            && ((Search.bReplayForResources || bTrial) ? Bag.IndividualFinds.IsEmpty()
                : Bag.IndividualFinds.Num() == 1 && Bag.IndividualFinds[0].DefinitionId == Search.RewardId
                    && Bag.IndividualFinds[0].FindInstanceId.IsValid());
    }

    void CaptureCachePose(const TCHAR* FileName) const
    {
        if (!LootCaptureDir.IsEmpty())
        {
            FScreenshotRequest::RequestScreenshot(LootCaptureDir / FileName, true, false, false, FIntRect(), true);
        }
    }

    void TickCacheProbe(UWorld& World, AGirlSaviorPlayerController& Player, AGirlSaviorCharacter& Hero,
        const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorExpeditionRoute& Route, const FSearch& Search)
    {
        auto* Cache = FindRouteCache(Route, GetFinalCacheId(Search));
        if (!IsValid(Cache))
        {
            Check(false, TEXT("The route binds its identified final cache"));
            return;
        }
        const auto* Hinge = FindObjectFast<USceneComponent>(Cache, TEXT("LidHinge"));
        const FQuat OpenRotation = FRotator(105.0, 0.0, 0.0).Quaternion();
        const bool bOpenedPose = Hinge && Hinge->GetRelativeRotation().Quaternion().Equals(OpenRotation, 0.001);
        const auto MoveToCache = [&]()
        {
            const FVector Approach = Cache->InteractionVolume->GetComponentLocation()
                + Cache->GetActorForwardVector() * 20.0 - Cache->GetActorRightVector() * 38.0;
            return MoveTo(World, Hero, Approach, 20.0) && Cache->IsPawnInReach(Hero);
        };
        switch (Step)
        {
        case EStep::CheckLockedCache:
            if (MoveToCache() && Check(Hinge && Hinge->GetRelativeRotation().IsNearlyZero()
                && Route.GetInteractionView(Hero).Prompt.IsEmpty() && !Route.GetInteractionView(Hero).Status.IsEmpty(),
                TEXT("Before pickup the chest is closed and explains its gate"))
                && SendViewportKey(Player, EKeys::E, IE_Pressed))
            {
                CaptureCachePose(Search.MissionId == ShotgunMission ? TEXT("CacheClosed.png") : TEXT("RifleCacheClosed.png"));
                Advance(EStep::LockedCachePressed);
            }
            break;
        case EStep::LockedCachePressed:
            SendViewportKey(Player, EKeys::E, IE_Released);
            if (Check(!Encounter.GetExpeditionLoot().IsCacheOpened(Cache->CacheId)
                && !Encounter.GetExpeditionLoot().GetBagState().MaterialCounts.Contains(ExpectedCacheMaterialId),
                TEXT("Use on the locked chest does not grant the reward")))
            {
                Advance(EStep::Pickup);
            }
            break;
        case EStep::OpenCache:
            if (MoveToCache() && Check(!Route.GetInteractionView(Hero).Prompt.IsEmpty(),
                (Search.bReplayForResources || bTrial) ? TEXT("Clearing required combat unlocks the objective-gated chest")
                    : TEXT("Weapon pickup unlocks the chest prompt"))
                && SendViewportKey(Player, EKeys::E, IE_Pressed))
            {
                Advance(EStep::CachePressed);
            }
            break;
        case EStep::CachePressed:
            SendViewportKey(Player, EKeys::E, IE_Released);
            if (Check(HasExpectedCacheAndFind(Encounter, *Cache, Search)
                && Route.GetPendingWeaponId() == (Search.bReplayForResources ? NAME_None : Search.RewardId),
                (Search.bReplayForResources || bTrial) ? TEXT("The chest grants the preselected material without a weapon find")
                    : TEXT("One press grants the preselected material and retains the separate weapon find")))
            {
                if (bVerifyFeed && SearchIndex == 0 && !CheckMaterialFeed(Player, Encounter.GetExpeditionLoot(), ExpectedCacheMaterialId, 1,
                    TEXT("The real cache receipt adds its preselected material and +1 while the bag is held")))
                {
                    return;
                }
                CacheLidReadyAt = World.GetTimeSeconds() + 0.3;
                Advance(EStep::RetryCache);
            }
            break;
        case EStep::RetryCache:
            if (World.GetTimeSeconds() >= CacheLidReadyAt
                && Check(bOpenedPose && Route.GetInteractionView(Hero).Prompt.IsEmpty(), TEXT("The lid opens to 105 degrees and the prompt disappears"))
                && SendViewportKey(Player, EKeys::E, IE_Pressed))
            {
                CaptureCachePose(Search.MissionId == ShotgunMission ? TEXT("CacheOpened.png") : TEXT("RifleCacheOpened.png"));
                if (bVerifyFeed && SearchIndex == 0)
                {
                    CaptureBag(TEXT("FeedCache.png"));
                }
                Advance(EStep::CacheRepeated);
            }
            break;
        case EStep::CacheRepeated:
            SendViewportKey(Player, EKeys::E, IE_Released);
            if (Check(HasExpectedCacheAndFind(Encounter, *Cache, Search) && bOpenedPose,
                TEXT("A repeated press leaves the lid and the bag unchanged")))
            {
                if (Search.Scenario != EScenario::Final || SearchIndex != 0 || !(bVerifyCaches || bVerifyBag))
                {
                    FinishPickup(Hero, Search);
                    break;
                }
                FVector2D Screen;
                if (Check(Player.ProjectWorldLocationToScreen(Cache->GetActorLocation() + FVector(0, 0, 34), Screen),
                    TEXT("The draft chest is inside the combat camera frame")))
                {
                    Player.SetMouseLocation(FMath::RoundToInt(Screen.X), FMath::RoundToInt(Screen.Y));
                    CacheShotDeadlineBefore = Hero.GetFireComponent()->GetNextShotGameTime();
                    if (SendViewportKey(Player, EKeys::LeftMouseButton, IE_Pressed))
                    {
                        Advance(EStep::CacheFirePressed);
                    }
                }
            }
            break;
        case EStep::CacheFirePressed:
            if (Hero.GetFireComponent()->GetNextShotGameTime() > CacheShotDeadlineBefore)
            {
                SendViewportKey(Player, EKeys::LeftMouseButton, IE_Released);
                Check(true, TEXT("The hero can fire beside the opened chest"));
                if (bVerifyFeed && !Check(FindLootFeed(Player) && FindLootFeed(Player)->IsVisible() && Player.IsExpeditionBagHeld(),
                    TEXT("Firing and aiming stay available with the open bag and a live cache feed row")))
                {
                    return;
                }
                CacheDashStart = Hero.GetActorLocation();
                auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Hero.GetCharacterMovement());
                if (Check(Movement->TryStartDash(-Cache->GetActorForwardVector()), TEXT("The hero starts a dash through the chest footprint")))
                {
                    Advance(EStep::CacheDashing);
                }
            }
            break;
        case EStep::CacheDashing:
            if (!CastChecked<UGirlSaviorCharacterMovementComponent>(Hero.GetCharacterMovement())->IsDashing()
                && Check(FVector::DotProduct(Hero.GetActorLocation() - CacheDashStart, -Cache->GetActorForwardVector()) > 135.0
                    && HasExpectedCacheAndFind(Encounter, *Cache, Search), TEXT("The chest leaves the dash path and loot state clear")))
            {
                if (bVerifyBag)
                {
                    PrepareBagLayoutProbe(Player, Encounter);
                }
                else
                {
                    FinishPickup(Hero, Search);
                }
            }
            break;
        case EStep::RevisitCache:
            if (MoveToCache() && Check(HasExpectedCacheAndFind(Encounter, *Cache, Search) && bOpenedPose,
                TEXT("Revisiting the room retains the open pose and the original loot")))
            {
                Advance(EStep::WalkToExit);
            }
            break;
        default:
            break;
        }
    }

    bool CheckSupplyVaultLoot(const AGirlSaviorCombatEncounter& Encounter, const TCHAR* Label)
    {
        const FGirlSaviorRunLootSnapshot Loot = Encounter.GetExpeditionLoot().CaptureRunLoot();
        const FGirlSaviorRoomLootState Storage = Loot.CombatByRoom.FindRef(RequiredCombatRoomId);
        return Check(Loot.RunId == Encounter.GetCampRunId() && Storage.CreditedOrdinaryKills == 3
            && Storage.OrdinaryUnitsAwarded == 2 && Loot.Bag.MaterialCounts.FindRef(TEXT("TwilightAlloyShard")) == 2, Label);
    }

    void CaptureBag(const TCHAR* FileName) const
    {
        if (!BagCaptureDir.IsEmpty())
        {
            FScreenshotRequest::RequestScreenshot(BagCaptureDir / FileName, true, false, false, FIntRect(), true);
        }
    }

    bool SetTemporaryBagBinding(AGirlSaviorPlayerController& Player, bool bUseOverride)
    {
        auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player.GetLocalPlayer());
        auto* Context = LoadObject<UInputMappingContext>(nullptr,
            TEXT("/Game/Input/IMC_ExpeditionInteraction.IMC_ExpeditionInteraction"));
        const auto* Action = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_ShowExpeditionBag.IA_ShowExpeditionBag"));
        if (!Subsystem || !Context || !Action)
        {
            return false;
        }
        FModifyContextOptions Options;
        Options.bForceImmediately = true;
        Options.bIgnoreAllPressedKeysUntilRelease = true;
        if (bUseOverride)
        {
            BagOverrideContext.Reset(DuplicateObject<UInputMappingContext>(Context, GetTransientPackage()));
            BagOverrideContext->UnmapKey(Action, EKeys::Tab);
            BagOverrideContext->MapKey(Action, EKeys::B);
            Subsystem->RemoveMappingContext(Context, Options);
            Subsystem->AddMappingContext(BagOverrideContext.Get(), 1, Options);
        }
        else
        {
            Subsystem->RemoveMappingContext(BagOverrideContext.Get(), Options);
            Subsystem->AddMappingContext(Context, 1, Options);
            BagOverrideContext.Reset();
        }
        return true;
    }

    void TickBagInputProbe(UWorld& World, AGirlSaviorPlayerController& Player, AGirlSaviorCharacter& Hero)
    {
        const auto* HUD = Cast<AGirlSaviorCombatHUD>(Player.GetHUD());
        const auto* Bag = HUD ? HUD->GetExpeditionBagWidget() : nullptr;
        if (!CheckBagWidget(Bag))
        {
            return;
        }
        switch (BagInputStep)
        {
        case EBagInputStep::InitialPress:
            if (Check(Bag->GetVisibility() == ESlateVisibility::HitTestInvisible && !Bag->IsBagPanelVisible()
                && Bag->GetBagKeyText().EqualTo(EKeys::Tab.GetDisplayName()), TEXT("The compact strip starts visible with Tab and the panel closed"))
                && SendViewportKey(Player, EKeys::Tab, IE_Pressed))
            {
                BagInputStep = EBagInputStep::InitialOpen;
            }
            break;
        case EBagInputStep::InitialOpen:
            if (Check(Player.IsExpeditionBagHeld() && Bag->IsBagPanelVisible() && Bag->GetDisplayedBagView().Rows.IsEmpty(),
                TEXT("Holding Tab opens the empty bag")))
            {
                CaptureBag(TEXT("BagEmpty.png"));
                BagInputStep = EBagInputStep::PauseOpenBag;
            }
            break;
        case EBagInputStep::PauseOpenBag:
            {
                const bool bPaused = Player.SetPause(true);
                const bool bClosed = !Player.IsExpeditionBagHeld() && !Bag->IsBagPanelVisible();
                const bool bResumed = Player.SetPause(false);
                if (Check(bPaused && bClosed && bResumed, TEXT("Pause closes the bag immediately")))
                {
                    BagInputStep = EBagInputStep::AfterPause;
                }
            }
            break;
        case EBagInputStep::AfterPause:
            if (Check(!Bag->IsBagPanelVisible(), TEXT("Unpausing while Tab remains held does not reopen the bag")))
            {
                SendViewportKey(Player, EKeys::Tab, IE_Released);
                BagInputStep = EBagInputStep::FocusPress;
            }
            break;
        case EBagInputStep::FocusPress:
            if (SendViewportKey(Player, EKeys::Tab, IE_Pressed))
            {
                BagInputStep = EBagInputStep::FocusOpen;
            }
            break;
        case EBagInputStep::FocusOpen:
            if (Check(Bag->IsBagPanelVisible(), TEXT("A fresh Tab press after pause opens the bag")))
            {
                FSlateApplication::Get().ClearKeyboardFocus(EFocusCause::SetDirectly);
                BagInputStep = EBagInputStep::FocusLost;
            }
            break;
        case EBagInputStep::FocusLost:
            if (Check(!Player.CanUseGameplayInput() && !Bag->IsBagPanelVisible(), TEXT("Losing viewport focus closes the held bag")))
            {
                FocusGameViewport(Player);
                BagInputStep = EBagInputStep::FocusRestored;
            }
            break;
        case EBagInputStep::FocusRestored:
            if (Check(!Bag->IsBagPanelVisible(), TEXT("Returning focus with Tab still held keeps the bag closed")))
            {
                SendViewportKey(Player, EKeys::Tab, IE_Released);
                if (Check(SetTemporaryBagBinding(Player, true), TEXT("Swap Tab for B in the isolated input fixture")))
                {
                    BagInputStep = EBagInputStep::RemapReady;
                }
            }
            break;
        case EBagInputStep::RemapReady:
            if (Bag->GetBagKeyText().EqualTo(EKeys::B.GetDisplayName()) && SendViewportKey(Player, EKeys::Tab, IE_Pressed))
            {
                BagInputStep = EBagInputStep::OldKeyPressed;
            }
            break;
        case EBagInputStep::OldKeyPressed:
            if (Check(!Bag->IsBagPanelVisible(), TEXT("The old key leaves the bag closed after remapping")))
            {
                SendViewportKey(Player, EKeys::Tab, IE_Released);
                if (SendViewportKey(Player, EKeys::B, IE_Pressed))
                {
                    BagInputStep = EBagInputStep::RemappedOpen;
                }
            }
            break;
        case EBagInputStep::RemappedOpen:
            if (Check(Bag->IsBagPanelVisible() && Bag->GetBagKeyText().EqualTo(EKeys::B.GetDisplayName()),
                TEXT("The remapped key both opens the bag and appears in the HUD")))
            {
                CaptureBag(TEXT("BagRemapped.png"));
                BagInputStep = EBagInputStep::ReleaseRemappedBag;
            }
            break;
        case EBagInputStep::ReleaseRemappedBag:
            SendViewportKey(Player, EKeys::B, IE_Released);
            BagInputStep = EBagInputStep::RemappedReleased;
            break;
        case EBagInputStep::RemappedReleased:
            if (Check(!Bag->IsBagPanelVisible() && SetTemporaryBagBinding(Player, false),
                TEXT("Releasing the remapped key closes the bag")))
            {
                BagInputStep = EBagInputStep::DefaultRestored;
            }
            break;
        case EBagInputStep::DefaultRestored:
            if (Bag->GetBagKeyText().EqualTo(EKeys::Tab.GetDisplayName()) && SendViewportKey(Player, EKeys::Tab, IE_Pressed))
            {
                BagInputStep = EBagInputStep::ClickThrough;
            }
            break;
        case EBagInputStep::ClickThrough:
            if (Bag->IsBagPanelVisible() && Bag->GetCachedGeometry().GetLocalSize().Y > 40.0)
            {
                const auto& Geometry = Bag->GetCachedGeometry();
                FVector2D Screen;
                FVector2D ViewportPosition;
                USlateBlueprintLibrary::LocalToViewport(&World, Geometry, FVector2D(Geometry.GetLocalSize().X * 0.6, 14),
                    Screen, ViewportPosition);
                Player.SetMouseLocation(FMath::RoundToInt(Screen.X), FMath::RoundToInt(Screen.Y));
                BagShotDeadlineBefore = Hero.GetFireComponent()->GetNextShotGameTime();
                if (SendViewportKey(Player, EKeys::LeftMouseButton, IE_Pressed))
                {
                    BagInputStep = EBagInputStep::WaitForShot;
                }
            }
            break;
        case EBagInputStep::WaitForShot:
            if (Hero.GetFireComponent()->GetNextShotGameTime() > BagShotDeadlineBefore)
            {
                SendViewportKey(Player, EKeys::LeftMouseButton, IE_Released);
                if (Check(Bag->IsBagPanelVisible(), TEXT("A click over the held bag fires without taking game focus")))
                {
                    Advance(EStep::ClearRoom);
                }
            }
            break;
        }
    }

    bool CheckBagWidget(const UGirlSaviorExpeditionBagWidget* Bag)
    {
        return Bag || Check(false, TEXT("The combat HUD owns the authored expedition bag"));
    }

    static const FGirlSaviorMaterialRow* FindFeedMaterial(const UGirlSaviorExpeditionLootComponent& Loot, FName Id)
    {
        const UDataTable* Materials = Loot.GetMaterialTable();
        return Materials ? Materials->FindRow<FGirlSaviorMaterialRow>(Id, TEXT("Expedition feed probe"), false) : nullptr;
    }

    bool CheckMaterialFeed(const AGirlSaviorPlayerController& Player, const UGirlSaviorExpeditionLootComponent& Loot,
        FName Id, int32 Quantity, const TCHAR* Label)
    {
        const auto* Feed = FindLootFeed(Player);
        const auto* Material = FindFeedMaterial(Loot, Id);
        return Check(Feed && Material && Material->Icon && Feed->GetVisibility() == ESlateVisibility::HitTestInvisible
            && Player.IsExpeditionBagHeld() && Loot.GetBagState().MaterialCounts.FindRef(Id) >= Quantity
            && Feed->GetEntries().ContainsByPredicate([&](const FGirlSaviorLootFeedEntry& Entry)
            {
                return Entry.DisplayName.EqualTo(Material->ShortName) && Entry.Icon == Material->Icon
                    && Entry.Quantity == Quantity && !Entry.bObjective;
            }), Label);
    }

    bool CheckWeaponFeed(const AGirlSaviorPlayerController& Player, const AGirlSaviorCombatEncounter& Encounter)
    {
        const auto* Feed = FindLootFeed(Player);
        const auto* Weapons = Encounter.GetExpeditionLootWeaponTable();
        const auto* Shotgun = Weapons ? Weapons->FindRow<FGirlSaviorWeaponRow>(ShotgunId, TEXT("Expedition feed probe"), false) : nullptr;
        if (!Check(Feed && Shotgun && Shotgun->Icon && Player.IsExpeditionBagHeld() && !Feed->GetEntries().IsEmpty()
            && Feed->GetEntries()[0].DisplayName.EqualTo(Shotgun->DisplayName) && Feed->GetEntries()[0].Icon == Shotgun->Icon
            && Feed->GetEntries()[0].Quantity == 1 && !Feed->GetEntries()[0].bObjective
            && Encounter.GetExpeditionLoot().GetBagState().IndividualFinds.Num() == 1,
            TEXT("The real shotgun pickup shows its authored weapon icon and +1 while the bag is held")))
        {
            return false;
        }
        CaptureBag(TEXT("FeedWeapon.png"));
        return true;
    }

    bool CheckSaturatedFeedLayout(UWorld& World, AGirlSaviorPlayerController& Player,
        const UGirlSaviorLootFeedWidget& Feed)
    {
        FVector2D TopLeft;
        FVector2D BottomRight;
        FVector2D Unused;
        const FGeometry& Geometry = Feed.GetCachedGeometry();
        USlateBlueprintLibrary::LocalToViewport(&World, Geometry, FVector2D::ZeroVector, TopLeft, Unused);
        USlateBlueprintLibrary::LocalToViewport(&World, Geometry, Geometry.GetLocalSize(), BottomRight, Unused);
        int32 Width = 0;
        int32 Height = 0;
        Player.GetViewportSize(Width, Height);
        UE_LOG(LogWeaponExpeditionPlaythrough, Display, TEXT("L4 FEED_LAYOUT viewport=%dx%d top=%s bottom=%s rows=%d"),
            Width, Height, *TopLeft.ToString(), *BottomRight.ToString(), Feed.GetEntries().Num());
        return Check(Feed.GetVisibility() == ESlateVisibility::HitTestInvisible && Player.IsExpeditionBagHeld()
            && TopLeft.X > Width * 0.6 && TopLeft.Y > 25.0 && BottomRight.X <= Width && BottomRight.Y < Height * 0.9,
            TEXT("All five feed rows fit in the right HUD column without taking aim space or gameplay focus"));
    }

    bool CheckFixtureFeedOrder(const UGirlSaviorLootFeedWidget& Feed, const UGirlSaviorExpeditionLootComponent& Loot,
        int32 ExpectedRows, const TCHAR* Label)
    {
        const auto& Entries = Feed.GetEntries();
        if (Entries.Num() != ExpectedRows)
        {
            return Check(false, Label);
        }
        for (int32 Index = 0; Index < Entries.Num(); ++Index)
        {
            const auto* Material = FindFeedMaterial(Loot, FeedFixtureMaterials[UE_ARRAY_COUNT(FeedFixtureMaterials) - 1 - Index]);
            if (!Material || !Material->Icon || !Entries[Index].DisplayName.EqualTo(Material->ShortName)
                || Entries[Index].Icon != Material->Icon || Entries[Index].Quantity != (Index == 0 ? 3 : 1)
                || !Entries[Index].bObjective
                || (Index > 0 && Entries[Index].ExpiresAtGameSeconds >= Entries[Index - 1].ExpiresAtGameSeconds))
            {
                return Check(false, Label);
            }
        }
        return Check(true, Label);
    }

    bool HaveFeedDeadlinesChanged(const UGirlSaviorLootFeedWidget& Feed) const
    {
        const auto& Entries = Feed.GetEntries();
        if (Entries.Num() != FeedEntryDeadlines.Num())
        {
            return true;
        }
        for (int32 Index = 0; Index < Entries.Num(); ++Index)
        {
            if (Entries[Index].ExpiresAtGameSeconds != FeedEntryDeadlines[Index])
            {
                return true;
            }
        }
        return false;
    }

    bool RestoreNaturalLoot(AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorExpeditionRoute& Route)
    {
        FGirlSaviorRunLootInit Init;
        Init.RunId = FeedNaturalLootSnapshot.RunId;
        Init.MissionId = FeedNaturalLootSnapshot.MissionId;
        Init.CombatLootProfile = LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
            TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon"));
        for (const AGirlSaviorCombatRoom* Room : Encounter.Rooms)
        {
            Init.RoomIds.Add(Room->RoomId);
        }
        Route.PopulateLootSources(Init);

        auto& Loot = Encounter.GetExpeditionLoot();
        Loot.ResetRun();
        FText Error;
        if (!Loot.TryRestoreRunLoot(Init, FeedNaturalLootSnapshot, Error))
        {
            UE_LOG(LogWeaponExpeditionPlaythrough, Error, TEXT("L4 restore error: %s"), *Error.ToString());
            return false;
        }
        return true;
    }

    void TickLootFeedProbe(UWorld& World, AGirlSaviorPlayerController& Player, AGirlSaviorCombatEncounter& Encounter,
        const AGirlSaviorExpeditionRoute& Route, AGirlSaviorCharacter& Hero, const FSearch& Search)
    {
        const auto* Feed = FindLootFeed(Player);
        const auto* HUD = Cast<AGirlSaviorCombatHUD>(Player.GetHUD());
        const auto* Bag = HUD ? HUD->GetExpeditionBagWidget() : nullptr;
        if (!Feed || !Bag)
        {
            Check(false, TEXT("Both authored loot panels remain mounted in the combat HUD"));
            return;
        }

        auto& Loot = Encounter.GetExpeditionLoot();
        const double Now = World.GetTimeSeconds();
        switch (FeedStep)
        {
        case EFeedStep::Arrivals:
            if (FeedArrivalIndex == 0)
            {
                FeedFirstArrivalSeconds = Now;
            }
            if (Now >= FeedFirstArrivalSeconds + 0.2 * FeedArrivalIndex)
            {
                const bool bLastArrival = FeedArrivalIndex == UE_ARRAY_COUNT(FeedFixtureMaterials) - 1;
                const TArray<FGirlSaviorMaterialAward> Awards{{FeedFixtureMaterials[FeedArrivalIndex], bLastArrival ? 3 : 1}};
                if (!Loot.TryGrantFeedFixtureMaterials(Awards))
                {
                    Check(false, TEXT("The real loot component accepts the deterministic objective award"));
                    return;
                }
                ++FeedArrivalIndex;
                if (bLastArrival && CheckFixtureFeedOrder(*Feed, Loot, 5,
                    TEXT("Six timed awards retain arrivals 6 through 2, with the combined +3 and objective marker")))
                {
                    for (const FGirlSaviorLootFeedEntry& Entry : Feed->GetEntries())
                    {
                        FeedEntryDeadlines.Add(Entry.ExpiresAtGameSeconds);
                    }
                    FeedStep = EFeedStep::Capture;
                }
            }
            break;
        case EFeedStep::Capture:
            if (CheckSaturatedFeedLayout(World, Player, *Feed))
            {
                CaptureBag(TEXT("FeedSaturated.png"));
                FeedStep = EFeedStep::CloseBag;
            }
            break;
        case EFeedStep::CloseBag:
            SendViewportKey(Player, EKeys::Tab, IE_Released);
            if (Check(!Bag->IsBagPanelVisible() && !HaveFeedDeadlinesChanged(*Feed),
                TEXT("Closing the bag leaves all five feed rows and their expiry times unchanged")))
            {
                FeedStep = EFeedStep::PressBag;
            }
            break;
        case EFeedStep::PressBag:
            if (SendViewportKey(Player, EKeys::Tab, IE_Pressed))
            {
                FeedStep = EFeedStep::ReopenBag;
            }
            break;
        case EFeedStep::ReopenBag:
            if (Check(Bag->IsBagPanelVisible() && !HaveFeedDeadlinesChanged(*Feed),
                TEXT("Reopening the bag leaves all five feed rows and their expiry times unchanged")))
            {
                FeedStep = EFeedStep::Pause;
            }
            break;
        case EFeedStep::Pause:
            if (Now >= FeedFirstArrivalSeconds + 2.0 && Check(Player.SetPause(true) && World.IsPaused(),
                TEXT("Pause the rendered world before the nearest game-time expiry")))
            {
                const double ResumeRealSeconds = FPlatformTime::Seconds() + 5.0;
                const TWeakObjectPtr<AGirlSaviorPlayerController> PausedPlayer(&Player);
                // The world post-actor delegate does not run while the world is paused.
                FeedPauseTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
                    [this, PausedPlayer, Now, ResumeRealSeconds](float)
                    {
                        if (FPlatformTime::Seconds() < ResumeRealSeconds)
                        {
                            return true;
                        }
                        FeedPauseTicker.Reset();
                        auto* Controller = PausedPlayer.Get();
                        const UWorld* PausedWorld = Controller ? Controller->GetWorld() : nullptr;
                        const auto* PausedFeed = Controller ? FindLootFeed(*Controller) : nullptr;
                        const bool bUnchanged = PausedWorld && PausedWorld->IsPaused() && PausedFeed
                            && FMath::IsNearlyEqual(PausedWorld->GetTimeSeconds(), Now) && !HaveFeedDeadlinesChanged(*PausedFeed);
                        const bool bResumed = Controller && Controller->SetPause(false);
                        if (Check(bUnchanged && bResumed, TEXT("Five real seconds paused advance neither game time nor feed expiry")))
                        {
                            SendViewportKey(*Controller, EKeys::Tab, IE_Released);
                            FeedStep = EFeedStep::FirstExpiry;
                        }
                        return false;
                    }));
            }
            break;
        case EFeedStep::FirstExpiry:
            if (Now >= FeedEntryDeadlines.Last() + 0.03 && CheckFixtureFeedOrder(*Feed, Loot, 4,
                TEXT("The nearest timer removes only the oldest remaining row at its own deadline")))
            {
                FeedStep = EFeedStep::FinalExpiry;
            }
            break;
        case EFeedStep::FinalExpiry:
            if (Now < FeedEntryDeadlines[0] + 0.03)
            {
                break;
            }
            if (Check(Feed->GetEntries().IsEmpty() && Feed->GetVisibility() == ESlateVisibility::Collapsed
                && Loot.GetBagState().MaterialCounts.FindRef(FeedFixtureMaterials[0]) == 1
                && Loot.GetBagState().MaterialCounts.FindRef(FeedFixtureMaterials[5])
                    == FeedNaturalLootSnapshot.Bag.MaterialCounts.FindRef(FeedFixtureMaterials[5]) + 3,
                TEXT("All feed rows collapse by their deadlines and the real award totals survive eviction and expiry"))
                && Check(Loot.TryGrantFeedFixtureMaterials({{FeedFixtureMaterials[0], 1}}) && Feed->GetEntries().Num() == 1,
                    TEXT("A new receipt shows after the feed was empty"))
                && Check(RestoreNaturalLoot(Encounter, Route) && Feed->GetEntries().IsEmpty()
                    && Feed->GetVisibility() == ESlateVisibility::Collapsed
                    && Bag->GetDisplayedBagView().OrdinaryMaterial.Count == 2 && Bag->GetDisplayedBagView().IndividualFindCount == 1,
                    TEXT("Restoring the real loot snapshot keeps the bag and clears the feed without replaying receipts"))
                && Check(Loot.TryGrantFeedFixtureMaterials({{FeedFixtureMaterials[0], 1}}) && Feed->GetEntries().Num() == 1,
                    TEXT("The next newly committed award displays after restore"))
                && Check(RestoreNaturalLoot(Encounter, Route), TEXT("Remove synthetic grants before extracting the real loot snapshot")))
            {
                FinishPickup(Hero, Search);
            }
            break;
        }
    }

    void PrepareBagLayoutProbe(AGirlSaviorPlayerController& Player, const AGirlSaviorCombatEncounter& Encounter)
    {
        const auto* HUD = Cast<AGirlSaviorCombatHUD>(Player.GetHUD());
        auto* Bag = HUD ? HUD->GetExpeditionBagWidget() : nullptr;
        const auto& Loot = Encounter.GetExpeditionLoot();
        if (!Check(Bag && Bag->IsBagPanelVisible() && Bag->GetDisplayedBagView().Rows.Num() == 3
            && Bag->GetDisplayedBagView().IndividualFindCount == 1 && Bag->GetDisplayedBagView().OrdinaryMaterial.Count == 2,
            TEXT("An open bag preserves live combat, chest and weapon rows through firing and dashing")))
        {
            return;
        }
        CaptureBag(TEXT("BagCollected.png"));
        BagRealView = Bag->GetDisplayedBagView();
        // Wait for the ordinary capture before showing the larger layout fixture.
        Advance(EStep::CheckFullBag);
    }

    void TickBagLayoutProbe(UWorld& World, AGirlSaviorPlayerController& Player, const AGirlSaviorCombatEncounter& Encounter,
        AGirlSaviorCharacter& Hero, const FSearch& Search)
    {
        const auto* HUD = Cast<AGirlSaviorCombatHUD>(Player.GetHUD());
        auto* Bag = HUD ? HUD->GetExpeditionBagWidget() : nullptr;
        if (!CheckBagWidget(Bag))
        {
            return;
        }
        if (Step == EStep::CheckFullBag)
        {
            const auto& Loot = Encounter.GetExpeditionLoot();
            FGirlSaviorRunBagState Fixture = Loot.GetBagState();
            for (const FName Id : Loot.GetMaterialTable()->GetRowNames())
            {
                Fixture.MaterialCounts.FindOrAdd(Id) = 1;
            }
            Bag->SetBagView(UGirlSaviorExpeditionBagWidget::BuildView(Fixture, *Loot.GetMaterialTable(),
                Encounter.GetExpeditionLootWeaponTable(), Loot.GetOrdinaryMaterialId()));
            bBagLayoutCaptured = false;
            Advance(EStep::RestoreBagView);
            return;
        }
        if (!bBagLayoutCaptured)
        {
            const auto& Geometry = Bag->GetCachedGeometry();
            FVector2D TopLeft;
            FVector2D BottomRight;
            FVector2D Unused;
            USlateBlueprintLibrary::LocalToViewport(&World, Geometry, FVector2D::ZeroVector, TopLeft, Unused);
            USlateBlueprintLibrary::LocalToViewport(&World, Geometry, Geometry.GetLocalSize(), BottomRight, Unused);
            int32 Width = 0;
            int32 Height = 0;
            Player.GetViewportSize(Width, Height);
            UE_LOG(LogWeaponExpeditionPlaythrough, Display, TEXT("L3 BAG_LAYOUT viewport=%dx%d top=%s bottom=%s rows=%d"),
                Width, Height, *TopLeft.ToString(), *BottomRight.ToString(), Bag->GetDisplayedBagView().Rows.Num());
            if (Check(Bag->IsBagPanelVisible() && Bag->GetDisplayedBagView().Rows.Num() == 16
                && TopLeft.Y > 95.0 && BottomRight.X < Width * 0.4 && BottomRight.Y < Height,
                TEXT("All 16 rows fit below vitals and stay outside the aim area")))
            {
                CaptureBag(TEXT("BagFull.png"));
                bBagLayoutCaptured = true;
            }
            return;
        }
        Bag->SetBagView(BagRealView);
        if (bVerifyFeed)
        {
            FeedNaturalLootSnapshot = Encounter.GetExpeditionLoot().CaptureRunLoot();
            Advance(EStep::CheckLootFeed);
            return;
        }
        SendViewportKey(Player, EKeys::Tab, IE_Released);
        if (Check(!Bag->IsBagPanelVisible(), TEXT("Releasing Tab hides the filled panel")))
        {
            FinishPickup(Hero, Search);
        }
    }

    bool IsLoadoutUnchanged(const UGirlSaviorWeaponProfileSubsystem& Profile) const
    {
        return Profile.GetConfirmedLoadout() == RunLoadout;
    }

    bool VerifyReplaySettlement(const FSearch& Search)
    {
        const auto* Campaign = Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
        const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
        const auto* Receipt = State ? State->ExpeditionReceipts.FindByPredicate([this](const FGirlSaviorExpeditionReceipt& Entry)
        {
            return Entry.RunId == ReplayRunId;
        }) : nullptr;
        TMap<FName, int32> ExpectedWarehouse = WarehouseBeforeReplay;
        for (const auto& Material : ReplayMaterials)
        {
            ExpectedWarehouse.FindOrAdd(Material.Key) += Material.Value;
        }
        return Check(Receipt && Receipt->MissionId == Search.MissionId && Receipt->ExtractedWeaponId.IsNone()
            && Receipt->Outcome == EGirlSaviorExpeditionOutcome::Extracted && ReplayMaterials.Num() >= 2
            && Receipt->ResourceCredits.OrderIndependentCompareEqual(ReplayMaterials)
            && State->Warehouse.OrderIndependentCompareEqual(ExpectedWarehouse),
            TEXT("Repeat receipt credits the full combat and cache materials to the warehouse with no weapon"));
    }

    bool CheckOutcome(const FGirlSaviorExpeditionReceipt& Receipt,
        const UGirlSaviorWeaponProfileSubsystem& Profile, const FSearch& Search)
    {
        const bool bDefeated = Search.Scenario == EScenario::DefeatWithWeapon;
        const bool bExtractedWeapon = !bTrial && !Search.bReplayForResources
            && (Search.Scenario == EScenario::Final || Search.Scenario == EScenario::EarlyWithWeapon);
        const auto ExpectedEnding = bDefeated ? EGirlSaviorExpeditionEnding::Defeated
            : (Search.Scenario == EScenario::Final ? EGirlSaviorExpeditionEnding::FinalExit
                : EGirlSaviorExpeditionEnding::EarlyExit);
        return Check(Receipt.bHasFullReport && Receipt.MissionId == Search.MissionId
            && Receipt.Report.Request.Ending == ExpectedEnding
            && Receipt.ExtractedWeaponId == (bExtractedWeapon ? Search.RewardId : NAME_None)
            && Profile.GetUnlockedWeaponIds().Contains(Search.RewardId) == (bExtractedWeapon || Search.bReplayForResources)
            && (!bDefeated || !Receipt.Report.Request.DeathCause.IsEmpty())
            && IsLoadoutUnchanged(Profile)
            && (!bTrial || (Receipt.Report.Request.RunType == EGirlSaviorExpeditionResultRunType::CombatClear
                && Receipt.Report.Request.Objective.bCompleted == (Search.Scenario != EScenario::EarlyEmpty))),
            TEXT("Camp report, exit kind, durable weapon ownership and saved slots agree"))
            && (!ShouldProbeTrainingCache(Search) || Check(Receipt.ResourceCredits.FindRef(PracticeStoneId) == 3,
                TEXT("Camp settlement deposits all three training stones from the cache")))
            && (!Search.bReplayForResources || VerifyReplaySettlement(Search));
    }

    TWeakObjectPtr<UGameInstance> Instance;
    TWeakObjectPtr<AGirlSaviorPlayerController> ProbeInputController;
    EProbeMode ProbeMode;
    TArray<FSearch> Searches;
    FDelegateHandle TickHandle;
    EStep Step = EStep::CampArrival;
    int32 SearchIndex = 0;
    int32 Checks = 0;
    int32 CombatPassageWaypoint = 0;
    double Deadline = 0.0;
    bool bFireHeld = false;
    bool bSelectingExtractedShotgun = false;
    bool bAllowBackgroundInput = false;
    bool bTrial = false;
    bool bLeaveResultsUnread = false;
    bool bExpectUnreadResult = false;
    FGuid LastCapturedResult;
    FGuid ResultCapturePending;
    double ResultCaptureReadyAt = 0.0;
    FString ResultsCaptureDir;
    bool bVerifyCombatLoot = false;
    bool bVerifyResourceReplay = false;
    bool bVerifyGeneratedSearches = false;
    FName RequiredCombatRoomId;
    bool bVerifyCaches = false;
    bool bVerifyTrainingCache = false;
    bool bVerifyBag = false;
    EBagInputStep BagInputStep = EBagInputStep::InitialPress;
    TStrongObjectPtr<UInputMappingContext> BagOverrideContext;
    FString BagCaptureDir;
    double BagShotDeadlineBefore = 0.0;
    FGirlSaviorExpeditionBagView BagRealView;
    bool bBagLayoutCaptured = false;
    bool bVerifyFeed = false;
    bool bSawCombatFeed = false;
    EFeedStep FeedStep = EFeedStep::Arrivals;
    int32 FeedArrivalIndex = 0;
    double FeedFirstArrivalSeconds = 0.0;
    TArray<double> FeedEntryDeadlines;
    FGirlSaviorRunLootSnapshot FeedNaturalLootSnapshot;
    FTSTicker::FDelegateHandle FeedPauseTicker;
    FName ExpectedCacheMaterialId;
    FString LootCaptureDir;
    double CacheLidReadyAt = 0.0;
    double CacheShotDeadlineBefore = 0.0;
    FVector CacheDashStart = FVector::ZeroVector;
    double NextFireInputAt = 0.0;
    double NextPathQueryAt = 0.0;
    FVector PathDestination = FVector::ZeroVector;
    bool bLastPathComplete = false;
    TArray<FVector> PathPoints;
    TSet<FKey> HeldMoveKeys;
    FGirlSaviorWeaponLoadout RunLoadout;
    FGuid ReplayRunId;
    TMap<FName, int32> WarehouseBeforeReplay;
    TMap<FName, int32> ReplayMaterials;
    FString LegacySlotA;
    FString LegacySlotB;
    FString CampaignSlotA;
    FString CampaignSlotB;
    TArray<uint8> LegacyBytesA;
    TArray<uint8> LegacyBytesB;
    TArray<uint8> CampaignBytesBeforeRead;
#if WITH_DEV_AUTOMATION_TESTS
    ESaveRetryStep SaveRetryStep = ESaveRetryStep::Disabled;
    FTSTicker::FDelegateHandle SaveRetryTicker;
    FText PriorExitStatus;
#endif
};

TUniquePtr<FPlaythrough> ActivePlaythrough;
FTSTicker::FDelegateHandle StartupTicker;

void StartWhenCampIsLoaded(UWorld* World, EProbeMode Mode, FGuid ProfileId, FGuid SaveRetryNamespace)
{
    FTSTicker::RemoveTicker(StartupTicker);
    StartupTicker.Reset();
    ActivePlaythrough.Reset();
    if (World && World->IsGameWorld() && IsCampWorld(*World))
    {
        ActivePlaythrough = MakeUnique<FPlaythrough>(*World, Mode, ProfileId, SaveRetryNamespace);
        return;
    }
    const double Deadline = FPlatformTime::Seconds() + 25.0;
    StartupTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Mode, Deadline, ProfileId, SaveRetryNamespace](float)
    {
        for (const auto& Context : GEngine->GetWorldContexts())
        {
            if (UWorld* Candidate = Context.World(); Candidate && Candidate->IsGameWorld() && IsCampWorld(*Candidate))
            {
                ActivePlaythrough = MakeUnique<FPlaythrough>(*Candidate, Mode, ProfileId, SaveRetryNamespace);
                return false;
            }
        }
        if (FPlatformTime::Seconds() > Deadline)
        {
            UE_LOG(LogWeaponExpeditionPlaythrough, Error, TEXT("E3 RESULT FAIL Camp never loaded"));
            if (!GIsEditor)
            {
                FPlatformMisc::RequestExitWithStatus(false, 1, TEXT("WeaponExpeditionPlaythroughStartup"));
            }
            return false;
        }
        return true;
    }), 0.1f);
}

FAutoConsoleCommandWithWorldAndArgs RunWeaponExpeditionPlaythrough(TEXT("GirlSavior.TestWeaponExpeditions"),
    TEXT("Exercise weapon expeditions using an isolated profile. Modes: Write, Read, Edges, LegacyWrite, LegacyRead. "
        "-GirlSaviorTestGeneratedWeaponSearches checks generated searches and authored replays."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        FString ProfileNamespace;
        FGuid ProfileId;
        const bool bHasNamespace = FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), ProfileNamespace);
        const bool bValidNamespace = bHasNamespace && FGuid::ParseExact(ProfileNamespace, EGuidFormats::Digits, ProfileId)
            && ProfileId.IsValid();
        bool bIsolatedDefaultPIE = false;
#if WITH_EDITOR
        FString UserDirArgument;
        if (!bHasNamespace && World && World->WorldType == EWorldType::PIE && Args.Num() == 1
            && (Args[0] == TEXT("Write") || Args[0] == TEXT("Read") || Args[0] == TEXT("Edges"))
            && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorTestPersistentPIE"))
            && FParse::Value(FCommandLine::Get(), TEXT("UserDir="), UserDirArgument) && !UserDirArgument.IsEmpty())
        {
            const FString FixtureRoot = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()
                / TEXT("Saved/SaveSystem/SessionPersistence/Fixtures"));
            bIsolatedDefaultPIE = FPaths::IsUnderDirectory(
                FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir()), FixtureRoot);
        }
#endif
        if (Args.Num() != 1 || (!bValidNamespace && !bIsolatedDefaultPIE)
            || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWeaponPlaytest"))
            || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorLegacyCombatRoute"))
            || (Args[0] != TEXT("Write") && Args[0] != TEXT("Read") && Args[0] != TEXT("Edges")
                && Args[0] != TEXT("LegacyWrite") && Args[0] != TEXT("LegacyRead")))
        {
            UE_LOG(LogWeaponExpeditionPlaythrough, Error,
                TEXT("E3 RESULT FAIL use Write, Read, Edges, LegacyWrite or LegacyRead and an isolated profile GUID"));
            if (!GIsEditor)
            {
                FPlatformMisc::RequestExitWithStatus(false, 1, TEXT("WeaponExpeditionPlaythroughArguments"));
            }
            return;
        }
        FGuid SaveRetryNamespace;
#if WITH_DEV_AUTOMATION_TESTS
        if (Args[0] == TEXT("Write") && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorTestExtractionSaveRetry")))
        {
            SaveRetryNamespace = ProfileId;
        }
#endif
        EProbeMode Mode = EProbeMode::Write;
        if (Args[0] == TEXT("Read"))
        {
            Mode = EProbeMode::Read;
        }
        else if (Args[0] == TEXT("Edges"))
        {
            Mode = EProbeMode::Edges;
        }
        else if (Args[0] == TEXT("LegacyWrite"))
        {
            Mode = EProbeMode::LegacyWrite;
        }
        else if (Args[0] == TEXT("LegacyRead"))
        {
            Mode = EProbeMode::LegacyRead;
        }
        StartWhenCampIsLoaded(World, Mode, ProfileId, SaveRetryNamespace);
    }));
}

#endif
