#if UE_BUILD_DEVELOPMENT

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Components/BoxComponent.h"
#include "Components/Button.h"
#include "Components/CapsuleComponent.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/OutputDeviceNull.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "UObject/Package.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogReconnaissancePackageProbe, Log, All);

namespace GirlSavior::ReconnaissanceProbe
{
const FName SurveyMission(TEXT("Reconnaissance.Borderland"));
const FName GatheringMission(TEXT("ResourceGathering.Borderland"));
const FName StartingRegion(TEXT("Abyss.Start"));
const FName Borderland(TEXT("Abyss.Borderland"));
const FName SurveyObjective(TEXT("Reconnaissance.Borderland.Survey"));
const FName SurveyGate(TEXT("Reconnaissance.Borderland.Gate.Final"));
const FName Shotgun(TEXT("Shotgun"));
const FName AssaultRifle(TEXT("AssaultRifle"));
const TCHAR* CampMap = TEXT("/Game/Maps/TestMaps/CampPrototype");
const TCHAR* AuthoredSurveyMap = TEXT("/Game/Maps/TestMaps/ReconnaissanceBorderland");
const TCHAR* GeneratedSurveyMap = TEXT("/Game/Maps/TestMaps/ReconnaissanceBorderlandGenerated");
const TCHAR* GatheringMap = TEXT("/Game/Maps/TestMaps/ResourceGatheringBorderlandGenerated");
const TArray<FString> Phases{TEXT("WriteFirst"), TEXT("ResumeFirst"), TEXT("ResumeSecond"), TEXT("ResumeReport"),
    TEXT("InspectFresh"), TEXT("InspectShelter"), TEXT("Retreat"), TEXT("Defeat"), TEXT("CheatRoundTrip"), TEXT("ResumeCheat")};
constexpr int32 InspectFreshPhase = 4;
constexpr int32 InspectShelterPhase = 5;
constexpr int32 RetreatPhase = 6;
constexpr int32 DefeatPhase = 7;
constexpr int32 CheatRoundTripPhase = 8;
constexpr int32 ResumeCheatPhase = 9;

enum class EProbeStep : uint8
{
    Camp, Table, BorderlandMissions, Arrival, LeavingEntryShelter, ResumeUnpaused, TestUnreadyLandmark, VerifyUnreadyLandmark,
    TestFirst, CheckFirst, TestSecond, CheckSecond, TestDuplicate, VerifyDuplicate, Extract, Report, Acknowledged,
    FireAuthorizedWeapon, GrantCheatWeapons, PauseToKeepCheckpoint, ConfirmCheckpointExit, ReturnToCamp
};

bool FinishProbe(const FString& Phase, bool bPassed, const FString& Detail)
{
    UE_LOG(LogReconnaissancePackageProbe, Display, TEXT("20C RECON %s phase=%s %s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Phase, *Detail);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("ReconnaissancePackageProbe"));
    return false;
}

bool Click(UButton* Button)
{
    if (!Button || !Button->IsVisible() || !Button->GetIsEnabled() || !Button->OnClicked.IsBound())
    {
        return false;
    }
    Button->OnClicked.Broadcast();
    return true;
}

bool Click(const UUserWidget* Widget, FName Name)
{
    return Widget && Click(Cast<UButton>(Widget->GetWidgetFromName(Name)));
}

bool ContainsVisibleText(const UWidget* Widget, const FString& Text)
{
    if (!Widget || !Widget->IsVisible() || Text.IsEmpty())
    {
        return false;
    }
    if (const auto* Label = Cast<UTextBlock>(Widget))
    {
        return Label->GetText().ToString().Contains(Text);
    }
    if (const auto* UserWidget = Cast<UUserWidget>(Widget))
    {
        return ContainsVisibleText(UserWidget->GetRootWidget(), Text);
    }
    if (const auto* Panel = Cast<UPanelWidget>(Widget))
    {
        for (const auto* Child : Panel->GetAllChildren())
        {
            if (ContainsVisibleText(Child, Text))
            {
                return true;
            }
        }
    }
    return false;
}

bool SendEnter()
{
    if (!FSlateApplication::IsInitialized())
    {
        return false;
    }
    const FKeyEvent Event(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
    FSlateApplication::Get().ProcessKeyDownEvent(Event);
    FSlateApplication::Get().ProcessKeyUpEvent(Event);
    return true;
}

bool SendGameKey(AGirlSaviorPlayerController& Controller, FKey Key, EInputEvent Event)
{
    const auto* Player = Controller.GetLocalPlayer();
    auto* Client = Player ? Player->ViewportClient.Get() : nullptr;
    const auto Device = FInputDeviceId::CreateFromInternalId(0);
    if (!Client || !Client->Viewport || GEngine->GetLocalPlayerFromInputDevice(Client, Device) != Player)
    {
        return false;
    }
    Client->InputKey(FInputKeyEventArgs(Client->Viewport, Device, Key, Event, FPlatformTime::Cycles64()));
    return true;
}

bool StagePawn(AGirlSaviorCharacter& Hero, FVector Position)
{
    Position.Z = Hero.GetActorLocation().Z;
    Hero.GetCharacterMovement()->StopMovementImmediately();
    return Hero.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
}

bool StagePoint(AGirlSaviorCharacter& Hero, AGirlSaviorExpeditionRoute& Route, const AGirlSaviorExpeditionInteractionPoint& Point)
{
    if (!Point.InteractionVolume || !StagePawn(Hero, Point.InteractionVolume->GetComponentLocation()))
    {
        return false;
    }
    // A probe teleport must not count as walking a doorway and create an unrelated entry checkpoint.
    Route.ResetCheckpointArrival(Hero.GetActorLocation());
    return Point.IsPawnInReach(Hero);
}

bool StageOutsideEntryShelter(AGirlSaviorCharacter& Hero, const AGirlSaviorCombatEncounter& Encounter,
    const AGirlSaviorCombatRoom& Entry)
{
    const FVector Origin = Hero.GetActorLocation();
    const auto* Capsule = Hero.GetCapsuleComponent();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(ReconnaissanceProbeEntry), false, &Hero);
    const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
    const auto Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
    for (int32 Distance = 150; Distance <= 1800; Distance += 150)
    {
        for (int32 Angle = 0; Angle < 360; Angle += 45)
        {
            const FVector Destination = Origin + FVector::ForwardVector.RotateAngleAxis(Angle, FVector::UpVector) * Distance;
            if (Entry.ContainsPoint(Destination)
                && !Encounter.CrossesSafeAreaWithCapsule(Destination, Destination, Radius, HalfHeight)
                && !Hero.GetWorld()->OverlapBlockingTestByChannel(Destination + FVector(0, 0, 2.5), FQuat::Identity,
                    Capsule->GetCollisionObjectType(), Shape, Query, Responses))
            {
                return StagePawn(Hero, Destination);
            }
        }
    }
    return false;
}

struct FProbeWitness
{
    FGuid CampaignId;
    FGuid RunId;
    FGuid OperationId;
    FGuid FindId;
    int64 Generation = 0;
    int32 Receipts = 0;
    int64 EnemyExperience = 0;
    int64 ObjectiveExperience = 0;
    uint64 RouteSignature = 0;
    FName ShapeId;
    int32 Seed = 0;

    FString Export() const
    {
        return FString::Printf(TEXT("%s|%s|%s|%s|%lld|%d|%lld|%lld|%llu|%s|%d"),
            *CampaignId.ToString(), *RunId.ToString(), *OperationId.ToString(), *FindId.ToString(), Generation, Receipts,
            EnemyExperience, ObjectiveExperience, RouteSignature, *ShapeId.ToString(), Seed);
    }

    bool Import(const FString& Line)
    {
        TArray<FString> Fields;
        Line.ParseIntoArray(Fields, TEXT("|"), false);
        if (Fields.Num() == 11)
        {
            ShapeId = FName(*Fields[9]);
            if (!LexTryParseString(RouteSignature, *Fields[8]) || !LexTryParseString(Seed, *Fields[10]))
            {
                return false;
            }
        }
        return (Fields.Num() == 8 || Fields.Num() == 11)
            && FGuid::Parse(Fields[0], CampaignId) && CampaignId.IsValid()
            && FGuid::Parse(Fields[1], RunId) && RunId.IsValid()
            && FGuid::Parse(Fields[2], OperationId) && OperationId.IsValid()
            && FGuid::Parse(Fields[3], FindId)
            && LexTryParseString(Generation, *Fields[4]) && Generation > 0
            && LexTryParseString(Receipts, *Fields[5]) && Receipts >= 0
            && LexTryParseString(EnemyExperience, *Fields[6]) && EnemyExperience >= 0
            && LexTryParseString(ObjectiveExperience, *Fields[7]) && ObjectiveExperience >= 0;
    }
};

class FReconnaissancePackageProbe
{
public:
    FReconnaissancePackageProbe(int32 InPhase, FString InEvidence, bool bInCapture, bool bInEarlyDelivery,
        bool bInExpectLegacyCheat, bool bInExpectAuthoredSurvey)
        : Phase(InPhase), Evidence(MoveTemp(InEvidence)), Deadline(FPlatformTime::Seconds() + 180.0), bCapture(bInCapture),
          bEarlyDelivery(bInEarlyDelivery), bExpectLegacyCheat(bInExpectLegacyCheat), bExpectAuthoredSurvey(bInExpectAuthoredSurvey),
          bCheatCheckpointWritten(InPhase == ResumeCheatPhase)
    {
    }

    bool ReadPriorWitness()
    {
        if (IFileManager::Get().FileExists(*WitnessPath(Phase)))
        {
            return false;
        }
        if (Phase == 0 || (Phase >= InspectFreshPhase && Phase != ResumeCheatPhase))
        {
            return true;
        }
        FString Line;
        return FFileHelper::LoadFileToString(Line, *WitnessPath(Phase - 1)) && Witness.Import(Line);
    }

    bool Tick()
    {
        if (FPlatformTime::Seconds() > Deadline)
        {
            return Fail(TEXT("TIMEOUT"));
        }
        for (const auto& Context : GEngine->GetWorldContexts())
        {
            auto* World = Context.World();
            if (!World || (World->WorldType != EWorldType::Game && World->WorldType != EWorldType::PIE)
                || !World->HasBegunPlay() || World->bIsTearingDown)
            {
                continue;
            }
            auto* Controller = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
            auto* Hero = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
            auto* Instance = World->GetGameInstance();
            auto* Save = Instance ? Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
            auto* Session = Instance ? Instance->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>() : nullptr;
            if (!Hero || !Save || !Session || !Save->GetCommittedCampaignState())
            {
                continue;
            }
            if (bInteractionDown)
            {
                bInteractionDown = false;
                if (!SendGameKey(*Controller, EKeys::E, IE_Released))
                {
                    return Fail(TEXT("INTERACTION_KEY_RELEASE_FAILED"));
                }
            }
            if (!Save->UsesIsolatedCampaignStorage() || Save->HasUncertainWrite())
            {
                return Fail(TEXT("CAMPAIGN_NOT_ISOLATED_OR_VERIFIED"));
            }
            const FString Map = UWorld::RemovePIEPrefix(World->GetPackage()->GetName());
            if (auto* Camp = Cast<AGirlSaviorCampPlayerController>(Controller))
            {
                return Map == CampMap
                    ? TickCamp(*World, *Camp, *Hero, *Save, *Session) : Fail(TEXT("UNEXPECTED_CAMP_MAP"));
            }
            if (Map != (Phase == 3 ? GatheringMap : GetExpectedSurveyMap()))
            {
                return Fail(FString::Printf(TEXT("UNEXPECTED_DESTINATION %s"), *Map));
            }
            TActorIterator<AGirlSaviorCombatEncounter> Receiver(World);
            auto* Route = Receiver ? Receiver->GetBoundExpeditionRoute() : nullptr;
            if (Route && Receiver->GetHero() == Hero && Session->IsExpeditionActive(*World, Receiver->GetCampRunId()))
            {
                return TickExpedition(*World, *Controller, *Hero, **Receiver, *Route, *Save, *Session);
            }
        }
        return true;
    }

private:
    const TCHAR* GetExpectedSurveyMap() const { return bExpectAuthoredSurvey ? AuthoredSurveyMap : GeneratedSurveyMap; }

    bool IsInspectingLockedTable() const { return Phase == InspectFreshPhase || Phase == InspectShelterPhase; }
    bool IsEndingWithoutUnlock() const { return Phase == RetreatPhase || Phase == DefeatPhase; }
    bool IsCheatCheck() const { return Phase == CheatRoundTripPhase || Phase == ResumeCheatPhase; }
    bool IsResumingCheat() const { return IsCheatCheck() && bCheatCheckpointWritten; }
    bool IsStartingSurvey() const
    {
        return Phase == 0 || IsEndingWithoutUnlock() || (Phase == CheatRoundTripPhase && !bCheatCheckpointWritten);
    }

    bool IsPistolOnlyCampaign(const FGirlSaviorCampaignState& State) const
    {
        const FName Starter = GirlSavior::Weapons::GetStarterWeaponId();
        return State.UnlockedWeaponIds.Num() == 1 && State.UnlockedWeaponIds.Contains(Starter)
            && State.ConfirmedLoadout.Slot1 == Starter && State.ConfirmedLoadout.Slot2.IsNone()
            && State.ConfirmedLoadout.Slot3.IsNone();
    }

    EGirlSaviorExpeditionEnding ExpectedEnding() const
    {
        if (Phase == DefeatPhase)
        {
            return EGirlSaviorExpeditionEnding::Defeated;
        }
        return Phase == RetreatPhase || bEarlyDelivery ? EGirlSaviorExpeditionEnding::EarlyExit : EGirlSaviorExpeditionEnding::FinalExit;
    }

    bool Fail(const FString& Detail) const
    {
        return FinishProbe(Phases[Phase], false, FString::Printf(TEXT("step=%d %s"), static_cast<int32>(Step), *Detail));
    }

    void Log(const FString& Detail) const
    {
        UE_LOG(LogReconnaissancePackageProbe, Display, TEXT("20C RECON STEP phase=%s %s"), *Phases[Phase], *Detail);
    }

    FString WitnessPath(int32 PhaseIndex) const
    {
        return Evidence / (Phases[PhaseIndex] + TEXT(".txt"));
    }

    bool CaptureDone(const TCHAR* Label)
    {
        if (!bCapture || CompletedCapture == Label)
        {
            return true;
        }
        const FString Path = Evidence / FString::Printf(TEXT("%s_%s.png"), *Phases[Phase], Label);
        if (PendingCapture != Label)
        {
            PendingCapture = Label;
            CaptureDeadline = FPlatformTime::Seconds() + 3.0;
            FScreenshotRequest::RequestScreenshot(Path, true, false, false, FIntRect(), true);
            return false;
        }
        const bool bSaved = IFileManager::Get().FileExists(*Path);
        if (!bSaved && FPlatformTime::Seconds() < CaptureDeadline)
        {
            return false;
        }
        CompletedCapture = Label;
        Log(FString::Printf(TEXT("CAPTURE %s %s"), bSaved ? TEXT("SAVED") : TEXT("UNAVAILABLE"), *Path));
        return true;
    }

    bool SaveWitnessAndExit()
    {
        const FString Line = Witness.Export();
        if (!FFileHelper::SaveStringToFile(Line, *WitnessPath(Phase), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
            &IFileManager::Get(), FILEWRITE_NoReplaceExisting))
        {
            return Fail(TEXT("CANNOT_WRITE_WITNESS"));
        }
        return FinishProbe(Phases[Phase], true, Line);
    }

    bool PressInteraction(AGirlSaviorPlayerController& Controller)
    {
        bInteractionDown = Controller.CanUseGameplayInput() && SendGameKey(Controller, EKeys::E, IE_Pressed);
        return bInteractionDown;
    }

    bool MatchCheckpoint(const FGirlSaviorExpeditionCheckpoint& Checkpoint, const UGirlSaviorCampaignSaveSubsystem& Save) const
    {
        const auto& Experience = Checkpoint.Experience.EarnedExperience;
        return Save.GetCampaignId() == Witness.CampaignId && Save.GetGeneration() == Witness.Generation
            && Checkpoint.RunId == Witness.RunId && Checkpoint.OperationId == Witness.OperationId
            && Experience.EnemyExperience == Witness.EnemyExperience && Experience.ObjectiveExperience == Witness.ObjectiveExperience
            && (bExpectAuthoredSurvey || Witness.RouteSignature != 0)
            && (Witness.RouteSignature == 0 || Checkpoint.Route.BindingSignature == Witness.RouteSignature)
            && Checkpoint.Route.Assembly.ShapeId == Witness.ShapeId && Checkpoint.Route.Assembly.Seed == Witness.Seed
            && (!Witness.FindId.IsValid() || Checkpoint.Reconnaissance.MakeRegionMapFind(Checkpoint.RunId).FindInstanceId == Witness.FindId);
    }

    bool VerifyReceipt(const FGirlSaviorExpeditionReceipt& Receipt) const
    {
        const auto& Report = Receipt.Report;
        const auto& Request = Report.Request;
        const bool bCompleted = Phase != RetreatPhase;
        const bool bDefeated = Phase == DefeatPhase;
        if (!Receipt.bHasFullReport || Receipt.RunId != Witness.RunId || Request.RunId != Witness.RunId
            || Receipt.MissionId != SurveyMission || Request.MissionId != SurveyMission
            || Report.NewlyUnlockedRegionId != (IsEndingWithoutUnlock() ? NAME_None : Borderland) || Request.Ending != ExpectedEnding()
            || Request.RunType != EGirlSaviorExpeditionResultRunType::Reconnaissance
            || Request.Objective != FGirlSaviorExpeditionObjectiveSnapshot{
                SurveyObjective, EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks, bCompleted, bCompleted ? 2 : 1, 2}
            || Request.Experience.EarnedExperience.EnemyExperience != Witness.EnemyExperience
            || Request.Experience.EarnedExperience.ObjectiveExperience != Witness.ObjectiveExperience
            || Request.BagRows.Num() != Report.RowResults.Num())
        {
            return false;
        }
        int32 RegionMapRows = 0;
        for (int32 Index = 0; Index < Request.BagRows.Num(); ++Index)
        {
            const auto& Row = Request.BagRows[Index];
            if (Row.Find.FindKind == EGirlSaviorRunFindKind::RegionMap)
            {
                const auto& Result = Report.RowResults[Index];
                if (Row.Find.FindInstanceId != Witness.FindId || Row.Find.DefinitionId != Borderland
                    || Row.DisplayName.IsEmptyOrWhitespace() || Result.bFindDelivered == bDefeated || Result.bFindLost != bDefeated)
                {
                    return false;
                }
                ++RegionMapRows;
            }
        }
        return RegionMapRows == (bCompleted ? 1 : 0);
    }

    bool TickCamp(UWorld& World, AGirlSaviorCampPlayerController& Camp, AGirlSaviorCharacter& Hero,
        UGirlSaviorCampaignSaveSubsystem& Save, UGirlSaviorExpeditionSessionSubsystem& Session)
    {
        const auto& State = *Save.GetCommittedCampaignState();
        const auto* Pending = Save.GetPendingExpeditionResult();
        const auto* Checkpoint = State.GetActiveExpeditionCheckpoint();
        const auto Page = Camp.GetCurrentPage();
        TActorIterator<AGirlSaviorExpeditionTable> Table(&World);
        if (!Table || !Table->GetCatalog() || !Table->GetCatalog()->ExpeditionCatalog
            || State.CampBuildings.ExpeditionTableLevel != (IsInspectingLockedTable() ? 1 : 2)
            || (IsInspectingLockedTable() && State.CampBuildings.LivingShelterLevel != (Phase == InspectShelterPhase ? 1 : 0)))
        {
            return Fail(TEXT("MISSING_SAVED_TABLE_OR_VERIFIED_TABLE_II_FIXTURE"));
        }
        if (IsCheatCheck() && !IsPistolOnlyCampaign(State))
        {
            return Fail(TEXT("CHEAT_TEST_EXPECTS_PISTOL_ONLY_CAMPAIGN"));
        }
        if (Step == EProbeStep::ReturnToCamp)
        {
            if (!Checkpoint || !MatchCheckpoint(*Checkpoint, Save))
            {
                return Fail(TEXT("CHECKPOINT_CHANGED_DURING_RETURN_TO_CAMP"));
            }
            Log(TEXT("RETURNED_TO_CAMP_WITH_CHECKPOINT"));
            Step = EProbeStep::Camp;
            bAtTable = false;
        }
        if (Step == EProbeStep::Arrival)
        {
            return Session.IsLaunchPendingFrom(World) || Fail(TEXT("DESTINATION_TRAVEL_DID_NOT_ADMIT"));
        }
        if (Step == EProbeStep::Report || (Phase == 3 && Step == EProbeStep::Camp))
        {
            if (Page != EGirlSaviorCampPage::Results)
            {
                return true;
            }
            const auto* Widget = Cast<UGirlSaviorExpeditionResultsWidget>(Camp.GetModalWidget());
            const auto& Regions = Table->GetCatalog()->ExpeditionCatalog->Regions;
            const auto* Region = Regions.FindByPredicate([](const auto& Item) { return Item.RegionId == Borderland; });
            const bool bUnlockExpected = !IsEndingWithoutUnlock();
            const int32 NewlySettled = Phase == 3 ? 0 : 1;
            if (!Pending || !Widget || !Widget->IsInViewport() || !Widget->HasRequiredControls() || !Region
                || !VerifyReceipt(*Pending) || Checkpoint || State.UnlockedRegionIds.Num() != (bUnlockExpected ? 1 : 0)
                || State.UnlockedRegionIds.Contains(Borderland) != bUnlockExpected || Save.GetCampaignId() != Witness.CampaignId
                || State.ExpeditionReceipts.Num() != Witness.Receipts + NewlySettled
                || Save.GetGeneration() != Witness.Generation + NewlySettled
                || ContainsVisibleText(Widget->GetWidgetFromName(TEXT("UnlocksPanel")), Region->DisplayName.ToString()) != bUnlockExpected
                || ContainsVisibleText(Widget->GetWidgetFromName(TEXT("FindRows")), TEXT("Карта региона")) != (Phase != RetreatPhase)
                || (Phase == DefeatPhase && !ContainsVisibleText(Widget->GetWidgetFromName(TEXT("FindRows")), TEXT("Карта потеряна."))))
            {
                return Fail(TEXT("COMMITTED_MAP_DELIVERY_OR_RENDERED_RESULTS_MISMATCH"));
            }
            if (!CaptureDone(TEXT("Report")))
            {
                return true;
            }
            Log(FString::Printf(TEXT("RESULT run=%s region=%s find=%s generation=%lld receipts=%d ending=%d"),
                *Pending->RunId.ToString(), bUnlockExpected ? *Region->DisplayName.ToString() : TEXT("locked"),
                *Witness.FindId.ToString(), Save.GetGeneration(), State.ExpeditionReceipts.Num(), static_cast<int32>(ExpectedEnding())));
            if (Phase == 2)
            {
                Witness.Generation = Save.GetGeneration();
                Witness.Receipts = State.ExpeditionReceipts.Num();
                return SaveWitnessAndExit();
            }
            if (IsEndingWithoutUnlock())
            {
                Witness.Generation = Save.GetGeneration();
                Witness.Receipts = State.ExpeditionReceipts.Num();
            }
            Step = EProbeStep::Acknowledged;
            return Click(Widget, TEXT("ReturnToCampButton")) || Fail(TEXT("RESULT_ACKNOWLEDGE_BUTTON_UNAVAILABLE"));
        }
        if (Page == EGirlSaviorCampPage::CampEntryStatus)
        {
            return SendEnter() || Fail(TEXT("CAMP_ENTRY_STATUS_KEY_FAILED"));
        }
        if (Step == EProbeStep::Camp || Step == EProbeStep::Acknowledged)
        {
            if (Page != EGirlSaviorCampPage::Walking)
            {
                return true;
            }
            if (Pending || (Phase != 3 && !State.UnlockedRegionIds.IsEmpty())
                || ((IsStartingSurvey() || IsInspectingLockedTable()) && Checkpoint) || ((Phase == 1 || Phase == 2 || IsResumingCheat())
                    && (!Checkpoint || !MatchCheckpoint(*Checkpoint, Save) || State.ExpeditionReceipts.Num() != Witness.Receipts))
                || (Phase == 3 && (Checkpoint || State.UnlockedRegionIds.Num() != 1 || !State.UnlockedRegionIds.Contains(Borderland)
                    || State.ExpeditionReceipts.Num() != Witness.Receipts || Save.GetGeneration() != Witness.Generation + 1)))
            {
                return Fail(TEXT("CAMP_ENTRY_BANK_MISMATCH"));
            }
            if (Step == EProbeStep::Acknowledged && IsEndingWithoutUnlock())
            {
                if (Save.GetCampaignId() != Witness.CampaignId || Save.GetGeneration() != Witness.Generation + 1
                    || State.ExpeditionReceipts.Num() != Witness.Receipts)
                {
                    return Fail(TEXT("RETREAT_OR_DEFEAT_ACKNOWLEDGEMENT_MISMATCH"));
                }
                Witness.Generation = Save.GetGeneration();
                return SaveWitnessAndExit();
            }
            if (IsStartingSurvey())
            {
                Witness.CampaignId = Save.GetCampaignId();
                Witness.Receipts = State.ExpeditionReceipts.Num();
            }
            Camp.SetAllowBackgroundViewportInputForTest(true);
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            if (!bAtTable)
            {
                bAtTable = StagePawn(Hero, Table->GetInteractionLocation());
                return bAtTable || Fail(TEXT("CANNOT_STAGE_AT_SAVED_TABLE"));
            }
            if (!Camp.CanUseGameplayInput() || Camp.GetDisplayedTarget() != *Table)
            {
                return true;
            }
            Step = EProbeStep::Table;
            return PressInteraction(Camp) || Fail(TEXT("TABLE_INTERACTION_KEY_FAILED"));
        }
        if ((Step != EProbeStep::Table && Step != EProbeStep::BorderlandMissions) || Page == EGirlSaviorCampPage::Walking)
        {
            return true;
        }
        const auto* Widget = Cast<UGirlSaviorCampPreparationWidget>(Camp.GetModalWidget());
        if (!Widget || !Widget->IsInViewport())
        {
            return Fail(TEXT("SAVED_TABLE_WIDGET_MISSING"));
        }
        if (Phase == 1 || Phase == 2 || IsResumingCheat())
        {
            if (Page != EGirlSaviorCampPage::ContinueExpedition || !Click(Widget, TEXT("ResumeCheckpoint")))
            {
                return Fail(TEXT("TABLE_CONTINUE_BUTTON_UNAVAILABLE"));
            }
            if (bExpectLegacyCheat)
            {
                if (Session.IsLaunchPendingFrom(World) || Camp.GetCurrentPage() != EGirlSaviorCampPage::ContinueExpedition
                    || !ContainsVisibleText(Widget, TEXT("ещё не получено")))
                {
                    return Fail(TEXT("LEGACY_CONTINUE_DID_NOT_REJECT_LOCKED_WEAPON"));
                }
                Log(TEXT("LEGACY_CONTINUE_REJECTED_LOCKED_WEAPON"));
                return SaveWitnessAndExit();
            }
        }
        else
        {
            if (Step == EProbeStep::Table)
            {
                if (Page != EGirlSaviorCampPage::Missions || Camp.GetSelectedExpeditionRegionId() != StartingRegion
                    || Widget->GetExpeditionCard(GatheringMission))
                {
                    return Fail(TEXT("STARTING_REGION_CARD_VIEW_MISMATCH"));
                }
                const auto* Survey = Widget->GetExpeditionCard(SurveyMission);
                if (IsInspectingLockedTable())
                {
                    const auto* RegionButton = Cast<UButton>(Widget->GetWidgetFromName(TEXT("MissionRegionButton")));
                    if (!Survey || Survey->GetCardView().Status != EGirlSaviorExpeditionCardStatus::Unavailable
                        || !Survey->GetCardView().StatusText.ToString().Contains(TEXT("Стол экспедиций II"))
                        || !RegionButton || RegionButton->GetIsEnabled() || !Click(Survey->GetActivationButton())
                        || Widget->GetSelectedExpeditionMissionId() != SurveyMission
                        || !Widget->GetConfigureButton() || Widget->GetConfigureButton()->GetIsEnabled()
                        || (Phase == InspectFreshPhase && (!State.RescuedHeroineIds.IsEmpty() || !State.ExpeditionReceipts.IsEmpty()
                            || !State.CampConstructionPurchaseReceipts.IsEmpty() || !State.Warehouse.IsEmpty())))
                    {
                        return Fail(TEXT("LOCKED_RECONNAISSANCE_CARD_NOT_INSPECTABLE_OR_LAUNCHABLE"));
                    }
                    return FinishProbe(Phases[Phase], true, FString::Printf(TEXT("table=1 shelter=%d campaign=%s generation=%lld"),
                        State.CampBuildings.LivingShelterLevel, *Save.GetCampaignId().ToString(), Save.GetGeneration()));
                }
                if (!Survey || Survey->GetCardView().Status != (IsStartingSurvey()
                    ? EGirlSaviorExpeditionCardStatus::Available : EGirlSaviorExpeditionCardStatus::Completed))
                {
                    return Fail(TEXT("SURVEY_CARD_STATUS_MISMATCH"));
                }
                if (Phase == 3)
                {
                    if (!Click(Widget, TEXT("MissionRegionButton")) || Camp.GetSelectedExpeditionRegionId() != Borderland)
                    {
                        return Fail(TEXT("BORDERLAND_REGION_BUTTON_FAILED"));
                    }
                    Step = EProbeStep::BorderlandMissions;
                    return true;
                }
            }
            if (Phase == 3 && (Camp.GetSelectedExpeditionRegionId() != Borderland || Widget->GetExpeditionCard(SurveyMission)))
            {
                return Fail(TEXT("BORDERLAND_CARD_VIEW_MISMATCH"));
            }
            if (Phase == 3 && !CaptureDone(TEXT("BorderlandTable")))
            {
                return true;
            }
            const FName Mission = Phase == 3 ? GatheringMission : SurveyMission;
            const auto* Chosen = Widget->GetExpeditionCard(Mission);
            if (!Chosen || Chosen->GetCardView().Status != EGirlSaviorExpeditionCardStatus::Available
                || !Click(Chosen->GetActivationButton()) || Widget->GetSelectedExpeditionMissionId() != Mission
                || !Click(Widget->GetConfigureButton()))
            {
                return Fail(TEXT("MISSION_CARD_OR_PREPARATION_BUTTON_FAILED"));
            }
            const auto* Preparation = Cast<UGirlSaviorCampPreparationWidget>(Camp.GetModalWidget());
            if (!Preparation || Camp.GetCurrentPage() != EGirlSaviorCampPage::Preparation || !Click(Preparation->GetLaunchButton()))
            {
                return Fail(TEXT("NORMAL_PREPARATION_LAUNCH_FAILED"));
            }
        }
        Step = EProbeStep::Arrival;
        return Session.IsLaunchPendingFrom(World) || Fail(TEXT("TABLE_TRAVEL_DID_NOT_START"));
    }

    bool VerifySurvey(const AGirlSaviorCharacter& Hero, const AGirlSaviorCombatEncounter& Encounter,
        const AGirlSaviorExpeditionRoute& Route, const AGirlSaviorCombatDoor& Gate,
        const FGirlSaviorExpeditionCheckpoint& Checkpoint, int32 Count) const
    {
        const bool bComplete = Count == 2;
        const auto& Fixed = Route.FixedReconnaissanceRoute;
        const auto& Experience = Checkpoint.Experience;
        const auto* SavedGate = Checkpoint.Route.Connections.FindByPredicate([](const auto& Item) { return Item.ConnectionId == SurveyGate; });
        const auto LiveExperience = Encounter.GetExperienceView();
        int64 TotalExperience = 0;
        const auto Objective = Route.DescribeObjective();
        const auto& Finds = Encounter.GetExpeditionLoot().GetBagState().IndividualFinds;
        const auto View = Route.GetInteractionView(Hero);
        if (!Checkpoint.IsStructurallyValid() || Checkpoint.RunId != Encounter.GetCampRunId()
            || Checkpoint.MissionId != SurveyMission || Checkpoint.DestinationMap.GetLongPackageName() != GetExpectedSurveyMap()
            || Checkpoint.Route.Assembly.Catalog.IsNull() != bExpectAuthoredSurvey || Checkpoint.Route.Assembly.bAuthoredFallback
            || Checkpoint.RunType != EGirlSaviorExpeditionResultRunType::Reconnaissance
            || Checkpoint.Reconnaissance.TargetRegionId != Borderland || Checkpoint.ReconnaissanceFinalGateId != SurveyGate
            || Objective != Checkpoint.Objective || Objective.ObjectiveId != SurveyObjective
            || Objective.Kind != EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks || Objective.CurrentCount != Count
            || Objective.TargetCount != 2 || Objective.bCompleted != bComplete || !SavedGate || SavedGate->bGateOpen != bComplete
            || Gate.IsOpen() != bComplete || !View.Objective.ToString().Contains(FString::Printf(TEXT("%d/2"), Count))
            || !Fixed.FirstLandmark->SurveyedMarker || Fixed.FirstLandmark->SurveyedMarker->IsHidden() != (Count == 0)
            || !Fixed.SecondLandmark->SurveyedMarker || Fixed.SecondLandmark->SurveyedMarker->IsHidden() == bComplete
            || (bComplete && View.NextStep.IsEmpty()) || Finds.Num() != (bComplete ? 1 : 0)
            || Finds != Checkpoint.Loot.Bag.IndividualFinds || !Experience.TryGetFinalExperience(bComplete, TotalExperience)
            || !LiveExperience || LiveExperience.GetValue() != Experience.Rules.ProjectHeroLevel(TotalExperience))
        {
            return false;
        }
        return Count == 0 || (Checkpoint.Marker.MarkerId == (bComplete ? Fixed.SecondLandmark->SourceId : Fixed.FirstLandmark->SourceId)
            && Checkpoint.Marker.RoomId == (bComplete ? Fixed.SecondLandmarkRoomId : Fixed.FirstLandmarkRoomId)
            && Checkpoint.Trigger == (bComplete ? EGirlSaviorExpeditionCheckpointTrigger::ObjectiveCompleted
                : EGirlSaviorExpeditionCheckpointTrigger::ReconnaissanceLandmarkActivated)
            && (!bComplete || Finds[0] == Checkpoint.Reconnaissance.MakeRegionMapFind(Checkpoint.RunId)));
    }

    bool VerifyCheatRestore(const AGirlSaviorCharacter& Hero, const FGirlSaviorExpeditionCheckpoint& Checkpoint,
        const FGirlSaviorCampaignState& State)
    {
        const auto* Fire = Hero.GetFireComponent();
        const auto& Saved = Checkpoint.Hero;
        const double Now = Hero.GetWorld()->GetTimeSeconds();
        const double Cooldown = Fire ? Fire->GetNextShotGameTime() - Now : 0.0;
        if (!IsPistolOnlyCampaign(State) || !Fire || Fire->GetActiveWeaponSlot() != 0
            || Fire->GetWeaponSlotId(0) != GirlSavior::Weapons::GetStarterWeaponId()
            || !Fire->GetWeaponSlotId(1).IsNone() || !Fire->GetWeaponSlotId(2).IsNone()
            || !Saved.WeaponSlots.IsValidIndex(Saved.ActiveWeaponSlot) || Cooldown <= 0.0
            || !FMath::IsNearlyEqual(Cooldown, Saved.WeaponSlots[Saved.ActiveWeaponSlot].FireCooldownSeconds, 0.025))
        {
            return Fail(FString::Printf(TEXT("RESTORED_CHEAT_KIT_OR_COOLDOWN_MISMATCH remaining=%.6f"), Cooldown));
        }
        Log(FString::Printf(TEXT("CHEAT_RESTORED progress=1/2 active=%d slots=%s/%s/%s cooldown=%.6f bank_active=%d"),
            Fire->GetActiveWeaponSlot(), *Fire->GetWeaponSlotId(0).ToString(), *Fire->GetWeaponSlotId(1).ToString(),
            *Fire->GetWeaponSlotId(2).ToString(), Cooldown, Saved.ActiveWeaponSlot));
        Step = EProbeStep::ResumeUnpaused;
        return SendEnter() || Fail(TEXT("CHECKPOINT_PAUSE_CONTINUE_KEY_FAILED"));
    }

    bool StageAuthorizedShot(AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero,
        AGirlSaviorExpeditionRoute& Route, const AGirlSaviorExpeditionInteractionPoint& Point)
    {
        auto* Fire = Hero.GetFireComponent();
        int32 SizeX = 0;
        int32 SizeY = 0;
        Controller.GetViewportSize(SizeX, SizeY);
        if (!Fire || Fire->GetActiveWeaponSlot() != 0 || Fire->GetWeaponSlotId(0) != GirlSavior::Weapons::GetStarterWeaponId()
            || !Fire->GetWeaponSlotId(1).IsNone() || !Fire->GetWeaponSlotId(2).IsNone() || SizeX <= 0 || SizeY <= 0
            || !StagePoint(Hero, Route, Point))
        {
            return Fail(TEXT("AUTHORIZED_KIT_OR_SHOT_FIXTURE_UNAVAILABLE"));
        }
        Controller.SetMouseLocation(SizeX * 3 / 4, SizeY / 2);
        Fire->SetFireButtonDown(true);
        Step = EProbeStep::GrantCheatWeapons;
        return true;
    }

    bool StageCheatCheckpoint(UWorld& World, AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero)
    {
        auto* Fire = Hero.GetFireComponent();
        const double DeadlineBeforeCheat = Fire->GetNextShotGameTime();
        if (DeadlineBeforeCheat <= World.GetTimeSeconds())
        {
            return true;
        }
        Fire->SetFireButtonDown(false);
        FOutputDeviceNull CommandOutput;
        if (!IConsoleManager::Get().ProcessUserConsoleInput(TEXT("sv_giveallweapon"), CommandOutput, &World)
            || Fire->GetWeaponSlotId(1) != Shotgun || Fire->GetWeaponSlotId(2) != AssaultRifle
            || !Fire->TrySelectWeaponSlot(1) || Fire->GetActiveWeaponSlot() != 1
            || Fire->GetNextShotGameTime() != DeadlineBeforeCheat)
        {
            return Fail(TEXT("CHEAT_COMMAND_DID_NOT_EQUIP_AND_SELECT_SHOTGUN"));
        }
        Log(FString::Printf(TEXT("CHEAT_EQUIPPED active=Shotgun authorized_shot_cooldown=%.6f"),
            DeadlineBeforeCheat - World.GetTimeSeconds()));
        Step = EProbeStep::CheckFirst;
        return PressInteraction(Controller) || Fail(TEXT("CHEAT_LANDMARK_KEY_FAILED"));
    }

    bool VerifyCheatWrite(const FGirlSaviorExpeditionCheckpoint& Checkpoint, const FGirlSaviorCampaignState& State)
    {
        const auto& Saved = Checkpoint.Hero;
        const int32 ExpectedActiveSlot = bExpectLegacyCheat ? 1 : 0;
        if (!IsPistolOnlyCampaign(State) || Saved.WeaponSlots.Num() != FGirlSaviorWeaponLoadout::SlotCount
            || Saved.ActiveWeaponSlot != ExpectedActiveSlot || Saved.WeaponSlots[0].WeaponId != GirlSavior::Weapons::GetStarterWeaponId()
            || Saved.WeaponSlots[1].WeaponId != (bExpectLegacyCheat ? Shotgun : NAME_None)
            || Saved.WeaponSlots[2].WeaponId != (bExpectLegacyCheat ? AssaultRifle : NAME_None)
            || Saved.WeaponSlots[ExpectedActiveSlot].FireCooldownSeconds <= 0.0)
        {
            return Fail(TEXT("CHEAT_CHECKPOINT_KIT_OR_COOLDOWN_MISMATCH"));
        }
        Log(FString::Printf(TEXT("CHEAT_CHECKPOINT progress=1/2 active=%d slots=%s/%s/%s cooldown=%.6f campaign_weapons=Pistol"),
            Saved.ActiveWeaponSlot, *Saved.WeaponSlots[0].WeaponId.ToString(), *Saved.WeaponSlots[1].WeaponId.ToString(),
            *Saved.WeaponSlots[2].WeaponId.ToString(), Saved.WeaponSlots[ExpectedActiveSlot].FireCooldownSeconds));
        Step = EProbeStep::PauseToKeepCheckpoint;
        return true;
    }

    bool TickExpedition(UWorld& World, AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero,
        AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route, UGirlSaviorCampaignSaveSubsystem& Save,
        UGirlSaviorExpeditionSessionSubsystem& Session)
    {
        if (Step == EProbeStep::Report || Step == EProbeStep::ReturnToCamp)
        {
            return true;
        }
        const auto& State = *Save.GetCommittedCampaignState();
        const auto* Checkpoint = State.GetActiveExpeditionCheckpoint();
        if (!Checkpoint || Session.GetVerifiedCheckpoint(World) != Checkpoint || Save.GetCampaignId() != Witness.CampaignId)
        {
            return Fail(TEXT("LIVE_RUN_HAS_NO_MATCHING_VERIFIED_BANK"));
        }
        if (Phase == 3)
        {
            const auto* Receipt = State.ExpeditionReceipts.FindByPredicate([this](const auto& Item) { return Item.RunId == Witness.RunId; });
            if (!Receipt || State.ExpeditionReceipts.Num() != Witness.Receipts || !State.UnlockedRegionIds.Contains(Borderland)
                || Save.GetPendingExpeditionResult() || Checkpoint->RunId == Witness.RunId || Route.MissionId != GatheringMission
                || Checkpoint->MissionId != GatheringMission || Checkpoint->DestinationMap.GetLongPackageName() != GatheringMap
                || Checkpoint->Route.Assembly.Catalog.IsNull() || Checkpoint->Route.Assembly.bAuthoredFallback
                || Checkpoint->RunType != EGirlSaviorExpeditionResultRunType::ResourceGathering
                || Checkpoint->Trigger != EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch
                || !Checkpoint->IsStructurallyValid() || Route.DescribeObjective().CurrentCount != 0 || !Route.GetEntryRoom()
                || !Route.GetEntryRoom()->ContainsPoint(Hero.GetActorLocation()) || !Controller.GetGameplayInputAvailable())
            {
                return Fail(TEXT("BORDERLAND_GATHERING_DID_NOT_REACH_PLAYABLE_SAVED_ENTRY"));
            }
            Log(FString::Printf(TEXT("GATHERING_ENTRY campaign=%s survey_run=%s gathering_run=%s map=%s generation=%lld"),
                *Witness.CampaignId.ToString(), *Witness.RunId.ToString(), *Checkpoint->RunId.ToString(), GatheringMap, Save.GetGeneration()));
            return SaveWitnessAndExit();
        }
        const auto& Fixed = Route.FixedReconnaissanceRoute;
        const auto* Connection = Fixed.Layout ? Fixed.Layout->Connections.FindByPredicate(
            [](const auto& Item) { return Item.ConnectionId == SurveyGate; }) : nullptr;
        const auto* Gate = Connection ? Cast<AGirlSaviorCombatDoor>(Connection->InsertActor.Get()) : nullptr;
        if (!Gate || !Fixed.FirstLandmark || !Fixed.SecondLandmark || !Route.EarlyExtraction || !Route.FinalExtraction
            || !State.UnlockedRegionIds.IsEmpty() || Save.GetPendingExpeditionResult() || State.ExpeditionReceipts.Num() != Witness.Receipts)
        {
            return Fail(TEXT("SAVED_ROUTE_BINDING_OR_PREMATURE_REGION_UNLOCK"));
        }

        if (Step == EProbeStep::Arrival)
        {
            const int32 Count = IsStartingSurvey() ? 0 : IsResumingCheat() ? 1 : Phase;
            if (!VerifySurvey(Hero, Encounter, Route, *Gate, *Checkpoint, Count))
            {
                return Fail(TEXT("ARRIVAL_SURVEY_STATE_MISMATCH"));
            }
            if (IsStartingSurvey())
            {
                if (Checkpoint->Trigger != EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch || World.IsPaused())
                {
                    return Fail(TEXT("FRESH_SURVEY_START_MISMATCH"));
                }
                Witness.RunId = Checkpoint->RunId;
                Witness.OperationId = Checkpoint->OperationId;
                Witness.Generation = Save.GetGeneration();
                Witness.RouteSignature = Checkpoint->Route.BindingSignature;
                Witness.ShapeId = Checkpoint->Route.Assembly.ShapeId;
                Witness.Seed = Checkpoint->Route.Assembly.Seed;
                TArray<FString> Rooms;
                for (const auto& Room : Checkpoint->Route.Rooms)
                {
                    Rooms.Add(FString::Printf(TEXT("%s/%s/%s"), *Room.RoomId.ToString(), *Room.VariantId.ToString(),
                        *Room.WaveProfile.GetAssetName()));
                }
                Log(FString::Printf(TEXT("SURVEY_ROUTE map=%s run=%s seed=%d shape=%s binding=%llu rooms=%s"),
                    GetExpectedSurveyMap(), *Witness.RunId.ToString(), Witness.Seed, *Witness.ShapeId.ToString(),
                    Witness.RouteSignature, *FString::Join(Rooms, TEXT(","))));
                const auto* Entry = Route.GetEntryRoom();
                if (!Entry || (Encounter.GetRunState() != EGirlSaviorRunState::Active
                    && !StageOutsideEntryShelter(Hero, Encounter, *Entry)))
                {
                    return Fail(TEXT("NO_CLEAR_UNPROTECTED_POSITION_IN_SAVED_ENTRY"));
                }
                Step = EProbeStep::LeavingEntryShelter;
                return true;
            }
            const auto* Spawn = Route.CheckpointLandmarks.Find(Checkpoint->Marker.MarkerId);
            if (!MatchCheckpoint(*Checkpoint, Save) || !World.IsPaused() || Controller.GetGameplayInputAvailable()
                || !Spawn || !Hero.GetActorLocation().Equals(Spawn->GetLocation(), 3.0))
            {
                return Fail(FString::Printf(TEXT("COLD_RESTORE_MISMATCH marker=%s pawn=%s"),
                    *Checkpoint->Marker.MarkerId.ToString(), *Hero.GetActorLocation().ToString()));
            }
            if (!PauseStarted.IsSet())
            {
                PauseStarted = FPlatformTime::Seconds();
                PausedWorldSeconds = World.GetTimeSeconds();
            }
            if (World.GetTimeSeconds() != PausedWorldSeconds)
            {
                return Fail(TEXT("WORLD_ADVANCED_BEFORE_RESUME_INPUT"));
            }
            if (FPlatformTime::Seconds() - PauseStarted.GetValue() < 0.4)
            {
                return true;
            }
            if (IsResumingCheat())
            {
                return VerifyCheatRestore(Hero, *Checkpoint, State);
            }
            Log(FString::Printf(TEXT("COLD_RESTORE run=%s marker=%s room=%s progress=%d/2 gate=%d map=%d enemy_xp=%lld objective_xp=%lld generation=%lld"),
                *Witness.RunId.ToString(), *Checkpoint->Marker.MarkerId.ToString(), *Checkpoint->Marker.RoomId.ToString(),
                Phase, Gate->IsOpen(), Phase == 2 ? 1 : 0, Witness.EnemyExperience, Witness.ObjectiveExperience, Save.GetGeneration()));
            Step = EProbeStep::ResumeUnpaused;
            return SendEnter() || Fail(TEXT("CHECKPOINT_PAUSE_CONTINUE_KEY_FAILED"));
        }
        Controller.SetAllowBackgroundViewportInputForTest(true);
        if (Step == EProbeStep::PauseToKeepCheckpoint)
        {
            if (!SendGameKey(Controller, EKeys::Escape, IE_Pressed) || !World.IsPaused())
            {
                return Fail(TEXT("CHECKPOINT_PAUSE_INPUT_FAILED"));
            }
            Step = EProbeStep::ConfirmCheckpointExit;
            return true;
        }
        if (Step == EProbeStep::ConfirmCheckpointExit)
        {
            TArray<UUserWidget*> PauseWidgets;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(&World, PauseWidgets, UGirlSaviorCampPauseMenuWidget::StaticClass(), true);
            if (PauseWidgets.Num() != 1 || !Click(PauseWidgets[0], TEXT("QuitButton"))
                || !ContainsVisibleText(PauseWidgets[0], TEXT("Вернуться в лагерь?"))
                || !Click(PauseWidgets[0], TEXT("QuitButton")) || !Session.IsReturnPendingFrom(World))
            {
                return Fail(TEXT("CHECKPOINT_RETURN_CONFIRMATION_FAILED"));
            }
            bCheatCheckpointWritten = true;
            Step = EProbeStep::ReturnToCamp;
            return true;
        }
        if (Step == EProbeStep::LeavingEntryShelter)
        {
            if (Encounter.GetRunState() == EGirlSaviorRunState::Active)
            {
                Log(FString::Printf(TEXT("LEFT_ENTRY_SHELTER run=%s pawn=%s"),
                    *Witness.RunId.ToString(), *Hero.GetActorLocation().ToString()));
                Step = EProbeStep::TestUnreadyLandmark;
            }
            return true;
        }
        if (Step == EProbeStep::ResumeUnpaused)
        {
            if (World.IsPaused() || !Controller.GetGameplayInputAvailable())
            {
                return true;
            }
            if (IsResumingCheat())
            {
                return SaveWitnessAndExit();
            }
            if (!CaptureDone(TEXT("RestoredLandmark")))
            {
                return true;
            }
            if (!StagePoint(Hero, Route, *Route.EarlyExtraction) || Route.GetInteractionView(Hero).Prompt.IsEmpty())
            {
                return Fail(TEXT("EARLY_EXTRACTION_NOT_AVAILABLE_AFTER_CONTINUE"));
            }
            const bool bFinalAvailable = Phase == 2;
            if (!StagePoint(Hero, Route, *Route.FinalExtraction)
                || Route.GetInteractionView(Hero).Prompt.IsEmpty() == bFinalAvailable)
            {
                return Fail(TEXT("FINAL_EXTRACTION_AVAILABILITY_MISMATCH"));
            }
            Log(FString::Printf(TEXT("EXIT_PROMPTS early=1 final=%d"), bFinalAvailable));
            Step = EProbeStep::TestDuplicate;
            return true;
        }
        if (!Controller.CanUseGameplayInput())
        {
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            return true;
        }
        switch (Step)
        {
        case EProbeStep::FireAuthorizedWeapon:
            return StageAuthorizedShot(Controller, Hero, Route, *Fixed.FirstLandmark);
        case EProbeStep::GrantCheatWeapons:
            return StageCheatCheckpoint(World, Controller, Hero);
        case EProbeStep::TestUnreadyLandmark:
        {
            const bool bInReach = StagePoint(Hero, Route, *Fixed.SecondLandmark);
            const auto View = Route.GetInteractionView(Hero);
            if (!bInReach || !View.Prompt.IsEmpty() || View.Status.IsEmpty() || !PressInteraction(Controller))
            {
                return Fail(FString::Printf(TEXT("OUT_OF_ORDER_LANDMARK_HINT_OR_KEY_MISSING reach=%d state=%d pawn=%s point=%s prompt=%s status=%s"),
                    bInReach, static_cast<int32>(Encounter.GetRunState()), *Hero.GetActorLocation().ToString(),
                    *Fixed.SecondLandmark->GetActorLocation().ToString(), *View.Prompt.ToString(), *View.Status.ToString()));
            }
            Step = EProbeStep::VerifyUnreadyLandmark;
            return true;
        }
        case EProbeStep::VerifyUnreadyLandmark:
            if (Checkpoint->OperationId != Witness.OperationId || !VerifySurvey(Hero, Encounter, Route, *Gate, *Checkpoint, 0))
            {
                return Fail(TEXT("OUT_OF_ORDER_INTERACTION_ADVANCED_SURVEY"));
            }
            Log(TEXT("OUT_OF_ORDER_REJECTED"));
            Step = IsCheatCheck() ? EProbeStep::FireAuthorizedWeapon : EProbeStep::TestFirst;
            return true;
        case EProbeStep::TestFirst:
        case EProbeStep::TestSecond:
        {
            const bool bFirst = Step == EProbeStep::TestFirst;
            const auto& Point = bFirst ? *Fixed.FirstLandmark : *Fixed.SecondLandmark;
            if (!StagePoint(Hero, Route, Point) || Route.GetInteractionView(Hero).Prompt.IsEmpty() || !PressInteraction(Controller))
            {
                return Fail(TEXT("AVAILABLE_LANDMARK_INTERACTION_FAILED"));
            }
            Step = bFirst ? EProbeStep::CheckFirst : EProbeStep::CheckSecond;
            return true;
        }
        case EProbeStep::CheckFirst:
        case EProbeStep::CheckSecond:
        {
            const int32 Count = Step == EProbeStep::CheckFirst ? 1 : 2;
            if (Checkpoint->Objective.CurrentCount != Count)
            {
                return true;
            }
            if (Checkpoint->RunId != Witness.RunId || Checkpoint->OperationId == Witness.OperationId
                || Save.GetGeneration() != Witness.Generation + 1 || !VerifySurvey(Hero, Encounter, Route, *Gate, *Checkpoint, Count))
            {
                return Fail(TEXT("VERIFIED_LANDMARK_DID_NOT_COMMIT_EXACTLY_ONCE"));
            }
            const auto& Xp = Checkpoint->Experience.EarnedExperience;
            Witness.OperationId = Checkpoint->OperationId;
            Witness.Generation = Save.GetGeneration();
            Witness.EnemyExperience = Xp.EnemyExperience;
            Witness.ObjectiveExperience = Xp.ObjectiveExperience;
            if (Count == 2)
            {
                Witness.FindId = Checkpoint->Loot.Bag.IndividualFinds[0].FindInstanceId;
            }
            Log(FString::Printf(TEXT("LANDMARK_COMMITTED run=%s marker=%s progress=%d/2 map=%s objective_xp=%lld"),
                *Witness.RunId.ToString(), *Checkpoint->Marker.MarkerId.ToString(), Count,
                *Witness.FindId.ToString(), Witness.ObjectiveExperience));
            if (IsCheatCheck())
            {
                return VerifyCheatWrite(*Checkpoint, State);
            }
            if (IsEndingWithoutUnlock())
            {
                Step = Phase == DefeatPhase && Count == 1 ? EProbeStep::TestSecond : EProbeStep::TestDuplicate;
                return true;
            }
            return SaveWitnessAndExit();
        }
        case EProbeStep::TestDuplicate:
            if (!StagePoint(Hero, Route, (Phase == 1 || Phase == RetreatPhase) ? *Fixed.FirstLandmark : *Fixed.SecondLandmark)
                || !Route.GetInteractionView(Hero).Prompt.IsEmpty() || !PressInteraction(Controller))
            {
                return Fail(TEXT("SURVEYED_LANDMARK_STILL_OFFERS_ACTIVATION"));
            }
            Step = EProbeStep::VerifyDuplicate;
            return true;
        case EProbeStep::VerifyDuplicate:
            if (!MatchCheckpoint(*Checkpoint, Save)
                || !VerifySurvey(Hero, Encounter, Route, *Gate, *Checkpoint, (Phase == 1 || Phase == RetreatPhase) ? 1 : 2))
            {
                return Fail(TEXT("DUPLICATE_INTERACTION_CHANGED_VERIFIED_STATE"));
            }
            Log(TEXT("DUPLICATE_REJECTED"));
            Step = Phase == 1 ? EProbeStep::TestSecond : EProbeStep::Extract;
            return true;
        case EProbeStep::Extract:
            {
                Step = EProbeStep::Report;
                if (Phase == DefeatPhase)
                {
                    FGirlSaviorDamageSpec Fatal;
                    Fatal.Magical = 100000.f;
                    Fatal.SourceFaction = EGirlSaviorFaction::Enemy;
                    Fatal.Delivery = EGirlSaviorDamageDelivery::FloorHazard;
                    Fatal.SourceId = TEXT("Reconnaissance.Probe.Defeat");
                    Fatal.Cause = FText::AsCultureInvariant(TEXT("Reconnaissance defeat fixture"));
                    return Hero.GetDamageReceiver()->ResolveDamage(Fatal).bKilled || Fail(TEXT("CONTROLLED_LETHAL_HIT_DID_NOT_DEFEAT_HERO"));
                }
                const auto& Exit = ExpectedEnding() == EGirlSaviorExpeditionEnding::EarlyExit ? *Route.EarlyExtraction : *Route.FinalExtraction;
                return (StagePoint(Hero, Route, Exit) && !Route.GetInteractionView(Hero).Prompt.IsEmpty() && PressInteraction(Controller))
                    || Fail(TEXT("EXTRACTION_INTERACTION_FAILED"));
            }
        default:
            return Fail(TEXT("UNEXPECTED_EXPEDITION_STEP"));
        }
    }

    int32 Phase;
    FString Evidence;
    double Deadline;
    EProbeStep Step = EProbeStep::Camp;
    bool bInteractionDown = false;
    bool bAtTable = false;
    bool bCapture;
    bool bEarlyDelivery;
    bool bExpectLegacyCheat;
    bool bExpectAuthoredSurvey;
    bool bCheatCheckpointWritten;
    FString PendingCapture;
    FString CompletedCapture;
    double CaptureDeadline = 0.0;
    TOptional<double> PauseStarted;
    double PausedWorldSeconds = 0.0;
    FProbeWitness Witness;
};

const FDelegateHandle StartReconnaissancePackageProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    FString PhaseName;
    if (IsRunningCommandlet() || !FParse::Value(CommandLine, TEXT("GirlSaviorReconnaissancePackageProbe="), PhaseName))
    {
        return;
    }
    FString ProfileText;
    FString UserDir;
    FGuid Profile;
    const int32 Phase = Phases.IndexOfByKey(PhaseName);
    if (Phase == INDEX_NONE || FParse::Param(CommandLine, TEXT("GirlSaviorWeaponPlaytest"))
        || !FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), ProfileText)
        || !FGuid::ParseExact(ProfileText, EGuidFormats::Digits, Profile) || !Profile.IsValid()
        || !FParse::Value(CommandLine, TEXT("UserDir="), UserDir) || UserDir.IsEmpty() || FPaths::IsRelative(UserDir))
    {
        FinishProbe(PhaseName, false, TEXT("REQUIRES_PHASE_ABSOLUTE_USERDIR_AND_ISOLATED_DIGITS_GUID_PROFILE"));
        return;
    }
    FString ActualUserDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir());
    FPaths::NormalizeDirectoryName(ActualUserDir);
    FPaths::NormalizeDirectoryName(UserDir);
    if (!FPaths::IsSamePath(ActualUserDir, UserDir)
        || FPaths::IsSamePath(ActualUserDir, FPaths::ConvertRelativePathToFull(FPaths::ProjectDir())))
    {
        FinishProbe(PhaseName, false, TEXT("USERDIR_OVERRIDE_NOT_APPLIED"));
        return;
    }
    const FString Evidence = ActualUserDir / TEXT("ReconnaissanceProbe");
    const auto Probe = MakeShared<FReconnaissancePackageProbe>(Phase, Evidence,
        FParse::Param(CommandLine, TEXT("GirlSaviorReconnaissanceCapture")),
        FParse::Param(CommandLine, TEXT("GirlSaviorReconnaissanceEarlyDelivery")),
        FParse::Param(CommandLine, TEXT("GirlSaviorReconnaissanceExpectLegacyCheat")),
        FParse::Param(CommandLine, TEXT("GirlSaviorReconnaissanceExpectAuthoredSurvey"))
            || FParse::Param(CommandLine, TEXT("GirlSaviorReconnaissanceExpectLegacyCheat")));
    if (!IFileManager::Get().MakeDirectory(*Evidence, true) || !Probe->ReadPriorWitness())
    {
        FinishProbe(PhaseName, false, TEXT("WITNESS_MISSING_INVALID_OR_ALREADY_EXISTS"));
        return;
    }
    UE_LOG(LogReconnaissancePackageProbe, Display, TEXT("20C RECON BEGIN phase=%s profile=%s saved=%s staging=copied_TableII_and_pawn_positions input=mapped_E_and_UMG"),
        *PhaseName, *Profile.ToString(EGuidFormats::Digits), *FPaths::ProjectSavedDir());
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
});
}

#endif
