#include "Encounters/GirlSaviorCombatEncounter.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Components/PointLightComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorExpeditionUpgradeWidgets.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "GameFramework/GameModeBase.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportActiveEffects.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCombatUpgrades"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorUpgrades, Log, All);

namespace
{
using namespace GirlSavior::ExpeditionUpgrades;

const FName ChainLightningEffectKey(TEXT("ChainLightning"));

FGirlSaviorUpgradeBuildSnapshot CaptureUpgradePawnVitals(const AGirlSaviorCharacter& Pawn)
{
    FGirlSaviorUpgradeBuildSnapshot Build;
    const auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Pawn.GetCharacterMovement());
    const auto* Receiver = Pawn.GetDamageReceiver();
    Build.BaseWalkSpeedCmPerSecond = Movement->MaxWalkSpeed;
    Build.ResolvedWalkSpeedCmPerSecond = Movement->GetExpeditionWalkSpeed();
    Build.DashCooldownRemainingSeconds = Movement->GetDashCooldownRemaining();
    Build.BaseMaxHealth = Receiver->GetBaseMaxHealth();
    Build.ResolvedMaxHealth = Receiver->GetMaxHealth();
    Build.CurrentHealth = Receiver->GetHealth();
    Build.CurrentBarrier = Receiver->GetBarrier();
    Build.MaxBarrier = Receiver->GetMaxBarrier();
    Build.ResolvedPhysicalResistance = Receiver->GetPhysicalResistance();
    Build.MagicalResistance = Receiver->GetMagicalResistance();
    return Build;
}

void ProjectAcquiredExpeditionCards(const UGirlSaviorExpeditionUpgradeRun& Run, FGirlSaviorUpgradeBuildSnapshot& Build)
{
    for (const FName CardId : Run.GetAcquiredCardIds())
    {
        if (const auto* Card = Run.FindCard(CardId))
        {
            TryProjectUpgradeOntoBuild(Build, *Card);
        }
    }
}

bool InstallExpeditionPawnUpgradeStats(AGirlSaviorCharacter& Pawn, const FGirlSaviorUpgradeBuildSnapshot& Build,
    bool bGrantAddedHealth)
{
    auto* Receiver = Pawn.GetDamageReceiver();
    if (!Receiver->TrySetExpeditionVitalsBonuses(Build.ResolvedMaxHealth - Receiver->GetPermanentMaxHealth(),
        Build.ResolvedPhysicalResistance - Receiver->GetBasePhysicalResistance(), bGrantAddedHealth))
    {
        return false;
    }

    auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Pawn.GetCharacterMovement());
    Movement->SetExpeditionWalkSpeedBonus(Build.ResolvedWalkSpeedCmPerSecond - Build.BaseWalkSpeedCmPerSecond);
    return true;
}
}

const UGirlSaviorExpeditionUpgradeRun* AGirlSaviorCombatEncounter::GetExpeditionUpgradeRun() const
{
    return UpgradeRun.Get();
}

FGirlSaviorUpgradeBuildSnapshot AGirlSaviorCombatEncounter::CaptureExpeditionUpgradeBuild() const
{
    const auto* Pawn = Hero.Get();
    if (!Pawn)
    {
        return {};
    }

    auto Build = CaptureUpgradePawnVitals(*Pawn);
    if (IsValid(ExpeditionTorch))
    {
        Build.ResolvedTorchRadiusCm = ExpeditionTorch->AttenuationRadius;
    }
    const auto* Fire = Pawn->GetFireComponent();
    if (const auto* Row = Fire->GetConfiguredWeaponDefinition())
    {
        Build.Weapon = { Fire->GetWeaponSlotId(Fire->GetActiveWeaponSlot()), Row->DisplayName,
            Row->DamagePerProjectile, Row->ProjectileCount, Fire->GetEffectiveShotsPerSecond(),
            Row->FullDamageDistance, Row->MaxDistance, Row->PelletStepDegrees, Row->TightSpreadDegrees,
            Row->SustainedSpreadDegrees };
    }
    if (SupportRun)
    {
        const double Now = GetWorld()->GetTimeSeconds();
        for (const auto& Ability : SupportRun->GetAbilities())
        {
            if (Ability.SlotIndex < 0 || Ability.SlotIndex >= UE_ARRAY_COUNT(Build.ConfirmedSupportSlots) || !Ability.Active)
            {
                continue;
            }
            auto& Slot = Build.ConfirmedSupportSlots[Ability.SlotIndex];
            Slot.HeroineId = Ability.HeroineId;
            Slot.ActiveAbilityName = Ability.Active->DisplayName;
            Slot.PassiveAbilityName = Ability.Passive ? Ability.Passive->DisplayName : FText::GetEmpty();
            Slot.CooldownRemainingSeconds = FMath::Max(0.0, Ability.CooldownEndsAt - Now);
            for (const auto& Effect : Ability.Active->Effects)
            {
                if (const auto* Lightning = Cast<UGirlSaviorChainLightningEffectDefinition>(Effect.Get()))
                {
                    Slot.ActiveAbilityEffectKey = Lightning->GetEffectKey();
                    Slot.ResolvedDamage = ResolveExpeditionChainLightningDamage(Slot.HeroineId,
                        Lightning->ResolveOpeningDamage(Ability.ActiveRank));
                    break;
                }
            }
        }
    }
    return Build;
}

float AGirlSaviorCombatEncounter::ResolveExpeditionChainLightningDamage(FName HeroineId, float ResolvedDamage) const
{
    if (!UpgradeRun || UpgradeRun->GetAcquiredCardIds().IsEmpty() || HeroineId.IsNone())
    {
        return ResolvedDamage;
    }

    FGirlSaviorUpgradeBuildSnapshot Build;
    auto& Slot = Build.ConfirmedSupportSlots[0];
    Slot.HeroineId = HeroineId;
    Slot.ActiveAbilityEffectKey = ChainLightningEffectKey;
    Slot.ResolvedDamage = ResolvedDamage;
    ProjectAcquiredExpeditionCards(*UpgradeRun, Build);
    return static_cast<float>(Slot.ResolvedDamage);
}

float AGirlSaviorCombatEncounter::ResolveExpeditionTorchRadius(float BaseRadiusCm) const
{
    if (!UpgradeRun || UpgradeRun->GetAcquiredCardIds().IsEmpty())
    {
        return BaseRadiusCm;
    }

    FGirlSaviorUpgradeBuildSnapshot Build;
    Build.ResolvedTorchRadiusCm = BaseRadiusCm;
    ProjectAcquiredExpeditionCards(*UpgradeRun, Build);
    return static_cast<float>(Build.ResolvedTorchRadiusCm);
}

bool AGirlSaviorCombatEncounter::TryConfirmExpeditionUpgrade(AGirlSaviorPlayerController& RequestingController,
    const FGuid& ExpectedRunId, const FGirlSaviorUpgradeSourceKey& ExpectedSource, FName CardId, FText& OutError)
{
    auto* Pawn = Hero.Get();
    if (!UpgradeRun || (bSettlementRouteBound && (UpgradeModal != EUpgradeModal::Choice
            || UpgradeModalController.Get() != &RequestingController || !bOwnsUpgradePause || !GetWorld()->IsPaused()))
        || RunState != EGirlSaviorRunState::Active || CampRunId != ExpectedRunId || !Pawn
        || !Pawn->GetDamageReceiver()->IsAlive() || !RequestingController.IsLocalController()
        || RequestingController.GetWorld() != GetWorld() || RequestingController.GetPawn() != Pawn
        || Pawn->GetController() != &RequestingController)
    {
        OutError = LOCTEXT("InactiveUpgradeRun", "В этой вылазке нельзя подтвердить усиление.");
        return false;
    }

    const TWeakObjectPtr<UGirlSaviorDamageReceiverComponent> Receiver(Pawn->GetDamageReceiver());
    bool bVitalsChanged = false;
    const bool bConfirmed = UpgradeRun->TryConfirmUpgrade(ExpectedRunId, ExpectedSource, CardId,
        [this, &bVitalsChanged](const FGirlSaviorExpeditionUpgradeCardDefinition& Card, FText& Error)
        {
            bVitalsChanged = Card.Effect == EGirlSaviorUpgradeEffect::MaxHealthBonus
                || Card.Effect == EGirlSaviorUpgradeEffect::PhysicalResistanceBonus;
            return TryApplyExpeditionUpgrade(Card, Error);
        }, OutError);
    // Both the live values and the acquired card are visible when the HUD refreshes.
    if (bConfirmed && bVitalsChanged && Receiver.IsValid())
    {
        Receiver->OnVitalsChanged.Broadcast();
    }
    if (bConfirmed && UpgradeModal == EUpgradeModal::Choice && UpgradeRun)
    {
        if (auto* HUD = UpgradeModalHUD.Get())
        {
            HUD->RefreshExpeditionUpgradeStrip();
        }
        if (UpgradeRun->HasQueuedRewards())
        {
            auto* HUD = UpgradeModalHUD.Get();
            FText Error;
            if (!HUD || !ShowNextExpeditionUpgradeChoice(*HUD, Error))
            {
                EnterExpeditionUpgradeRecovery(&RequestingController, Error);
            }
        }
        else
        {
            ReleaseExpeditionUpgradePresentation(true);
        }
    }
    return bConfirmed;
}

bool AGirlSaviorCombatEncounter::TryApplyExpeditionUpgrade(const FGirlSaviorExpeditionUpgradeCardDefinition& Card,
    FText& OutError)
{
    auto* Pawn = Hero.Get();
    auto Build = CaptureExpeditionUpgradeBuild();
    if (!Pawn || !TryProjectUpgradeOntoBuild(Build, Card).IsSet())
    {
        OutError = LOCTEXT("IneffectiveUpgrade", "Это усиление больше не подходит текущему герою.");
        return false;
    }

    switch (Card.Effect)
    {
    case EGirlSaviorUpgradeEffect::WalkSpeedBonus:
    case EGirlSaviorUpgradeEffect::MaxHealthBonus:
    case EGirlSaviorUpgradeEffect::PhysicalResistanceBonus:
        if (!InstallExpeditionPawnUpgradeStats(*Pawn, Build, Card.Effect == EGirlSaviorUpgradeEffect::MaxHealthBonus))
        {
            OutError = LOCTEXT("VitalsBusy", "Сейчас нельзя изменить параметры героя. Повторите подтверждение.");
            return false;
        }
        UpgradeInstalledHero = Pawn;
        break;
    case EGirlSaviorUpgradeEffect::TorchRadiusMultiplier:
        ExpeditionTorch->SetAttenuationRadius(static_cast<float>(Build.ResolvedTorchRadiusCm));
        break;
    case EGirlSaviorUpgradeEffect::ChainLightningDamageMultiplier:
        // Lightning reads its modifier from the committed card IDs at the next strike.
        break;
    }
    return true;
}

bool AGirlSaviorCombatEncounter::RestoreExpeditionPawnUpgrades(AGirlSaviorCharacter& Pawn, bool bGrantAddedHealth)
{
    if (UpgradeInstalledHero.Get() == &Pawn)
    {
        return true;
    }

    ClearExpeditionPawnUpgrades();
    if (!UpgradeRun || UpgradeRun->GetAcquiredCardIds().IsEmpty())
    {
        return true;
    }

    auto Build = CaptureUpgradePawnVitals(Pawn);
    Build.ResolvedMaxHealth = Pawn.GetDamageReceiver()->GetPermanentMaxHealth();
    ProjectAcquiredExpeditionCards(*UpgradeRun, Build);
    if (!InstallExpeditionPawnUpgradeStats(Pawn, Build, bGrantAddedHealth))
    {
        return false;
    }
    UpgradeInstalledHero = &Pawn;
    return true;
}

void AGirlSaviorCombatEncounter::ClearExpeditionPawnUpgrades()
{
    const auto PreviousHero = UpgradeInstalledHero;
    UpgradeInstalledHero.Reset();
    if (auto* Pawn = PreviousHero.Get())
    {
        CastChecked<UGirlSaviorCharacterMovementComponent>(Pawn->GetCharacterMovement())->SetExpeditionWalkSpeedBonus(0.f);
        Pawn->GetDamageReceiver()->ClearExpeditionVitalsBonuses();
    }
}

void AGirlSaviorCombatEncounter::CloseExpeditionUpgrades()
{
    const auto ClosingHUD = UpgradeModalHUD;
    ReleaseExpeditionUpgradePresentation(false);
    if (CampfireUpgradeHandle.IsValid())
    {
        if (IsValid(ExpeditionRoute))
        {
            ExpeditionRoute->OnCampfireIgnited.Remove(CampfireUpgradeHandle);
        }
        CampfireUpgradeHandle.Reset();
    }
    if (!UpgradeRun)
    {
        return;
    }

    UpgradeRun = nullptr;
    if (auto* HUD = ClosingHUD.Get())
    {
        HUD->RefreshExpeditionUpgradeStrip();
    }
    ClearExpeditionPawnUpgrades();
    if (IsValid(ExpeditionTorch) && ExpeditionTorch->AttenuationRadius != ExpeditionTorchBaseRadiusCm)
    {
        ExpeditionTorch->SetAttenuationRadius(ExpeditionTorchBaseRadiusCm);
    }
}

bool AGirlSaviorCombatEncounter::InitializeExpeditionUpgrades(FText& OutError)
{
    if (!bSettlementRouteBound || !IsValid(ExpeditionRoute)) { return true; }
    const auto* Catalog = ExpeditionRoute->UpgradeCatalog.Get();
    if (!Catalog && !ExpeditionRoute->GetCampfires().IsEmpty() && !ExpeditionRoute->Campfire)
    {
        Catalog = LoadObject<UGirlSaviorExpeditionUpgradeCatalog>(nullptr,
            TEXT("/Game/Data/DataAssets/Expeditions/Upgrades/DA_ExpeditionUpgradeCatalog.DA_ExpeditionUpgradeCatalog"));
        if (!Catalog)
        {
            OutError = LOCTEXT("RuntimeCampfireCatalog", "Не найден каталог усилений костра.");
            return false;
        }
    }
    if (!Catalog)
    {
        return true;
    }
    auto* NewRun = NewObject<UGirlSaviorExpeditionUpgradeRun>(this);
    if (!NewRun->TryInitialize(CampRunId, *Catalog, OutError))
    {
        return false;
    }
    UpgradeRun = NewRun;
    if (!ExpeditionRoute->GetCampfires().IsEmpty())
    {
        CampfireUpgradeHandle = ExpeditionRoute->OnCampfireIgnited.AddUObject(this, &ThisClass::QueueCampfireUpgrade);
    }
    return true;
}

bool AGirlSaviorCombatEncounter::ValidateInitialExpeditionUpgradeBuild(FText& OutError) const
{
    const bool bHunt = IsValid(ExpeditionRoute) && !ExpeditionRoute->GetHuntTargetInstanceId().IsNone();
    const auto SourceKind = bHunt ? EGirlSaviorUpgradeSourceKind::Elite : EGirlSaviorUpgradeSourceKind::Campfire;
    if (UpgradeRun && !UpgradeRun->CanOfferThreeCards(CaptureExpeditionUpgradeBuild(), SourceKind))
    {
        OutError = bHunt
            ? LOCTEXT("InsufficientEliteStartingCards", "Каталог награды за элитного врага не даёт три подходящие карты для этой вылазки.")
            : LOCTEXT("InsufficientStartingCards", "Каталог костра не даёт три подходящие карты для этой вылазки.");
        return false;
    }
    return true;
}

bool AGirlSaviorCombatEncounter::HasMandatoryExpeditionUpgradeChoice() const
{
    return UpgradeRun && (UpgradeRun->HasQueuedRewards() || UpgradeRun->GetPendingOffer());
}

void AGirlSaviorCombatEncounter::QueueCampfireUpgrade(FGuid RunId, FName SourceId)
{
    auto* Pawn = Hero.Get();
    auto* Controller = Pawn ? Cast<AGirlSaviorPlayerController>(Pawn->GetController()) : nullptr;
    const auto* Campfire = IsValid(ExpeditionRoute) ? ExpeditionRoute->FindCampfireBySource(SourceId) : nullptr;
    if (!UpgradeRun || !Controller || RunState != EGirlSaviorRunState::Active || RunId != CampRunId
        || !IsValid(Campfire) || !Campfire->IsBoundToCurrentRun(*this)
        || Campfire->GetCampfirePhase() != EGirlSaviorCampfirePhase::Burning
        || !UpgradeRun->TryQueueReward(RunId, {EGirlSaviorUpgradeSourceKind::Campfire, SourceId}))
    {
        return;
    }
    ScheduleExpeditionUpgradeChoice(Controller);
}

void AGirlSaviorCombatEncounter::RollEliteUpgradeReward(FGuid RunId, FName TargetInstanceId, const FText& TargetDisplayName)
{
    if (!UpgradeRun || RunState != EGirlSaviorRunState::Active || RunId != CampRunId
        || !IsValid(ExpeditionRoute) || (ExpeditionRoute->GetHuntTargetInstanceId() != TargetInstanceId
            && !ExpeditionRoute->SideChallenges.ContainsByPredicate([TargetInstanceId](const auto& Entry)
                { return Entry.Role == TEXT("SpurElite") && Entry.RoomId == TargetInstanceId; }))
        || !UpgradeRun->TryRollEliteReward(RunId, TargetInstanceId, TargetDisplayName))
    {
        return;
    }

    auto* Pawn = Hero.Get();
    ScheduleExpeditionUpgradeChoice(Pawn ? Cast<AGirlSaviorPlayerController>(Pawn->GetController()) : nullptr);
}

void AGirlSaviorCombatEncounter::ScheduleExpeditionUpgradeChoice(AGirlSaviorPlayerController* Controller)
{
    if (Controller && !UpgradeModalController.IsValid())
    {
        UpgradeModalController = Controller;
        bUpgradeInputWasAvailable = Controller->GetGameplayInputAvailable();
        Controller->SetGameplayInputAvailable(false);
    }
    ObserveExpeditionUpgradeWorldTick();
}

void AGirlSaviorCombatEncounter::ObserveExpeditionUpgradeWorldTick()
{
    if (!UpgradeWorldTickHandle.IsValid())
    {
        UpgradeWorldTickHandle = FWorldDelegates::OnWorldTickEnd.AddUObject(this, &ThisClass::UpdateExpeditionUpgradePresentation);
    }
}

void AGirlSaviorCombatEncounter::UpdateExpeditionUpgradePresentation(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
    if (World != GetWorld() || World->bIsTearingDown || !UpgradeRun || RunState != EGirlSaviorRunState::Active)
    {
        return;
    }

    // This boundary also runs while paused. Enemy attacks and terminal arbitration have finished.
    auto* Controller = UpgradeModalController.Get();
    if (UpgradeModal != EUpgradeModal::None)
    {
        if (!Controller || !Controller->GetPawn() || !World->IsPaused())
        {
            EnterExpeditionUpgradeRecovery(Controller, LOCTEXT("UpgradeOwnerLost", "Управление героем потеряно во время выбора."));
            return;
        }
        auto* HUD = UpgradeModalHUD.Get();
        const auto* ModalWidget = !HUD ? nullptr : UpgradeModal == EUpgradeModal::Choice
            ? static_cast<const UUserWidget*>(HUD->GetExpeditionUpgradeChoiceWidget())
            : static_cast<const UUserWidget*>(HUD->GetExpeditionActiveUpgradesWidget());
        if (!ModalWidget || !ModalWidget->IsInViewport() || Controller->GetHUD() != HUD)
        {
            if (UpgradeModal == EUpgradeModal::Inspector)
            {
                CloseExpeditionUpgradeInspector();
            }
            else
            {
                EnterExpeditionUpgradeRecovery(Controller, LOCTEXT("UpgradeViewLost", "Окно выбора усиления стало недоступно."));
            }
            return;
        }
        if (Controller->GetPawn() == Hero.Get())
        {
            if (UpgradeModalPossessionRevision != Controller->GetPossessionRevision())
            {
                UpgradeModalPossessionRevision = Controller->GetPossessionRevision();
                HUD->FocusExpeditionUpgradeModal();
            }
            return;
        }
        if (!TryRebindHero(Controller->GetPawn()))
        {
            EnterExpeditionUpgradeRecovery(Controller, LOCTEXT("UpgradeRebindFailed", "Не удалось восстановить героя во время выбора."));
            return;
        }
        Controller->SetGameplayInputAvailable(false);
        UpgradeModalPossessionRevision = Controller->GetPossessionRevision();
        FText Error;
        if ((UpgradeModal == EUpgradeModal::Choice
            ? !ShowNextExpeditionUpgradeChoice(*HUD, Error)
            : !HUD->ShowExpeditionActiveUpgrades(*this)))
        {
            EnterExpeditionUpgradeRecovery(Controller, Error);
            return;
        }
        HUD->FocusExpeditionUpgradeModal();
        return;
    }
    if (World->IsPaused() || !HasMandatoryExpeditionUpgradeChoice() || ShouldDeferUpgradeForCheckpoint())
    {
        return;
    }
    auto* Pawn = Hero.Get();
    if (!Pawn || !Pawn->GetDamageReceiver()->IsAlive())
    {
        EnterExpeditionUpgradeRecovery(Controller, LOCTEXT("UpgradeHeroMissing", "Не удалось найти героя для выдачи усиления."));
        return;
    }
    Controller = Cast<AGirlSaviorPlayerController>(Pawn->GetController());
    auto* HUD = Controller ? Cast<AGirlSaviorCombatHUD>(Controller->GetHUD()) : nullptr;
    if (!Controller || !Controller->IsLocalController() || Controller->GetPawn() != Pawn || !HUD)
    {
        EnterExpeditionUpgradeRecovery(Controller, LOCTEXT("UpgradeHUDMissing", "Не удалось открыть окно усилений."));
        return;
    }
    if (UpgradeModalController.Get() != Controller)
    {
        if (auto* PreviousController = UpgradeModalController.Get())
        {
            PreviousController->SetGameplayInputAvailable(bUpgradeInputWasAvailable);
        }
        UpgradeModalController = Controller;
        bUpgradeInputWasAvailable = Controller->GetGameplayInputAvailable();
    }
    UpgradeModalHUD = HUD;
    FText Error;
    if (!ShowNextExpeditionUpgradeChoice(*HUD, Error) || !AcquireExpeditionUpgradePause(*Controller))
    {
        EnterExpeditionUpgradeRecovery(Controller, Error);
        return;
    }
    UpgradeModal = EUpgradeModal::Choice;
    UpgradeModalPossessionRevision = Controller->GetPossessionRevision();
    HUD->FocusExpeditionUpgradeModal();
}

bool AGirlSaviorCombatEncounter::ShowNextExpeditionUpgradeChoice(AGirlSaviorCombatHUD& HUD, FText& OutError)
{
    const auto Build = CaptureExpeditionUpgradeBuild();
    if (!UpgradeRun->GetPendingOffer() && !UpgradeRun->TryResolveNextOffer(Build, OutError))
    {
        return false;
    }
    for (const FName CardId : UpgradeRun->GetPendingOffer()->CardIds)
    {
        const auto* Card = UpgradeRun->FindCard(CardId);
        if (!Card || !ProjectImprovedValue(Build, *Card).IsSet())
        {
            OutError = LOCTEXT("UpgradeHeroIncompatible", "Карты из предложения больше не подходят герою.");
            return false;
        }
    }
    const bool bShown = HUD.ShowExpeditionUpgradeChoice(*this);
    if (bShown && UpgradeModal == EUpgradeModal::Choice)
    {
        HUD.FocusExpeditionUpgradeModal();
    }
    return bShown;
}

bool AGirlSaviorCombatEncounter::AcquireExpeditionUpgradePause(AGirlSaviorPlayerController& Controller)
{
    if (GetWorld()->IsPaused())
    {
        return false;
    }
    Controller.SetGameplayInputAvailable(false);
    Controller.FlushPressedKeys();
    bOwnsUpgradePause = true;
    if (!Controller.SetPause(true, FCanUnpause::CreateUObject(this, &ThisClass::CanReleaseExpeditionUpgradePause)))
    {
        bOwnsUpgradePause = false;
        return false;
    }
    return GetWorld()->IsPaused();
}

bool AGirlSaviorCombatEncounter::TryOpenExpeditionUpgradeInspector(AGirlSaviorPlayerController& Controller)
{
    const auto* Pawn = Hero.Get();
    if (!UpgradeRun || UpgradeModal != EUpgradeModal::None || HasMandatoryExpeditionUpgradeChoice()
        || RunState != EGirlSaviorRunState::Active || GetWorld()->IsPaused() || !Pawn
        || (IsValid(ExpeditionRoute) && ExpeditionRoute->HasPendingExtractionRequest())
        || !Pawn->GetDamageReceiver()->IsAlive() || Controller.GetPawn() != Pawn || !Controller.IsLocalController())
    {
        return false;
    }
    auto* HUD = Cast<AGirlSaviorCombatHUD>(Controller.GetHUD());
    if (!HUD || !HUD->ShowExpeditionActiveUpgrades(*this))
    {
        return false;
    }
    UpgradeModalController = &Controller;
    UpgradeModalHUD = HUD;
    bUpgradeInputWasAvailable = Controller.GetGameplayInputAvailable();
    if (!AcquireExpeditionUpgradePause(Controller))
    {
        ReleaseExpeditionUpgradePresentation(true);
        return false;
    }
    UpgradeModal = EUpgradeModal::Inspector;
    UpgradeModalPossessionRevision = Controller.GetPossessionRevision();
    HUD->FocusExpeditionUpgradeModal();
    ObserveExpeditionUpgradeWorldTick();
    return true;
}

void AGirlSaviorCombatEncounter::CloseExpeditionUpgradeInspector()
{
    if (UpgradeModal == EUpgradeModal::Inspector)
    {
        ReleaseExpeditionUpgradePresentation(true);
        if (HasMandatoryExpeditionUpgradeChoice())
        {
            ObserveExpeditionUpgradeWorldTick();
        }
    }
}

void AGirlSaviorCombatEncounter::ReleaseExpeditionUpgradePresentation(bool bRestoreGameplay)
{
    if (UpgradeWorldTickHandle.IsValid())
    {
        FWorldDelegates::OnWorldTickEnd.Remove(UpgradeWorldTickHandle);
        UpgradeWorldTickHandle.Reset();
    }
    if (auto* HUD = UpgradeModalHUD.Get())
    {
        HUD->HideExpeditionUpgradeModal();
    }
    auto* Controller = UpgradeModalController.Get();
    if (bRestoreGameplay && Controller && RunState == EGirlSaviorRunState::Active)
    {
        Controller->FlushPressedKeys();
        Controller->RestoreGameplayInputMode();
        UWidgetBlueprintLibrary::SetFocusToGameViewport();
        Controller->SetGameplayInputAvailable(bUpgradeInputWasAvailable);
    }
    if (bPreserveCheckpointDashForUpgrade)
    {
        bPreserveCheckpointDashForUpgrade = false;
        if (Controller) { Controller->SetCheckpointDashProtectedFromInputReset(false); }
    }
    if (bOwnsUpgradePause)
    {
        bOwnsUpgradePause = false;
        if (auto* World = GetWorld(); World && !World->bIsTearingDown)
        {
            if (auto* Mode = World->GetAuthGameMode())
            {
                Mode->ClearPause();
            }
        }
    }
    UpgradeModal = EUpgradeModal::None;
    UpgradeModalController.Reset();
    UpgradeModalHUD.Reset();
    bUpgradeInputWasAvailable = false;
}

void AGirlSaviorCombatEncounter::EnterExpeditionUpgradeRecovery(AGirlSaviorPlayerController* Controller, const FText& Error)
{
    const FText Reason = Error.IsEmpty() ? LOCTEXT("UpgradePresentationFailed", "Не удалось показать выбор усиления.") : Error;
    UE_LOG(LogGirlSaviorUpgrades, Error, TEXT("Upgrade presentation failed: run=%s reason=%s"),
        *CampRunId.ToString(), *Reason.ToString());
    EnterCampRecovery(Controller, Reason);
}

#undef LOCTEXT_NAMESPACE
