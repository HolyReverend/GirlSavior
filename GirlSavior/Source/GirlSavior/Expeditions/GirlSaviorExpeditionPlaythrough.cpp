#if WITH_EDITOR || UE_BUILD_DEVELOPMENT

// Keep the development console probe in the runtime module sources so a Development game can run it.
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Components/Button.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Weapons/GirlSaviorWeaponLoadoutWidget.h"
#include "Weapons/GirlSaviorWeaponProfileSubsystem.h"
#include "Weapons/GirlSaviorWeaponSaveGame.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"

namespace GirlSavior::WeaponExpeditionPlaythrough
{
DEFINE_LOG_CATEGORY_STATIC(LogWeaponExpeditionPlaythrough, Log, All);

const FName ShotgunMission(TEXT("WeaponSearch.Shotgun"));
const FName RifleMission(TEXT("WeaponSearch.AssaultRifle"));
const FName ShotgunId(TEXT("Shotgun"));
const FName RifleId(TEXT("AssaultRifle"));

enum class EProbeMode : uint8 { Write, Read, Edges, LegacyWrite, LegacyRead };
enum class EScenario : uint8 { Final, EarlyEmpty, DefeatWithWeapon, EarlyWithWeapon };
enum class EStep : uint8
{
    CampArrival, TablePrompt, Cards, Loadout, Preparation, PendingLaunch, Entry, ClearRoom,
    Pickup, PickupPressed, WalkToExit, ExitPressed, Outcome
};

#if WITH_DEV_AUTOMATION_TESTS
enum class ESaveRetryStep : uint8 { Disabled, ArmWriteFailure, VerifyWriteFailure, VerifyPendingWrite, Completed };
#endif

struct FSearch
{
    FName MissionId;
    FName RewardId;
    const TCHAR* MapPackage;
    EScenario Scenario;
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

class FPlaythrough
{
public:
    FPlaythrough(UWorld& World, EProbeMode Mode, FGuid ProfileId, FGuid SaveRetryNamespace)
        : Instance(World.GetGameInstance()), ProbeMode(Mode)
    {
        bAllowBackgroundInput = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorExpeditionTestBackgroundInput"));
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
        if (Mode == EProbeMode::Write)
        {
            Searches = {
                {ShotgunMission, ShotgunId, TEXT("/Game/Maps/TestMaps/SupplyVault"), EScenario::Final},
                {RifleMission, RifleId, TEXT("/Game/Maps/TestMaps/AbandonedGuardroom"), EScenario::Final}
            };
        }
        else if (Mode == EProbeMode::Edges)
        {
            Searches = {
                {ShotgunMission, ShotgunId, TEXT("/Game/Maps/TestMaps/SupplyVault"), EScenario::EarlyEmpty},
                {RifleMission, RifleId, TEXT("/Game/Maps/TestMaps/AbandonedGuardroom"), EScenario::DefeatWithWeapon},
                {RifleMission, RifleId, TEXT("/Game/Maps/TestMaps/AbandonedGuardroom"), EScenario::EarlyWithWeapon}
            };
        }
        Advance(EStep::CampArrival);
        TickHandle = FWorldDelegates::OnWorldPostActorTick.AddRaw(this, &FPlaythrough::Tick);
    }

    ~FPlaythrough()
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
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
            && !Modal.GetConfigureButton()->GetIsEnabled() && State && State->ExpeditionReceipts.IsEmpty()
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

    bool VerifyExtractionReceipts()
    {
        const auto* Campaign = Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
        const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
        if (!Check(State && State->ExpeditionReceipts.Num() == 2,
            TEXT("Restart restores exactly two durable expedition receipts")))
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
        return Check(Shotgun && Rifle && Shotgun->RunId.IsValid() && Rifle->RunId.IsValid() && Shotgun->RunId != Rifle->RunId,
            TEXT("The shotgun and rifle receipts match their missions and have distinct run IDs"));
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
            && Receipts[0].ExtractedWeaponId.IsNone() && Receipts[1].MissionId == RifleMission
            && Receipts[1].Outcome == EGirlSaviorExpeditionOutcome::Defeated && Receipts[1].ExtractedWeaponId.IsNone()
            && Receipts[2].MissionId == RifleMission && Receipts[2].Outcome == EGirlSaviorExpeditionOutcome::Extracted
            && Receipts[2].ExtractedWeaponId == RifleId, TEXT("Empty exit, defeat and rifle extraction persisted in order"));
    }

    void Advance(EStep Next)
    {
        Step = Next;
        Deadline = FPlatformTime::Seconds() + (Next == EStep::ClearRoom ? 65.0 : 25.0);
        NextPathQueryAt = 0.0;
        PathPoints.Reset();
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
        switch (Step)
        {
        case EStep::CampArrival:
            if (Table && Camp.CanUseGameplayInput())
            {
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
                        && !bCanPrepare && Loadout.Slot1 == TEXT("Pistol") && Loadout.Slot2 == ShotgunId && Loadout.Slot3.IsNone(),
                        TEXT("Both cards are complete, both rewards are owned and the confirmed slot order is retained"));
                if (bPassed && (ProbeMode != EProbeMode::Read || VerifyExtractionReceipts())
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
            if (ProbeMode == EProbeMode::Write && SearchIndex == 1 && Profile.GetConfirmedLoadout().Slot2 != ShotgunId)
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
        if (!Check(Cards.Num() == 2 && Cards[0].MissionId == ShotgunMission && Cards[1].MissionId == RifleMission,
            TEXT("Both expedition cards appear in catalog order")))
        {
            return false;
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
        if (Camp.GetDraft().GetAbilityIds().IsEmpty())
        {
            if (!Check(Modal.GetLaunchButton() && !Modal.GetLaunchButton()->GetIsEnabled(), TEXT("Launch requires two support picks")))
            {
                return;
            }
            Camp.ToggleAbility(TEXT("MechanismOverdrive"));
            if (!Check(!Modal.GetLaunchButton()->GetIsEnabled(), TEXT("One support pick keeps launch disabled")))
            {
                return;
            }
            Camp.ToggleAbility(TEXT("TravelersBarrier"));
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
        if (FVector::DistSquared2D(Position, Destination) <= FMath::Square(StopDistanceCm))
        {
            SetMovementKeys(Hero, FVector::ZeroVector);
            return true;
        }
        const double Now = World.GetTimeSeconds();
        if (Now >= NextPathQueryAt || !Destination.Equals(PathDestination, 90.0))
        {
            NextPathQueryAt = Now + 0.75;
            PathDestination = Destination;
            PathPoints.Reset();
            if (const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(&World, Position, Destination, &Hero);
                Path && Path->IsValid() && !Path->IsPartial())
            {
                PathPoints = Path->PathPoints;
            }
        }
        while (!PathPoints.IsEmpty() && FVector::DistSquared2D(Position, PathPoints[0]) < FMath::Square(100.0))
        {
            PathPoints.RemoveAt(0);
        }
        const FVector NextPosition = PathPoints.IsEmpty() ? Destination : PathPoints[0];
        SetMovementKeys(Hero, (NextPosition - Position).GetSafeNormal2D());
        return false;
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
        if (Encounter && Encounter->GetRunState() == EGirlSaviorRunState::Defeated && Step < EStep::PickupPressed)
        {
            UE_LOG(LogWeaponExpeditionPlaythrough, Error, TEXT("E3 defeat pawn=%s lastShotTime=%.2f remainingEnemies=%d"),
                *Hero.GetActorLocation().ToString(), Hero.GetFireComponent()->GetNextShotGameTime(), Encounter->GetLivingEnemies().Num());
            Check(false, TEXT("The hero survived the expected route combat"));
            return;
        }
        if (!Encounter || !Route || (!Player.CanUseGameplayInput() && Step < EStep::ExitPressed))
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
            if (Check(Encounter->IsCampOrigin() && Encounter->GetCampRunId().IsValid() && Route->MissionId == Search.MissionId
                && UWorld::RemovePIEPrefix(World.GetPackage()->GetName()) == Search.MapPackage && Encounter->Rooms.Num() == 3,
                TEXT("Camp opens the selected saved map, binds its run token and three rooms")))
            {
                CombatPassageWaypoint = 0;
                Advance(EStep::Entry);
                if (ProbeMode == EProbeMode::Write && SearchIndex == 1)
                {
                    bSelectingExtractedShotgun = Check(SendViewportKey(Player, EKeys::Two, IE_Pressed),
                        TEXT("Send Key 2 to equip the extracted shotgun"));
                }
            }
            break;
        case EStep::Entry:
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
            if (MoveTo(World, Hero, Route->GetEntryRoom()->GetActorLocation(), 100.0)
                && Encounter->GetRunState() == EGirlSaviorRunState::Active)
            {
                Advance(Search.Scenario == EScenario::EarlyEmpty ? EStep::WalkToExit : EStep::ClearRoom);
            }
            break;
        case EStep::ClearRoom:
            ClearRequiredEnemies(World, Player, Hero, *Encounter, *Route);
            break;
        case EStep::Pickup:
            if (MoveTo(World, Hero, Route->WeaponPickup->GetActorLocation(), 42.0) && Route->WeaponPickup->IsPawnInReach(Hero)
                && SendViewportKey(Player, EKeys::E, IE_Pressed))
            {
                Advance(EStep::PickupPressed);
            }
            break;
        case EStep::PickupPressed:
            SendViewportKey(Player, EKeys::E, IE_Released);
            if (!Check(Route->GetPendingWeaponId() == Search.RewardId && !Profile.GetUnlockedWeaponIds().Contains(Search.RewardId),
                TEXT("E picks up the weapon and the profile stays locked until extraction")))
            {
                return;
            }
            if (!Check(IsLoadoutUnchanged(Profile), TEXT("Pickup does not change the confirmed weapon slots")))
            {
                return;
            }
            if (Search.Scenario == EScenario::DefeatWithWeapon)
            {
                FGirlSaviorDamageSpec Lethal;
                Lethal.Physical = 10000.f;
                Lethal.Delivery = EGirlSaviorDamageDelivery::Area;
                Lethal.SourceFaction = EGirlSaviorFaction::Enemy;
                Hero.GetDamageReceiver()->ResolveDamage(Lethal);
                Advance(EStep::Outcome);
            }
            else
            {
                Advance(EStep::WalkToExit);
            }
            break;
        case EStep::WalkToExit:
        {
            auto* Point = Search.Scenario == EScenario::Final ? Route->FinalExtraction.Get() : Route->EarlyExtraction.Get();
            if (MoveTo(World, Hero, Point->GetActorLocation(), 42.0) && Point->IsPawnInReach(Hero))
            {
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
            CheckOutcome(Player, *Encounter, *Route, Profile, Search);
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

    void ClearRequiredEnemies(UWorld& World, AGirlSaviorPlayerController& Player, AGirlSaviorCharacter& Hero,
        AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route)
    {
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
            if (Check(Hero.GetFireComponent()->GetNextShotGameTime() > 0.0,
                TEXT("Required enemies and the gate were cleared by actual weapon shots")))
            {
                Advance(EStep::Pickup);
            }
            return;
        }
        if (NearbyOptionalEnemy && Searches[SearchIndex].Scenario != EScenario::DefeatWithWeapon)
        {
            Target = NearbyOptionalEnemy;
        }
        else if (CombatPassageWaypoint < 2)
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

    bool IsLoadoutUnchanged(const UGirlSaviorWeaponProfileSubsystem& Profile) const
    {
        const auto& Confirmed = Profile.GetConfirmedLoadout();
        return Confirmed.Slot1 == RunLoadout.Slot1 && Confirmed.Slot2 == RunLoadout.Slot2 && Confirmed.Slot3 == RunLoadout.Slot3;
    }

    void CheckOutcome(AGirlSaviorPlayerController& Player, AGirlSaviorCombatEncounter& Encounter,
        const AGirlSaviorExpeditionRoute& Route, const UGirlSaviorWeaponProfileSubsystem& Profile, const FSearch& Search)
    {
        auto* HUD = Cast<AGirlSaviorCombatHUD>(Player.GetHUD());
        auto* OutcomeWidget = HUD ? HUD->GetOutcomeWidget() : nullptr;
        if (!OutcomeWidget || !OutcomeWidget->IsOutcomePanelVisible())
        {
            return;
        }
        const bool bDefeated = Search.Scenario == EScenario::DefeatWithWeapon;
        const bool bExtracted = Search.Scenario == EScenario::Final || Search.Scenario == EScenario::EarlyWithWeapon;
        const auto& Outcome = Route.GetOutcome();
        const auto ExpectedStatus = bDefeated ? EGirlSaviorExpeditionWeaponOutcome::Lost
            : bExtracted ? EGirlSaviorExpeditionWeaponOutcome::Extracted : EGirlSaviorExpeditionWeaponOutcome::None;
        const auto ExpectedExit = Search.Scenario == EScenario::Final
            ? EGirlSaviorExpeditionInteractionKind::FinalExtraction : EGirlSaviorExpeditionInteractionKind::EarlyExtraction;
        if (Check(Encounter.GetRunState() == (bDefeated ? EGirlSaviorRunState::Defeated : EGirlSaviorRunState::Succeeded)
            && Outcome.WeaponStatus == ExpectedStatus && (bDefeated ? !Outcome.ExtractionKind.IsSet()
                : Outcome.ExtractionKind.IsSet() && Outcome.ExtractionKind.GetValue() == ExpectedExit)
            && Profile.GetUnlockedWeaponIds().Contains(Search.RewardId) == bExtracted && IsLoadoutUnchanged(Profile),
            TEXT("Outcome, exit kind, durable weapon ownership and saved slots agree"))
            && Click(OutcomeWidget->GetRetryButton(), TEXT("Return to Camp through the outcome screen")))
        {
            ++SearchIndex;
            Advance(EStep::CampArrival);
        }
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
    double NextFireInputAt = 0.0;
    double NextPathQueryAt = 0.0;
    FVector PathDestination = FVector::ZeroVector;
    TArray<FVector> PathPoints;
    TSet<FKey> HeldMoveKeys;
    FGirlSaviorWeaponLoadout RunLoadout;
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
    TEXT("Exercise weapon expeditions using an isolated profile. Modes: Write, Read, Edges, LegacyWrite, LegacyRead."),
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
