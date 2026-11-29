#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampHeroine.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/BoxComponent.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"

namespace
{
DEFINE_LOG_CATEGORY_STATIC(LogRescueProbe, Log, All);
const FName LioraId(TEXT("Liora"));
const FName RescueMissionId(TEXT("Rescue.Liora"));
enum class ERescueProbeMode { Success, Abort, DefeatAfter };

class FRescueProbe
{
public:
    explicit FRescueProbe(ERescueProbeMode InMode)
        : Mode(InMode), Deadline(FPlatformTime::Seconds() + 90.0)
    {
        TickHandle = FWorldDelegates::OnWorldPostActorTick.AddRaw(this, &FRescueProbe::Tick);
    }

    ~FRescueProbe() { FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle); }

private:
    void Finish(bool bPassed, const TCHAR* Description)
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
        TickHandle.Reset();
        UE_LOG(LogRescueProbe, Display, TEXT("LIORA RESCUE RESULT %s mode=%d %s"),
            bPassed ? TEXT("PASS") : TEXT("FAIL"), int32(Mode), Description);
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
    }

    void Capture(const TCHAR* Filename)
    {
        FString Directory;
        if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorRescueCaptureDir="), Directory))
        {
            FScreenshotRequest::RequestScreenshot(Directory / Filename, true, false);
        }
    }

    bool CheckCampVisuals(UWorld& World, bool bMustShowLiora)
    {
        int32 Observed = 0;
        for (TActorIterator<AGirlSaviorCampHeroine> It(&World); It; ++It)
        {
            const bool bShouldShow = bMustShowLiora && It->GetHeroineId() == LioraId;
            if (It->IsHidden() == bShouldShow)
            {
                return false;
            }
            TArray<AActor*> Attached;
            It->GetAttachedActors(Attached, true, true);
            if (Attached.ContainsByPredicate([bShouldShow](const AActor* Actor)
                {
                    return IsValid(Actor) && Actor->IsHidden() == bShouldShow;
                }))
            {
                return false;
            }
            ++Observed;
        }
        return Observed > 0;
    }

    void VisitCamp(UWorld& World, AGirlSaviorCampPlayerController& Controller)
    {
        Controller.SetAllowBackgroundViewportInputForTest(true);
        if (Controller.GetCurrentPage() == EGirlSaviorCampPage::Results && bRescueLaunched)
        {
            if (const auto* View = Cast<UGirlSaviorExpeditionResultsWidget>(Controller.GetModalWidget()))
            {
                const_cast<UGirlSaviorExpeditionResultsWidget*>(View)->OnAcknowledge.ExecuteIfBound();
            }
            return;
        }
        if (Controller.GetCurrentPage() == EGirlSaviorCampPage::Walking)
        {
            const TActorIterator<AGirlSaviorExpeditionTable> Table(&World);
            if (!Table || !Table->GetCatalog())
            {
                return;
            }
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            Table->Interact(Controller);
        }
        if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Missions)
        {
            return;
        }
        FText Error;
        if (!bRescueLaunched)
        {
            if (!Controller.GetRescuedHeroineIds().IsEmpty() || !CheckCampVisuals(World, false)
                || !Controller.TrySelectExpeditionMission(RescueMissionId, Error))
            {
                Finish(false, TEXT("clean Camp must show the Rescue mission with heroines unavailable"));
                return;
            }
            if (!bCapturedMission)
            {
                Capture(TEXT("RescueTable.png"));
                bCapturedMission = true;
                return;
            }
            Controller.OpenPreparationPage();
            if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Preparation)
            {
                Finish(false, TEXT("could not prepare the rescue mission"));
                return;
            }
            bRescueLaunched = true;
            Controller.RequestLaunch();
            return;
        }
        if (!bRanRescue)
        {
            return;
        }
        const bool bShouldUnlock = Mode != ERescueProbeMode::Abort;
        const auto Owned = Controller.GetRescuedHeroineIds();
        if (Owned.Contains(LioraId) != bShouldUnlock || Owned.Num() != (bShouldUnlock ? 1 : 0)
            || !CheckCampVisuals(World, bShouldUnlock))
        {
            Finish(false, TEXT("Camp heroine visibility and persisted rescue unlock disagree"));
            return;
        }
        if (!Controller.TrySelectExpeditionMission(TEXT("WeaponSearch.Shotgun"), Error))
        {
            Finish(false, TEXT("weapon expedition unavailable on return"));
            return;
        }
        Controller.OpenPreparationPage();
        Controller.AssignSupportSlot(1, TEXT("StaticTrace"));
        const auto Picks = Controller.GetDraft().GetAbilityIds();
        const bool bSlotAssigned = Picks.IsValidIndex(1) && Picks[1] == FName(TEXT("StaticTrace"));
        if (bSlotAssigned != bShouldUnlock)
        {
            Finish(false, TEXT("Camp support slot disagrees with saved rescue ownership"));
            return;
        }
        Capture(TEXT("RescueReturnSupport.png"));
        bCampAssignmentChecked = true;
    }

    void RunRescueRoute(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero)
    {
        if (Encounter.GetRunState() == EGirlSaviorRunState::Waiting)
        {
            if (const auto* Entry = Route.GetEntryRoom())
            {
                FVector Center = Entry->Volume->GetComponentLocation();
                Center.Z = Hero.GetActorLocation().Z;
                Hero.SetActorLocation(Center, false, nullptr, ETeleportType::TeleportPhysics);
            }
            return;
        }
        if (Encounter.GetRunState() != EGirlSaviorRunState::Active || bExitRequested)
        {
            return;
        }
        bRanRescue = true;
        FText Error;
        if (Mode == ERescueProbeMode::Abort)
        {
            Hero.SetActorLocation(Route.EarlyExtraction->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
            bExitRequested = Route.TryInteract(Hero, Error);
            return;
        }
        if (!bPortalStarted)
        {
            Hero.SetActorLocation(Route.RescuePortal->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
            bPortalStarted = Route.TryInteract(Hero, Error);
            if (!bPortalStarted)
            {
                return;
            }
            for (auto* Enemy : Encounter.GetLivingEnemies())
            {
                FGirlSaviorDamageSpec Spec;
                Spec.Physical = 100000.f;
                Spec.SourceFaction = EGirlSaviorFaction::Hero;
                Spec.Delivery = EGirlSaviorDamageDelivery::Area;
                Spec.Origin = Hero.GetActorLocation();
                Enemy->GetDamageReceiver()->ResolveDamage(Spec);
            }
            return;
        }
        if (!bVerifiedPause && Route.GetRescueChargeFraction() >= 0.05f)
        {
            const float Now = Hero.GetWorld()->GetTimeSeconds();
            if (!bCapturedPortal)
            {
                Capture(TEXT("RescuePortal.png"));
                bCapturedPortal = true;
                return;
            }
            if (ResumeAt == 0.f)
            {
                SavedFraction = Route.GetRescueChargeFraction();
                ResumeAt = Now + 0.6f;
                Hero.SetActorLocation(Route.EarlyExtraction->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
            }
            else if (Now >= ResumeAt)
            {
                if (!FMath::IsNearlyEqual(Route.GetRescueChargeFraction(), SavedFraction))
                {
                    Finish(false, TEXT("portal charge advanced outside the zone"));
                    return;
                }
                bVerifiedPause = true;
                Hero.SetActorLocation(Route.RescuePortal->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
            }
            return;
        }
        if (!Route.IsObjectiveComplete())
        {
            return;
        }
        if (Mode == ERescueProbeMode::DefeatAfter)
        {
            FGirlSaviorDamageSpec Fatal;
            Fatal.Physical = 100000.f;
            Fatal.Delivery = EGirlSaviorDamageDelivery::Area;
            Fatal.Origin = Hero.GetActorLocation();
            Hero.GetDamageReceiver()->ResolveDamage(Fatal);
            bExitRequested = !Hero.GetDamageReceiver()->IsAlive();
            return;
        }
        Hero.SetActorLocation(Route.FinalExtraction->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
        bExitRequested = Route.TryInteract(Hero, Error);
    }

    void Tick(UWorld* World, ELevelTick, float)
    {
        if (!World || !World->IsGameWorld() || (Instance.IsValid() && World->GetGameInstance() != Instance.Get()))
        {
            return;
        }
        if (FPlatformTime::Seconds() > Deadline)
        {
            Finish(false, TEXT("rescue probe timed out"));
            return;
        }
        if (bCampAssignmentChecked)
        {
            Finish(true, TEXT("rescue outcome, Camp visibility and normal support assignment verified"));
            return;
        }
        if (auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController()); Camp && Camp->GetPawn())
        {
            Instance = World->GetGameInstance();
            VisitCamp(*World, *Camp);
            return;
        }
        const TActorIterator<AGirlSaviorCombatEncounter> It(World);
        if (It && It->GetHero())
        {
            auto* Route = It->GetBoundExpeditionRoute();
            if (Route && Route->MissionId == RescueMissionId)
            {
                RunRescueRoute(**It, *Route, *It->GetHero());
            }
        }
    }

    ERescueProbeMode Mode;
    FDelegateHandle TickHandle;
    TWeakObjectPtr<UGameInstance> Instance;
    double Deadline;
    float ResumeAt = 0.f;
    float SavedFraction = 0.f;
    bool bRescueLaunched = false;
    bool bRanRescue = false;
    bool bPortalStarted = false;
    bool bVerifiedPause = false;
    bool bExitRequested = false;
    bool bCapturedMission = false;
    bool bCapturedPortal = false;
    bool bCampAssignmentChecked = false;
};

TUniquePtr<FRescueProbe> RescueProbe;
const FDelegateHandle RescueProbeStart = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    FString Mode;
    FString Profile;
    FGuid ProfileId;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorRescueProbe="), Mode)
        || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Profile)
        || !FGuid::ParseExact(Profile, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid())
    {
        return;
    }
    const auto RunMode = Mode == TEXT("Abort") ? ERescueProbeMode::Abort
        : Mode == TEXT("DefeatAfter") ? ERescueProbeMode::DefeatAfter : ERescueProbeMode::Success;
    RescueProbe = MakeUnique<FRescueProbe>(RunMode);
});
}

#endif
