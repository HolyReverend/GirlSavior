#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "HAL/PlatformMisc.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportRun.h"

namespace
{
DEFINE_LOG_CATEGORY_STATIC(LogMixedSupportProgression, Log, All);

const FName SupplyVaultMission(TEXT("WeaponSearch.Shotgun"));
const FName LioraPassive(TEXT("StaticTrace"));
const FName IdaPassive(TEXT("MechanismOverdrive"));
const FName SairaPassive(TEXT("TravelersBarrier"));
const FName Pistol(TEXT("Pistol"));

class FMixedSupportProgressionProbe
{
public:
    explicit FMixedSupportProgressionProbe(bool bInPair)
        : bPair(bInPair), Deadline(FPlatformTime::Seconds() + 155.)
    {
        TickHandle = FWorldDelegates::OnWorldPostActorTick.AddRaw(this, &FMixedSupportProgressionProbe::Tick);
    }

    ~FMixedSupportProgressionProbe()
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
    }

private:
    void Finish(bool bPassed, const TCHAR* Reason)
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
        TickHandle.Reset();
        UE_LOG(LogMixedSupportProgression, Display, TEXT("9D PROGRESSION RESULT %s mode=%s launch=%d %s"),
            bPassed ? TEXT("PASS") : TEXT("FAIL"), bPair ? TEXT("Pair") : TEXT("Liora"), LaunchIndex, Reason);
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("MixedSupportProgression"));
    }

    void HandleCamp(UWorld& World, AGirlSaviorCampPlayerController& Controller)
    {
        if (!Controller.GetPawn())
        {
            return;
        }
        if (TActorIterator<AGirlSaviorCombatFeedbackPresenter>(&World) || Cast<AGirlSaviorCombatHUD>(Controller.GetHUD()))
        {
            Finish(false, TEXT("Camp retained its expedition presenter or HUD"));
            return;
        }
        Instance = World.GetGameInstance();
        if (Controller.GetCurrentPage() == EGirlSaviorCampPage::Results)
        {
            auto* Widget = Cast<UGirlSaviorExpeditionResultsWidget>(Controller.GetModalWidget());
            if (!Widget || !LastRunId.IsValid() || !bSawTerminal)
            {
                Finish(false, TEXT("Result arrived without a verified terminal run"));
                return;
            }
            UE_LOG(LogMixedSupportProgression, Display, TEXT("9D PROGRESSION RETURN launch=%d run=%s ending=%s clean=1"),
                LaunchIndex, *LastRunId.ToString(EGuidFormats::Digits), LaunchIndex == 1 ? TEXT("defeat") : TEXT("early"));
            const_cast<UGirlSaviorExpeditionResultsWidget*>(Widget)->OnAcknowledge.ExecuteIfBound();
            ++LaunchIndex;
            bLaunched = false;
            bEntered = false;
            bExtractPressed = false;
            bSawCountdown = false;
            bSawTurretRound = false;
            bSawTerminal = false;
            bFiring = false;
            bEnteredStorage = false;
            if (!bPair)
            {
                Finish(true, TEXT("saved Liora filled the second slot and traveled through Supply Vault back to Camp"));
            }
            return;
        }
        if (bLaunched)
        {
            return;
        }
        if (Controller.GetCurrentPage() == EGirlSaviorCampPage::Walking)
        {
            const TActorIterator<AGirlSaviorExpeditionTable> Table(&World);
            if (!Table || !Table->GetCatalog())
            {
                return;
            }
            if (bPair && LaunchIndex == 0 && !bProvisioned)
            {
                Controller.ConsoleCommand(TEXT("sv_giveallheroines"), false);
                bProvisioned = true;
            }
            const auto Owned = Controller.GetRescuedHeroineIds();
            if ((!bPair && (Owned.Num() != 1 || !Owned.Contains(TEXT("Liora"))))
                || (bPair && (!Owned.Contains(TEXT("Ida")) || !Owned.Contains(TEXT("Saira")))))
            {
                Finish(false, TEXT("The isolated profile does not have the expected real roster"));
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
        if (!Controller.TrySelectExpeditionMission(SupplyVaultMission, Error))
        {
            Finish(false, TEXT("The Table did not offer Supply Vault"));
            return;
        }
        Controller.OpenPreparationPage();
        const FName First = bPair && LaunchIndex < 2 ? IdaPassive : NAME_None;
        const FName Second = bPair ? (LaunchIndex < 2 ? SairaPassive : NAME_None) : LioraPassive;
        Controller.AssignSupportSlot(0, First);
        Controller.AssignSupportSlot(1, Second);
        const auto Slots = Controller.GetDraft().GetAbilityIds();
        const FName ResolvedFirst = Slots.IsValidIndex(0) ? Slots[0] : NAME_None;
        const FName ResolvedSecond = Slots.IsValidIndex(1) ? Slots[1] : NAME_None;
        if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Preparation
            || ResolvedFirst != First || ResolvedSecond != Second)
        {
            Finish(false, TEXT("The Table did not retain the requested ordered slots"));
            return;
        }
        bLaunched = true;
        Controller.RequestLaunch();
    }

    static bool HasCookedDependencies(const AGirlSaviorCombatFeedbackPresenter& Presenter)
    {
        if (!Presenter.IdaPropBoxMesh || !Presenter.IdaPropCylinderMesh || !Presenter.IdaTurretRoundMesh
            || !Presenter.IdaPropAccentMaterial || !Presenter.RuneTurretShotSound || !Presenter.VitalsWidgetClass
            || Presenter.IdaOverdriveWeaponOffsetsCm.Num() != 3 || Presenter.SupportSystems.Num() != 8)
        {
            return false;
        }
        for (const auto& Pair : Presenter.SupportSystems)
        {
            if (!Pair.Value)
            {
                return false;
            }
        }
        return true;
    }

    bool CheckLaunch(const AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
        const AGirlSaviorCombatFeedbackPresenter& Presenter, const UGirlSaviorCombatVitalsWidget& Vitals) const
    {
        const auto* Run = Encounter.GetSupportRun();
        if (!Encounter.IsCampOrigin() || !Encounter.GetCampRunId().IsValid() || Encounter.GetCampRunId() == LastRunId
            || !HasCookedDependencies(Presenter) || !Vitals.IsInViewport()
            || Hero.GetFireComponent()->GetWeaponSlotId(Hero.GetFireComponent()->GetActiveWeaponSlot()) != Pistol)
        {
            return false;
        }
        const auto Abilities = Run ? Run->GetAbilities() : TConstArrayView<FGirlSaviorSupportAbilityState>();
        const auto HasSlot = [&Abilities](int32 Index, FName PassiveId)
        {
            return Abilities.ContainsByPredicate([Index, PassiveId](const FGirlSaviorSupportAbilityState& Ability)
            {
                return Ability.SlotIndex == Index && Ability.Passive && Ability.Passive->AbilityId == PassiveId;
            });
        };
        if (!bPair)
        {
            return Abilities.Num() == 1 && HasSlot(1, LioraPassive);
        }
        if (LaunchIndex < 2)
        {
            return Abilities.Num() == 2 && HasSlot(0, IdaPassive) && HasSlot(1, SairaPassive)
                && Hero.GetDamageReceiver()->GetSupportBarrierCapacity() > 0.;
        }
        return Abilities.IsEmpty() && Hero.GetDamageReceiver()->GetSupportBarrierCapacity() == 0.
            && FMath::IsNearlyEqual(Hero.GetFireComponent()->GetEffectiveShotsPerSecond(), 4., 0.001)
            && !Vitals.IsBarrierRechargeVisible()
            && Presenter.GetSupportVisualCount(EGirlSaviorSupportVisual::RuneTurret) == 0
            && Presenter.GetSupportVisualCount(EGirlSaviorSupportVisual::TravelersBarrier) == 0;
    }

    static void SendFire(AGirlSaviorPlayerController& Player, EInputEvent Event)
    {
        const auto* Local = Player.GetLocalPlayer();
        auto* Client = Local ? Local->ViewportClient.Get() : nullptr;
        if (Client && Client->Viewport)
        {
            Player.InputKey(FInputKeyEventArgs(Client->Viewport, FInputDeviceId::CreateFromInternalId(0),
                EKeys::LeftMouseButton, Event, FPlatformTime::Cycles64()));
        }
    }

    void HandleExpedition(UWorld& World, AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero)
    {
        auto* Route = Encounter.GetBoundExpeditionRoute();
        auto* Player = Cast<AGirlSaviorPlayerController>(World.GetFirstPlayerController());
        const auto* HUD = Player ? Cast<AGirlSaviorCombatHUD>(Player->GetHUD()) : nullptr;
        const auto* Vitals = HUD ? HUD->GetVitalsWidget() : nullptr;
        const TActorIterator<AGirlSaviorCombatFeedbackPresenter> Presenter(&World);
        if (!Route || !Player || !Vitals || !Presenter)
        {
            return;
        }
        if (!bEntered)
        {
            const auto* Entry = Route->GetEntryRoom();
            if (Route->MissionId != SupplyVaultMission || !Entry || !Entry->Volume || !Route->EarlyExtraction
                || !CheckLaunch(Encounter, Hero, **Presenter, *Vitals))
            {
                Finish(false, TEXT("The destination slots, pistol, cooked dependencies or vitals did not resolve"));
                return;
            }
            LastRunId = Encounter.GetCampRunId();
            const auto* Run = Encounter.GetSupportRun();
            UE_LOG(LogMixedSupportProgression, Display, TEXT("9D PROGRESSION BOUND launch=%d run=%s slots=%d assets=1 hud=%s"),
                LaunchIndex, *LastRunId.ToString(EGuidFormats::Digits), Run ? Run->GetAbilities().Num() : 0,
                *Vitals->GetClass()->GetPathName());
            if (bPair && LaunchIndex == 2)
            {
                Finish(true, TEXT("pair extraction, pair defeat and clean empty-slot relaunch verified"));
                return;
            }
            FVector Position = Entry->Volume->GetComponentLocation();
            Position.Z = Hero.GetActorLocation().Z;
            for (auto* Enemy : Encounter.GetLivingEnemies())
            {
                if (IsValid(Enemy) && Entry->ContainsPoint(Enemy->GetActorLocation()))
                {
                    const FVector EnemyPosition = Enemy->GetActorLocation();
                    Position = EnemyPosition + (Position - EnemyPosition).GetSafeNormal2D() * (bPair ? 105. : 210.);
                    Position.Z = Hero.GetActorLocation().Z;
                    break;
                }
            }
            Player->SetAllowBackgroundViewportInputForTest(true);
            Hero.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
            EnteredAt = World.GetTimeSeconds();
            bEntered = true;
            return;
        }
        const auto State = Encounter.GetRunState();
        if (State == EGirlSaviorRunState::Defeated || State == EGirlSaviorRunState::Succeeded)
        {
            const bool bExpectedDefeat = bPair && LaunchIndex == 1;
            if ((State == EGirlSaviorRunState::Defeated) != bExpectedDefeat)
            {
                Finish(false, TEXT("The expedition ended through the wrong terminal path"));
                return;
            }
            bSawTerminal = true;
            return;
        }
        if (State != EGirlSaviorRunState::Active)
        {
            return;
        }
        if (bPair && LaunchIndex == 1)
        {
            if (!bEnteredStorage && World.GetTimeSeconds() - EnteredAt >= 0.65)
            {
                const auto* Entry = Route->GetEntryRoom();
                for (auto* Enemy : Encounter.GetLivingEnemies())
                {
                    if (IsValid(Enemy) && Entry && !Entry->ContainsPoint(Enemy->GetActorLocation()))
                    {
                        FVector Position = Enemy->GetActorLocation() + FVector(0., -105., 0.);
                        Position.Z = Hero.GetActorLocation().Z;
                        Hero.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
                        bEnteredStorage = true;
                        UE_LOG(LogMixedSupportProgression, Display, TEXT("9D PROGRESSION DEFEAT PRESSURE run=%s enemy=%s"),
                            *LastRunId.ToString(EGuidFormats::Digits), *Enemy->GetName());
                        break;
                    }
                }
            }
            return;
        }
        if (bPair)
        {
            bSawCountdown |= Vitals->IsBarrierRechargeVisible();
            bSawTurretRound |= Presenter->GetSupportVisualCount(EGirlSaviorSupportVisual::RuneTurretShot) > 0;
            if (!bSawCountdown || !bSawTurretRound)
            {
                return;
            }
        }
        else if (!bExtractPressed && Presenter->GetSupportVisualCount(EGirlSaviorSupportVisual::StaticTrace) == 0)
        {
            for (auto* Enemy : Encounter.GetLivingEnemies())
            {
                FVector2D Pixel;
                if (IsValid(Enemy) && Player->ProjectWorldLocationToScreen(Enemy->GetActorLocation(), Pixel))
                {
                    Player->SetMouseLocation(FMath::RoundToInt(Pixel.X), FMath::RoundToInt(Pixel.Y));
                    if (!bFiring)
                    {
                        SendFire(*Player, IE_Pressed);
                        bFiring = true;
                    }
                    break;
                }
            }
            return;
        }
        if (!bExtractPressed)
        {
            if (bFiring)
            {
                SendFire(*Player, IE_Released);
                bFiring = false;
            }
            FVector ExitPosition = Route->EarlyExtraction->GetActorLocation();
            ExitPosition.Z = Hero.GetActorLocation().Z;
            Hero.SetActorLocation(ExitPosition, false, nullptr, ETeleportType::TeleportPhysics);
            bExtractPressed = true;
            return;
        }
        FText Error;
        if (Route->TryInteract(Hero, Error))
        {
            UE_LOG(LogMixedSupportProgression, Display, TEXT("9D PROGRESSION EXIT run=%s turretRound=%d countdown=%d trace=%d"),
                *LastRunId.ToString(EGuidFormats::Digits), bSawTurretRound, bSawCountdown,
                Presenter->GetSupportVisualCount(EGirlSaviorSupportVisual::StaticTrace));
            bSawTerminal |= Encounter.GetRunState() == EGirlSaviorRunState::Succeeded;
        }
    }

    void Tick(UWorld* World, ELevelTick, float)
    {
        if (!World || !World->IsGameWorld() || (Instance.IsValid() && World->GetGameInstance() != Instance.Get()))
        {
            return;
        }
        if (FPlatformTime::Seconds() > Deadline)
        {
            Finish(false, TEXT("The progression probe timed out"));
            return;
        }
        if (auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController()))
        {
            HandleCamp(*World, *Camp);
            return;
        }
        const TActorIterator<AGirlSaviorCombatEncounter> Encounter(World);
        if (Encounter && Encounter->GetHero())
        {
            HandleExpedition(*World, **Encounter, *Encounter->GetHero());
        }
    }

    TWeakObjectPtr<UGameInstance> Instance;
    FDelegateHandle TickHandle;
    FGuid LastRunId;
    bool bPair;
    double Deadline;
    double EnteredAt = 0.;
    int32 LaunchIndex = 0;
    bool bProvisioned = false;
    bool bLaunched = false;
    bool bEntered = false;
    bool bEnteredStorage = false;
    bool bExtractPressed = false;
    bool bSawCountdown = false;
    bool bSawTurretRound = false;
    bool bSawTerminal = false;
    bool bFiring = false;
};

TUniquePtr<FMixedSupportProgressionProbe> ProgressionProbe;
const FDelegateHandle StartProgressionProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    FString Mode;
    FString ProfileText;
    FGuid Profile;
    const TCHAR* CommandLine = FCommandLine::Get();
    if (FParse::Value(CommandLine, TEXT("GirlSaviorMixedSupportProgression="), Mode)
        && (Mode == TEXT("Liora") || Mode == TEXT("Pair"))
        && FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), ProfileText)
        && FGuid::ParseExact(ProfileText, EGuidFormats::Digits, Profile) && Profile.IsValid())
    {
        ProgressionProbe = MakeUnique<FMixedSupportProgressionProbe>(Mode == TEXT("Pair"));
    }
});
}

#endif
