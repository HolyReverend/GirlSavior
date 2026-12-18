#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR

#include "Camera/PlayerCameraManager.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampUpgradeStation.h"
#include "Camp/CampObjects.h"
#include "Camp/GirlSaviorCampPlatform.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Camp/GirlSaviorLivingShelterSite.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Components/CapsuleComponent.h"
#include "Components/PanelWidget.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionTransitionSubsystem.h"
#include "Expeditions/Passages/GirlSaviorPassageProbeInput.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogCamp70Walk, Log, All);

namespace
{
bool FinishCampWalk(bool bPass, const FString& Reason)
{
    UE_LOG(LogCamp70Walk, Display, TEXT("CAMP70 RESULT %s %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Reason);
    FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1, TEXT("Camp70Walk"));
    return false;
}

void TapCampKey(const FKey& Key)
{
    auto& Slate = FSlateApplication::Get();
    const FKeyEvent Event(Key, Slate.GetModifierKeys(), Slate.GetUserIndexForKeyboard(), false, 0, 0);
    Slate.ProcessKeyDownEvent(Event);
    Slate.ProcessKeyUpEvent(Event);
}

bool CreateDevelopedCamp(UWorld& World, UGirlSaviorCampaignSaveSubsystem& Save, bool bAllWeapons)
{
    const TActorIterator<AGirlSaviorExpeditionTable> Table(&World);
    const auto* Catalog = Table ? Table->GetCatalog() : nullptr;
    if (!Catalog || !Catalog->WeaponTable) return FinishCampWalk(false, TEXT("fixture catalog missing"));
    const FGuid Campaign = Save.GetCampaignId();
    const FName HeroineIds[] = { TEXT("Ida"), TEXT("Liora"), TEXT("Saira") };
    using ECommit = EGirlSaviorCampaignCommitResult;
    FText Error;
    if (Save.TryCommitHeroineRescues(*Catalog->WeaponTable, Campaign, HeroineIds, Error) != ECommit::Applied)
        return FinishCampWalk(false, TEXT("fixture roster: ") + Error.ToString());

    const auto Offers = GirlSavior::CampConstruction::GetCampConstructionOffers();
    FGirlSaviorExpeditionReceipt Supply;
    Supply.RunId = FGuid::NewGuid();
    Supply.MissionId = TEXT("ResourceGathering.Weapon");
    Supply.Outcome = EGirlSaviorExpeditionOutcome::Extracted;
    TSet<FName> MaterialIds;
    for (const auto& Offer : Offers)
    {
        for (const auto& Cost : Offer.Cost)
        {
            Supply.ResourceCredits.FindOrAdd(Cost.MaterialId) += Cost.Count;
            MaterialIds.Add(Cost.MaterialId);
        }
    }
    if (Save.TryCommitLegacyExpeditionCredits(*Catalog->WeaponTable, Campaign, Supply, MaterialIds, Error) != ECommit::Applied)
        return FinishCampWalk(false, TEXT("fixture supplies: ") + Error.ToString());
    if (FParse::Param(FCommandLine::Get(), TEXT("Camp74Supplies")))
        return FinishCampWalk(true, TEXT("rescues and building supplies committed before construction"));
    for (const auto& Offer : Offers)
    {
        const FGirlSaviorCampConstructionPurchaseRequest Request{
            Campaign, FGuid::NewGuid(), Offer.Building, Offer.RequiredCurrentLevel, Offer.TargetLevel, Offer.Cost};
        if (Save.TryCommitCampConstructionPurchase(*Catalog, Request, Error) != ECommit::Applied)
            return FinishCampWalk(false, TEXT("fixture construction: ") + Error.ToString());
    }
    if (bAllWeapons)
    {
        if (Save.TryCommitLegacyExtractedWeapon(*Catalog->WeaponTable, Campaign, FGuid::NewGuid(),
                TEXT("WeaponSearch.Shotgun"), TEXT("Shotgun"), Error) != ECommit::Applied
            || Save.TryCommitLegacyExtractedWeapon(*Catalog->WeaponTable, Campaign, FGuid::NewGuid(),
                TEXT("WeaponSearch.AssaultRifle"), TEXT("AssaultRifle"), Error) != ECommit::Applied)
            return FinishCampWalk(false, TEXT("fixture weapon progress: ") + Error.ToString());
    }
    return FinishCampWalk(true, FString::Printf(TEXT("developed fixture committed generation=%lld"), Save.GetGeneration()));
}

bool VerifyCampModels(UWorld& World, bool bBuilt)
{
    const TActorIterator<AGirlSaviorExpeditionTable> Table(&World);
    if (!Table || !Table->HasConstructionPresentation()) return false;
    const auto* Shelter = Table->GetLivingShelterSite();
    auto CheckGroup = [](const AActor& Owner, FName Group, bool bShow)
    {
        const auto Parts = Owner.GetComponentsByTag(UProceduralMeshComponent::StaticClass(), Group);
        for (auto* Component : Parts)
        {
            const auto* Mesh = CastChecked<UProceduralMeshComponent>(Component);
            const auto* Material = Mesh->GetMaterial(0);
            if (const auto* Dynamic = Cast<UMaterialInstanceDynamic>(Material)) Material = Dynamic->Parent;
            if ((Mesh->IsVisible() && !Mesh->bHiddenInGame) != bShow || Mesh->IsCollisionEnabled()
                || !Material || !Material->GetName().StartsWith(TEXT("MI_"))) return false;
        }
        return !Parts.IsEmpty();
    };
    bool bFire = false, bBench = false;
    for (TActorIterator<AGirlSaviorCampUpgradeStation> It(&World); It; ++It)
    {
        if (It->GetStation() == EGirlSaviorCampProgressionStation::Campfire)
            bFire = CheckGroup(**It, TEXT("CampHearth.Stone"), true)
                && It->GetComponentsByTag(UPrimitiveComponent::StaticClass(), TEXT("CampHearth.Flame")).Num() == 1;
        else bBench = CampObjects::HasParts(**It, TEXT("CampFurnitureBase"), 2)
            && CheckGroup(**It, TEXT("CampFurnitureBase"), true);
    }
    const auto* Blocker = Shelter->FindComponentByClass<UBoxComponent>();
    return bFire && bBench && Blocker && Blocker->IsCollisionEnabled() == bBuilt
        && CheckGroup(**Table, TEXT("CampFurnitureBase"), true) && CheckGroup(**Table, TEXT("CampSurvey"), bBuilt)
        && CheckGroup(*Shelter, TEXT("CampBuilt"), bBuilt) && CheckGroup(*Shelter, TEXT("CampPlot"), !bBuilt);
}

struct FCampStop
{
    FVector2D Local;
    FName Target = NAME_None;
    EGirlSaviorCampPage Page = EGirlSaviorCampPage::Walking;
    FString Capture;
    FName EntranceMission = NAME_None;
    TOptional<bool> ExpectedGateOpen;
};

class FCampWalk
{
public:
    bool Tick();

private:
    bool Advance(UWorld& World, AGirlSaviorCampPlayerController& Camp, AGirlSaviorCharacter& Pawn,
        UGirlSaviorExpeditionTransitionSubsystem& Transition, UGirlSaviorCampaignSaveSubsystem& Save);
    bool Walk(AGirlSaviorCampPlayerController& Camp, AGirlSaviorCharacter& Pawn, const FVector& Target);
    bool Observe(const FString& Label);
    void MakeStops(int32 Pass);
    void MakeGateRegressionStops(int32 Leg);
    bool CheckGateRegressionFrame(const AGirlSaviorCampPlayerController& Camp,
        const UGirlSaviorExpeditionTransitionSubsystem& Transition, const FVector& Position);

    enum class EPhase { Start, Visit, Outbound, Inbound };
    EPhase Phase = EPhase::Start;
    const bool bDeveloped = FParse::Param(FCommandLine::Get(), TEXT("Camp70Developed"));
    const bool bBuy = FParse::Param(FCommandLine::Get(), TEXT("Camp74Buy"));
    const bool bExport = FParse::Param(FCommandLine::Get(), TEXT("Camp70ExportDeveloped"));
    const bool bAllWeapons = FParse::Param(FCommandLine::Get(), TEXT("CampPathsAllWeapons"));
    const bool bGateRegression = FParse::Param(FCommandLine::Get(), TEXT("CampPathsGateRegression"));
    FName WeaponMission() const { return bAllWeapons ? TEXT("ResourceGathering.Weapon") : TEXT("WeaponSearch.Shotgun"); }
    FName RescueMission() const { return bDeveloped ? TEXT("Rescue.Saira") : TEXT("Rescue.Liora"); }
    const double StartedAt = FPlatformTime::Seconds();
    double ReadyAt = 0.;
    double LogAt = 0.;
    double StuckSince = 0.;
    FVector LastPosition = FVector::ZeroVector;
    FVector CampOrigin = FVector::ZeroVector;
    int32 BaseReturns = 0;
    int64 BaseGeneration = 0;
    int32 Pass = 0;
    int32 StopIndex = 0;
    bool bMenuPressed = false;
    bool bSettled = false;
    bool bPressedE = false;
    bool bCrossedThreshold = false;
    double GateCheckStartedAt = 0.;
    double GateOpenSince = 0.;
    int32 LeftArchSamples = 0;
    int32 RightArchSamples = 0;
    double MaxInnerArchCameraLagCm = 0.;
    TWeakObjectPtr<UProceduralMeshComponent> WallGeometry;
    bool bSawPartialArchFade[2] = {};
    FString Requested;
    TArray<FCampStop> Stops;
};

void FCampWalk::MakeStops(int32 Leg)
{
    if (bGateRegression)
    {
        MakeGateRegressionStops(Leg);
        return;
    }

    const auto Progression = EGirlSaviorCampPage::Progression;
    const auto Heroine = EGirlSaviorCampPage::Heroine;
    Stops.Reset();
    if (Leg > 0)
    {
        Stops.Add({{0, 2100}, NAME_None, EGirlSaviorCampPage::Walking, TEXT("02-Arrival-from-annex")});
        Stops.Add({{0, 1000}, NAME_None, EGirlSaviorCampPage::Walking, TEXT("03-Arrival-at-platform")});
        // Keep clear of the bench and of Ida's collision in the developed Camp.
        Stops.Add({{0, 410}});
    }
    Stops.Append({
        {{-565, 245}},
        {{-565, -150}},
        {{-480, -280}, TEXT("ExpeditionTable"), EGirlSaviorCampPage::Missions},
        {{-565, -150}},
        {{-565, 310}, TEXT("Camp.Workshop.Upgrades"), Progression},
    });
    if (bDeveloped) Stops.Add({{-280, 280}, TEXT("Ida"), Heroine});
    Stops.Append({
        {{-560, 210}},
        {{-405, -140}},
        {{-130, -120}, TEXT("Camp.Campfire.Upgrades"), Progression},
    });
    if (bDeveloped)
    {
        Stops.Append({
            {{-140, -420}, TEXT("Liora"), Heroine},
            {{205, -330}, TEXT("Saira"), Heroine},
        });
    }
    Stops.Append({{{410, -190}, NAME_None, EGirlSaviorCampPage::Walking,
        Leg == 0 ? TEXT("Spawn-Plot") : TEXT("Returned-Plot")}, {{740, -150}}});
    if (bDeveloped && !Leg)
        Stops.Add({{704, -266}, NAME_None, EGirlSaviorCampPage::Walking, TEXT("Behind-Sail")});
    Stops.Add({{850, 0}});
    if (Leg == 0)
    {
        Stops.Append({
            {{1200, 0}, NAME_None, EGirlSaviorCampPage::Walking, TEXT("04-Left-arch")},
            {{2100, 0}, NAME_None, EGirlSaviorCampPage::Walking, TEXT("05-Left-annex")},
            {{2740, 0}, NAME_None, EGirlSaviorCampPage::Walking, TEXT("06-Rescue"), RescueMission()},
            {{2100, 0}},
            {{2100, 640}, NAME_None, EGirlSaviorCampPage::Walking, TEXT("07-Hunt"), TEXT("Hunt.Stonebreaker")},
            {{2100, 0}},
            {{850, 0}}
        });
    }
    Stops.Append({
        {{850, 650}},
        {{0, 650}},
        {{0, 1200}, NAME_None, EGirlSaviorCampPage::Walking, Leg == 0 ? TEXT("08-Right-arch") : TEXT("")},
        {{0, 2100}, NAME_None, EGirlSaviorCampPage::Walking, Leg == 0 ? TEXT("09-Right-annex") : TEXT("")}
    });
    if (Leg == 0)
    {
        Stops.Append({
            {{0, 2740}, NAME_None, EGirlSaviorCampPage::Walking, TEXT("10-Recon"), TEXT("Reconnaissance.Borderland")},
            {{0, 2100}},
            {{640, 2100}, NAME_None, EGirlSaviorCampPage::Walking,
                bAllWeapons ? TEXT("11-Gathering") : TEXT("11-Weapon"), WeaponMission()}
        });
    }
}

void FCampWalk::MakeGateRegressionStops(int32 Leg)
{
    const auto Walking = EGirlSaviorCampPage::Walking;
    const FName ReconMission(TEXT("Reconnaissance.Borderland"));
    Stops.Reset();
    if (Leg == 0)
    {
        Stops.Append({
            {{825, 245}},
            {{825, 0}},
            {{1255, 0}, NAME_None, Walking, TEXT("Gate-LeftInnerArch")},
            {{1410, 0}},
            {{825, 0}},
            {{825, 650}},
            {{0, 650}},
            {{0, 1255}, NAME_None, Walking, TEXT("Gate-RightInnerArch")},
            {{0, 2100}},
            {{650, 2100}, NAME_None, Walking, TEXT("Gate-WeaponBeforeReturn"), WeaponMission(), true}
        });
        return;
    }

    // The weapon entrance is the left opening in the right annex. After reversing through that
    // gallery, run directly across the annex to the right opening and keep alternating.
    for (int32 Cycle = 1; Cycle <= 3; ++Cycle)
    {
        Stops.Add({{0, 2750}, NAME_None, Walking, FString::Printf(TEXT("Gate-%d-Recon"), Cycle),
            ReconMission, bDeveloped});
        Stops.Add({{650, 2100}, NAME_None, Walking, FString::Printf(TEXT("Gate-%d-Weapon"), Cycle),
            WeaponMission(), true});
    }
}

bool FCampWalk::CheckGateRegressionFrame(const AGirlSaviorCampPlayerController& Camp,
    const UGirlSaviorExpeditionTransitionSubsystem& Transition, const FVector& Position)
{
    const auto& Path = Transition.GetPassagePath();
    const FVector Entry = Path.Camp.TransformPosition({1100., Path.LaneY, 0.});
    const bool bAtRecon = Entry.Equals(CampOrigin + FVector(0., 3000., 0.), 2.);
    if (!bDeveloped && bAtRecon && (Transition.IsGateOpen(0) || Transition.IsGateMoving(0)))
    {
        return FinishCampWalk(false, FString::Printf(TEXT("locked Recon gate opened or moved at %s after %d returns"),
            *Position.ToCompactString(), Transition.GetReturnCount() - BaseReturns));
    }

    const FVector Local = Position - CampOrigin;
    const bool bAtLeftArch = FMath::Abs(Local.X - 1200.) <= 100. && FMath::Abs(Local.Y) <= 80.;
    const bool bAtRightArch = FMath::Abs(Local.Y - 1200.) <= 100. && FMath::Abs(Local.X) <= 80.;
    if (bAtLeftArch || bAtRightArch)
    {
        const APlayerCameraManager* Camera = Camp.PlayerCameraManager;
        if (!Camera) return FinishCampWalk(false, TEXT("missing Camp camera at inner arch"));
        const FVector ViewPoint = Camera->GetCameraLocation();
        const FVector Forward = Camera->GetCameraRotation().Vector();
        if (Forward.Z >= -.1) return FinishCampWalk(false, TEXT("invalid Camp camera angle"));

        // Intersect the viewing ray with the pawn's height to recover the follow pivot
        // independently of the camera's zoom distance.
        const FVector Pivot = ViewPoint + Forward * ((Position.Z - ViewPoint.Z) / Forward.Z);
        const double Lag = FVector::Dist2D(Pivot, Position);
        MaxInnerArchCameraLagCm = FMath::Max(MaxInnerArchCameraLagCm, Lag);
        LeftArchSamples += int32(bAtLeftArch);
        RightArchSamples += int32(bAtRightArch);
        if (Lag > 150.)
        {
            return FinishCampWalk(false, FString::Printf(TEXT("camera clipped to an inner wall at %s, lag %.1f cm"),
                *Local.ToCompactString(), Lag));
        }

        const int32 ArchIndex = bAtLeftArch ? 0 : 1;
        const auto* Material = WallGeometry.IsValid() ? WallGeometry->GetMaterial(ArchIndex + 1) : nullptr;
        float Fade = 0.;
        if (!Material || !Material->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("ForegroundFade")), Fade))
            return FinishCampWalk(false, TEXT("missing Camp wall fade parameter"));
        bSawPartialArchFade[ArchIndex] |= Fade > .05f && Fade < .95f;
    }
    return true;
}

bool FCampWalk::Observe(const FString& Label)
{
    const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("CampPaths"));
    const FString File = Directory / (Label + TEXT(".png"));
    if (Requested != Label)
    {
        Requested = Label;
        ReadyAt = FPlatformTime::Seconds() + .6;
        return false;
    }
    if (FPlatformTime::Seconds() < ReadyAt || FScreenshotRequest::IsScreenshotRequested()) return false;
    if (!IFileManager::Get().FileExists(*File))
    {
        IFileManager::Get().MakeDirectory(*Directory, true);
        FScreenshotRequest::RequestScreenshot(File, true, false);
        return false;
    }
    return true;
}

bool FCampWalk::Walk(AGirlSaviorCampPlayerController& Camp, AGirlSaviorCharacter& Pawn, const FVector& Target)
{
    const double Now = FPlatformTime::Seconds();
    const FVector Position = Pawn.GetActorLocation();
    if (StuckSince == 0. || FVector::DistSquared2D(LastPosition, Position) >= FMath::Square(25.))
    {
        LastPosition = Position;
        StuckSince = Now;
    }
    if (Now - StuckSince > 4.)
    {
        return FinishCampWalk(false, FString::Printf(TEXT("blocked at %s heading to %s phase=%d stop=%d"),
            *Position.ToCompactString(), *Target.ToCompactString(), int32(Phase), StopIndex));
    }
    return GirlSavior::Passage::Probe::MoveAlong(Camp, Position, Target) || FinishCampWalk(false, TEXT("move binding"));
}

bool FCampWalk::Tick()
{
    if (FPlatformTime::Seconds() > StartedAt + 165.)
        return FinishCampWalk(false, FString::Printf(TEXT("watchdog phase=%d stop=%d"), int32(Phase), StopIndex));
    if (!GEngine || !FSlateApplication::IsInitialized()) return true;
    for (const auto& Context : GEngine->GetWorldContexts())
    {
        auto* World = Context.World();
        if (!World || !World->IsGameWorld() || !World->HasBegunPlay() || World->bIsTearingDown) continue;
        if (World->GetName().EndsWith(TEXT("MainMenu")))
        {
            if (!bMenuPressed && World->GetTimeSeconds() > 1.)
            {
                bMenuPressed = true;
                TapCampKey(EKeys::Enter);
            }
            continue;
        }
        if (!World->GetName().EndsWith(TEXT("SeamlessWorld"))) return FinishCampWalk(false, TEXT("unexpected game map"));
        auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
        auto* Pawn = Camp ? Cast<AGirlSaviorCharacter>(Camp->GetPawn()) : nullptr;
        auto* Transition = World->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
        auto* Instance = World->GetGameInstance();
        auto* Save = Instance ? Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
        if (Pawn && Transition && Save && Save->GetCommittedCampaignState())
            return Advance(*World, *Camp, *Pawn, *Transition, *Save);
    }
    return true;
}

bool FCampWalk::Advance(UWorld& World, AGirlSaviorCampPlayerController& Camp, AGirlSaviorCharacter& Pawn,
    UGirlSaviorExpeditionTransitionSubsystem& Transition, UGirlSaviorCampaignSaveSubsystem& Save)
{
    if (!bMenuPressed || !Save.UsesIsolatedCampaignStorage()) return FinishCampWalk(false, TEXT("menu or profile bypassed"));
    if (Transition.HasLiveFailure()) return FinishCampWalk(false, TEXT("passage streaming failure"));
    if (Camp.GetCurrentPage() == EGirlSaviorCampPage::CampEntryStatus)
    {
        TapCampKey(EKeys::Enter);
        return true;
    }
    const auto& State = *Save.GetCommittedCampaignState();
    const FVector Position = Pawn.GetActorLocation();
    const double Now = FPlatformTime::Seconds();
    if (Now >= LogAt)
    {
        UE_LOG(LogCamp70Walk, Display, TEXT("phase=%d pass=%d stop=%d position=%s returns=%d page=%d"),
            int32(Phase), Pass, StopIndex, *Position.ToCompactString(), Transition.GetReturnCount(),
            int32(Camp.GetCurrentPage()));
        LogAt = Now + 1.;
    }
    if (Phase == EPhase::Start)
    {
        if (FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")))
            Camp.SetAllowBackgroundViewportInputForTest(true);
        if (Camp.GetCurrentPage() == EGirlSaviorCampPage::Walking && !Camp.CanUseGameplayInput())
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
        if (!Transition.IsCampReady() || !Camp.CanUseGameplayInput() || !Pawn.GetCharacterMovement()->IsMovingOnGround())
            return true;
        const auto* Cap = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
        if (!Cap || Cap->GetInt() != 120) return FinishCampWalk(false, TEXT("120 FPS cap missing"));
        const auto& Levels = State.CampBuildings;
        const bool bAlreadyBuilt = bDeveloped && !bBuy;
        if (Levels.ExpeditionTableLevel != (bAlreadyBuilt ? 2 : 1) || Levels.LivingShelterLevel != (bAlreadyBuilt ? 1 : 0))
            return FinishCampWalk(false, TEXT("wrong fixture construction levels"));
        if (bExport) UE_LOG(LogCamp70Walk, Display, TEXT("export capFPS=%d"), Cap->GetInt());
        if (bExport) return CreateDevelopedCamp(World, Save, bAllWeapons);
        if (State.UnlockedWeaponIds.Contains(TEXT("Shotgun")) != bAllWeapons
            || State.UnlockedWeaponIds.Contains(TEXT("AssaultRifle")) != bAllWeapons)
            return FinishCampWalk(false, TEXT("wrong fixture weapon progress"));
        if (!Observe(TEXT("01-Spawn"))) return true;
        const AGirlSaviorExpeditionTable* Table = nullptr;
        TSet<FName> Enabled;
        for (TActorIterator<AGirlSaviorCampInteractable> It(&World); It; ++It)
        {
            if (const auto* Candidate = Cast<AGirlSaviorExpeditionTable>(*It)) Table = Candidate;
            if (It->IsInteractionEnabled()) Enabled.Add(It->GetInteractionId());
        }
        MakeStops(Pass);
        if (!bGateRegression)
        {
            for (const auto& Item : Stops) if (!Item.Target.IsNone() && Enabled.Remove(Item.Target) != 1)
                return FinishCampWalk(false, FString::Printf(TEXT("target disabled: %s"), *Item.Target.ToString()));
            if (!Enabled.IsEmpty()) return FinishCampWalk(false, TEXT("unvisited enabled targets"));
        }
        if (!Table || !VerifyCampModels(World, bAlreadyBuilt)
            || Table->GetPresentedTableLevel() != Levels.ExpeditionTableLevel
            || Table->GetLivingShelterSite()->GetPresentedShelterLevel() != Levels.LivingShelterLevel)
            return FinishCampWalk(false, TEXT("plot presentation disagrees with saved building levels"));
        int32 DoorCount = 0;
        for (TActorIterator<AGirlSaviorExpeditionEntrance> It(&World); It; ++It) ++DoorCount;
        if (DoorCount != 4) return FinishCampWalk(false, TEXT("wrong number of entrances"));
        if (bGateRegression)
        {
            const TActorIterator<AGirlSaviorCampPlatform> Platform(&World);
            if (!Platform) return FinishCampWalk(false, TEXT("missing Camp wall geometry owner"));
            const TInlineComponentArray<UProceduralMeshComponent*> Meshes(*Platform);
            for (auto* Mesh : Meshes)
                if (Mesh->GetFName() == TEXT("Ruins")) WallGeometry = Mesh;
        }
        CampOrigin = Transition.GetCampOrigin();
        BaseReturns = Transition.GetReturnCount();
        BaseGeneration = Save.GetGeneration();
        UE_LOG(LogCamp70Walk, Display, TEXT("fixture table=%d shelter=%d capFPS=%d"),
            Levels.ExpeditionTableLevel, Levels.LivingShelterLevel, Cap->GetInt());
        Phase = EPhase::Visit;
    }
    if (bGateRegression && !CheckGateRegressionFrame(Camp, Transition, Position)) return false;
    if (Phase == EPhase::Visit)
    {
        const auto& Item = Stops[StopIndex];
        const FVector Point = CampOrigin + FVector(Item.Local.X, Item.Local.Y, 0.);
        const bool bInGateSample = Item.ExpectedGateOpen.IsSet() && FVector::DistSquared2D(Position, Point) <= FMath::Square(90.);
        if (bInGateSample && Item.ExpectedGateOpen.GetValue())
        {
            if (GateOpenSince > 0. && (!Transition.IsGateOpen(0)
                || Transition.IsGateMoving(0) || Transition.GetPreparationMissionId() != Item.EntranceMission))
                return FinishCampWalk(false, FString::Printf(TEXT("gate closed or changed during approach: %s"),
                    *Item.EntranceMission.ToString()));
            if (GateOpenSince == 0. && Transition.IsGateOpen(0) && !Transition.IsGateMoving(0)
                && Transition.GetPreparationMissionId() == Item.EntranceMission)
            {
                GateOpenSince = Now;
            }
        }
        if (!bSettled)
        {
            if (FVector::DistSquared2D(Position, Point) > FMath::Square(34.)) return Walk(Camp, Pawn, Point);
            Pawn.GetCharacterMovement()->StopMovementImmediately();
            StuckSince = 0.;
            ReadyAt = Now + .33;
            bSettled = true;
        }
        if (Now < ReadyAt) return true;
        if (Item.ExpectedGateOpen.IsSet())
        {
            if (GateCheckStartedAt == 0.) GateCheckStartedAt = Now;
            if (Item.ExpectedGateOpen.GetValue())
            {
                if (GateOpenSince <= 0. && Now - GateCheckStartedAt > 1.)
                    return FinishCampWalk(false, FString::Printf(TEXT("available gate did not open: %s"),
                        *Item.EntranceMission.ToString()));
                if (GateOpenSince <= 0. || Now - GateOpenSince < .9) return true;
            }
            else if (Now - GateCheckStartedAt < .9) return true;
        }
        if (!Pawn.GetCharacterMovement()->IsMovingOnGround()
            || FMath::Abs(Position.Z - CampOrigin.Z - Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) > 22.)
            return FinishCampWalk(false, TEXT("walk stop lost level floor support"));
        if (!Item.Capture.IsEmpty() && !Observe(Item.Capture)) return true;
        if (!Item.EntranceMission.IsNone() && Transition.GetPreparationMissionId() != Item.EntranceMission)
            return FinishCampWalk(false, FString::Printf(TEXT("wrong path at threshold %s: %s"),
                *Item.EntranceMission.ToString(), *Transition.GetPreparationMissionId().ToString()));
        if (!Item.Target.IsNone())
        {
            if (!bPressedE)
            {
                const auto* Displayed = Camp.GetDisplayedTarget();
                if (!Displayed || Displayed->GetInteractionId() != Item.Target)
                    return FinishCampWalk(false, FString::Printf(TEXT("expected prompt %s, got %s at %s"),
                        *Item.Target.ToString(), Displayed ? *Displayed->GetInteractionId().ToString() : TEXT("None"),
                        *Position.ToCompactString()));
                const FString Label = FString::Printf(TEXT("%s-%s"), Pass == 0 ? TEXT("Spawn") : TEXT("Returned"),
                    *Item.Target.ToString());
                if (!Observe(Label)) return true;
                Camp.InputKey(FInputKeyEventArgs(World.GetGameViewport()->Viewport,
                    INPUTDEVICEID_NONE, EKeys::E, IE_Pressed, FPlatformTime::Cycles64()));
                ReadyAt = Now + .25;
                bPressedE = true;
                return true;
            }
            Camp.InputKey(FInputKeyEventArgs(World.GetGameViewport()->Viewport,
                INPUTDEVICEID_NONE, EKeys::E, IE_Released, FPlatformTime::Cycles64()));
            if (Camp.GetCurrentPage() != Item.Page || !Camp.GetModalWidget())
                return FinishCampWalk(false, FString::Printf(TEXT("E did not open panel for %s"), *Item.Target.ToString()));
            if (Item.Page == EGirlSaviorCampPage::Missions)
            {
                const auto* Widget = Cast<UGirlSaviorCampPreparationWidget>(Camp.GetModalWidget());
                const FName Expected[] = { RescueMission(), TEXT("Hunt.Stonebreaker"),
                    WeaponMission(), TEXT("Reconnaissance.Borderland") };
                const auto* First = Widget ? Widget->GetExpeditionCard(Expected[0]) : nullptr;
                const auto* Grid = First ? First->GetParent() : nullptr;
                if (!Grid || Grid->GetChildrenCount() != UE_ARRAY_COUNT(Expected))
                    return FinishCampWalk(false, TEXT("Table must display exactly four cards"));
                for (int32 Index = 0; Index < UE_ARRAY_COUNT(Expected); ++Index)
                {
                    if (Grid->GetChildAt(Index) != Widget->GetExpeditionCard(Expected[Index]))
                        return FinishCampWalk(false, FString::Printf(TEXT("Table is missing card %d for %s"),
                            Index + 1, *Expected[Index].ToString()));
                }
                if (bBuy && Pass == 0)
                {
                    Camp.OpenWeaponLoadout();
                    if (Camp.GetCurrentPage() != EGirlSaviorCampPage::Weapons)
                        return FinishCampWalk(false, TEXT("loadout did not open"));
                    Camp.ConfirmWeapons();
                    if (Camp.GetCurrentPage() != EGirlSaviorCampPage::Missions)
                        return FinishCampWalk(false, TEXT("loadout did not confirm"));
                    BaseGeneration = Save.GetGeneration();
                    Camp.OpenBuildingsPage();
                    for (const auto& Offer : GirlSavior::CampConstruction::GetCampConstructionOffers())
                    {
                        Camp.SelectCampBuilding(Offer.Building);
                        Camp.ConfirmCampConstructionPurchase();
                        const auto* Updated = Save.GetCommittedCampaignState();
                        if (!Updated || Updated->CampBuildings.GetLevel(Offer.Building) != Offer.TargetLevel)
                            return FinishCampWalk(false, TEXT("construction purchase failed"));
                    }
                    const TActorIterator<AGirlSaviorExpeditionTable> Site(&World);
                    if (!Site || !VerifyCampModels(World, true) || Site->GetPresentedTableLevel() != 2
                        || Site->GetLivingShelterSite()->GetPresentedShelterLevel() != 1
                        || Save.GetGeneration() != BaseGeneration + 2)
                        return FinishCampWalk(false, TEXT("purchase did not update both models"));
                    BaseGeneration = Save.GetGeneration();
                    Camp.OpenMissionsPage();
                    UE_LOG(LogCamp70Walk, Display, TEXT("CAMP74 purchased Table II and Shelter I through panel"));
                }
                const auto* RegionButton = Widget->GetWidgetFromName(TEXT("MissionRegionButton"));
                if (RegionButton && RegionButton->GetVisibility() != ESlateVisibility::Collapsed)
                    return FinishCampWalk(false, TEXT("Table still shows a region selector"));
            }
            UE_LOG(LogCamp70Walk, Display, TEXT("verified prompt and E pass=%d target=%s"), Pass, *Item.Target.ToString());
            TapCampKey(EKeys::Escape);
        }
        if (Item.ExpectedGateOpen.IsSet())
            UE_LOG(LogCamp70Walk, Display, TEXT("gate held mission=%s open=%d afterReturns=%d"),
                *Item.EntranceMission.ToString(), int32(Item.ExpectedGateOpen.GetValue()), Transition.GetReturnCount() - BaseReturns);
        bPressedE = false;
        bSettled = false;
        GateCheckStartedAt = 0.;
        GateOpenSince = 0.;
        if (++StopIndex < Stops.Num()) return true;
        if (Pass > 0)
        {
            if (bGateRegression)
            {
                UE_LOG(LogCamp70Walk, Display, TEXT("inner arch camera samples left=%d right=%d maxLagCm=%.1f partialFadeLeft=%d partialFadeRight=%d"),
                    LeftArchSamples, RightArchSamples, MaxInnerArchCameraLagCm, int32(bSawPartialArchFade[0]), int32(bSawPartialArchFade[1]));
                return FinishCampWalk(Transition.GetReturnCount() == BaseReturns + 1
                    && Save.GetGeneration() == BaseGeneration && !State.GetActiveExpeditionCheckpoint()
                    && LeftArchSamples > 0 && RightArchSamples > 0 && bSawPartialArchFade[0] && bSawPartialArchFade[1],
                    TEXT("three gate alternations after weapon gallery return, camera follow and graded fades through both inner arches"));
            }
            return FinishCampWalk(Transition.GetReturnCount() == BaseReturns + 1
                && Save.GetGeneration() == BaseGeneration && !State.GetActiveExpeditionCheckpoint(),
                TEXT("four paths, Table, prompts, floor and physical return via shared weapon gallery"));
        }
        Phase = EPhase::Outbound;
    }
    const auto& Path = Transition.GetPassagePath();
    const double Station = Path.Station(Position);
    if (Phase == EPhase::Outbound)
    {
        if (!bCrossedThreshold)
        {
            if (Position.X < CampOrigin.X + 1015.) return Walk(Camp, Pawn, CampOrigin + FVector(1070., 2100., 0.));
            bCrossedThreshold = true;
        }
        if (Station < (bBuy ? 5200. : 1950.)) return Walk(Camp, Pawn, Path.FloorAt(Station + 115.));
        if (bBuy && Transition.IsCampReady()) return FinishCampWalk(false, TEXT("Camp did not unload before reversal"));
        UE_LOG(LogCamp70Walk, Display, TEXT("reversal station=%.1f campReady=%d"), Station, Transition.IsCampReady());
        Phase = EPhase::Inbound;
    }
    if (Transition.GetReturnCount() <= BaseReturns || !Transition.IsCampReady())
        return Walk(Camp, Pawn, Path.FloorAt(Station - 115.));
    Phase = EPhase::Visit;
    StopIndex = 0;
    StuckSince = 0.;
    if (!VerifyCampModels(World, bDeveloped))
        return FinishCampWalk(false, TEXT("Camp models lost after physical return"));
    MakeStops(++Pass);
    return true;
}

const FDelegateHandle StartCampWalk = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    if (!FParse::Param(CommandLine, TEXT("Camp70Walk"))) return;
    FString ProfileText;
    FString UserDir;
    FGuid Profile;
    if (!FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), ProfileText)
        || !FGuid::ParseExact(ProfileText, EGuidFormats::Digits, Profile) || !Profile.IsValid()
        || !FParse::Value(CommandLine, TEXT("UserDir="), UserDir) || UserDir.IsEmpty() || FPaths::IsRelative(UserDir)
        || !FPaths::IsSamePath(FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir()), UserDir)
        || FPaths::IsSamePath(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()), UserDir))
    {
        FinishCampWalk(false, TEXT("isolated absolute user directory and profile required"));
        return;
    }
    const auto Probe = MakeShared<FCampWalk>();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
});
}

#endif
