#include "Encounters/GirlSaviorCombatHUD.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "UObject/ConstructorHelpers.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Characters/GirlSaviorDashSettings.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Components/Button.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Encounters/GirlSaviorExpeditionExperienceWidget.h"
#include "Encounters/GirlSaviorExpeditionBagWidget.h"
#include "Encounters/GirlSaviorExpeditionUpgradeWidgets.h"
#include "Encounters/GirlSaviorLootFeedWidget.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/GameViewportClient.h"
#include "Engine/GameInstance.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/GirlSaviorFixedTestExpedition.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Support/GirlSaviorSupportRun.h"
#include "TimerManager.h"
#include "Widgets/SViewport.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCombatHUD"

AGirlSaviorCombatHUD::AGirlSaviorCombatHUD()
{
    PrimaryActorTick.bTickEvenWhenPaused = true;
    static ConstructorHelpers::FClassFinder<UGirlSaviorCampPauseMenuWidget> PausePresenter(
        TEXT("/Game/Blueprints/Camp/UI/WBP_CampPauseMenu"));
    CheckpointPauseClass = PausePresenter.Class;
}

void AGirlSaviorCombatHUD::ReleasePresentation()
{
    HideCheckpointPause();
    HideExpeditionUpgradeModal();
    UnbindEncounter();
    RemovePresentation();
}

namespace
{
const FLinearColor DashUnavailableColor(0.55f, 0.61f, 0.65f);
const FLinearColor ReadyColor(0.74f, 0.84f, 0.78f);
const FLinearColor ProtectedColor(0.35f, 0.85f, 0.96f);
const FLinearColor CooldownColor(0.93f, 0.64f, 0.38f);

template<typename TWidget>
TWidget* CreateAttachedWidget(APlayerController* Controller, ULocalPlayer& LocalPlayer,
    UGameViewportSubsystem& Viewport, TSubclassOf<TWidget> AuthoredClass, int32 ZOrder)
{
    const auto TryClass = [&](UClass* WidgetClass) -> TWidget*
    {
        if (!WidgetClass || WidgetClass->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
        {
            return nullptr;
        }
        TWidget* Widget = CreateWidget<TWidget>(Controller, WidgetClass);
        FGameViewportWidgetSlot Slot = Viewport.GetWidgetSlot(Widget);
        Slot.ZOrder = ZOrder;
        if (Widget && Viewport.AddWidgetForPlayer(Widget, &LocalPlayer, Slot) && Widget->IsInViewport())
        {
            return Widget;
        }
        if (Widget)
        {
            Widget->RemoveFromParent();
        }
        return nullptr;
    };
    if (AuthoredClass && AuthoredClass.Get() != TWidget::StaticClass())
    {
        if (TWidget* AuthoredWidget = TryClass(AuthoredClass.Get()))
        {
            return AuthoredWidget;
        }
    }
    return TryClass(TWidget::StaticClass());
}

FText GetDefeatCause(const AGirlSaviorCombatEncounter& Encounter)
{
    const FText& Cause = Encounter.GetDefeatResult().Spec.Cause;
    return Cause.IsEmpty() ? LOCTEXT("UnknownCause", "Смертельное попадание") : Cause;
}

FText GetExpeditionResultText(const AGirlSaviorCombatEncounter& Encounter)
{
    const auto* Route = Encounter.GetBoundExpeditionRoute();
    if (!Route)
    {
        return FText::GetEmpty();
    }
    const FGirlSaviorExpeditionOutcome& Outcome = Route->GetOutcome();
    FText ObjectiveResult;
    if (Outcome.WeaponStatus == EGirlSaviorExpeditionWeaponOutcome::Extracted)
    {
        ObjectiveResult = FText::Format(LOCTEXT("WeaponUnlocked", "Оружие открыто · {0}"), Outcome.WeaponName);
    }
    else if (Outcome.WeaponStatus == EGirlSaviorExpeditionWeaponOutcome::Lost)
    {
        ObjectiveResult = FText::Format(LOCTEXT("WeaponLost", "Оружие потеряно · {0}"), Outcome.WeaponName);
    }
    else if (!Outcome.bObjectiveCompleted)
    {
        ObjectiveResult = LOCTEXT("SearchIncomplete", "Цель не выполнена");
    }
    if (Outcome.CreditedResourceUnits == 0)
    {
        return ObjectiveResult;
    }
    const FText Materials = FText::Format(LOCTEXT("ResourcesStored", "Материалы на склад · {0}"),
        FText::AsNumber(Outcome.CreditedResourceUnits));
    return ObjectiveResult.IsEmpty() ? Materials
        : FText::Format(LOCTEXT("ExpeditionWithResources", "{0}\n{1}"), ObjectiveResult, Materials);
}
}

void AGirlSaviorCombatHUD::BeginPlay()
{
    Super::BeginPlay();
    const auto* Controller = GetOwningPlayerController();
    if (!Controller || !Controller->IsLocalController())
    {
        return;
    }
    if (!Encounter.IsValid())
    {
        // Isolated fixture maps still use the native widgets without a feedback presenter.
        for (TActorIterator<AGirlSaviorCombatEncounter> It(GetWorld()); It; ++It)
        {
            ConfigurePresentation(**It, nullptr, nullptr);
            break;
        }
    }
}

void AGirlSaviorCombatHUD::ConfigurePresentation(AGirlSaviorCombatEncounter& InEncounter,
    TSubclassOf<UGirlSaviorCombatVitalsWidget> InVitalsClass,
    TSubclassOf<UGirlSaviorCombatOutcomeWidget> InOutcomeClass,
    TSubclassOf<UGirlSaviorExpeditionUpgradeChoiceWidget> InUpgradeChoiceClass,
    TSubclassOf<UGirlSaviorExpeditionActiveUpgradesWidget> InActiveUpgradesClass)
{
    UClass* ResolvedVitalsClass = InVitalsClass ? InVitalsClass.Get() : UGirlSaviorCombatVitalsWidget::StaticClass();
    UClass* ResolvedOutcomeClass = InOutcomeClass ? InOutcomeClass.Get() : UGirlSaviorCombatOutcomeWidget::StaticClass();
    if (Encounter.Get() == &InEncounter && VitalsClass.Get() == ResolvedVitalsClass
        && OutcomeClass.Get() == ResolvedOutcomeClass && UpgradeChoiceClass == InUpgradeChoiceClass
        && ActiveUpgradesClass == InActiveUpgradesClass && IsPresentationAttached())
    {
        return;
    }
    if (Encounter.Get() != &InEncounter)
    {
        HideExpeditionUpgradeModal();
    }
    UnbindEncounter();
    Encounter = &InEncounter;
    VitalsClass = ResolvedVitalsClass;
    OutcomeClass = ResolvedOutcomeClass;
    UpgradeChoiceClass = InUpgradeChoiceClass;
    ActiveUpgradesClass = InActiveUpgradesClass;
    InEncounter.OnExperienceAwarded.AddUObject(this, &ThisClass::HandleExperienceAwarded);
    InEncounter.OnHeroChanged.AddUObject(this, &ThisClass::BindHero);
    InEncounter.OnRunStateChanged.AddUObject(this, &ThisClass::HandleRunStateChanged);
    InEncounter.OnSupportChanged.AddUObject(this, &ThisClass::RefreshSupportReadouts);
    if (auto* Session = UGameInstance::GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>(GetGameInstance()))
    {
        Session->OnTravelRequestFailed.AddUObject(this, &ThisClass::HandleTravelRequestFailed);
    }
    RebuildPresentation();
}

bool AGirlSaviorCombatHUD::ShowExpeditionUpgradeChoice(AGirlSaviorCombatEncounter& InEncounter)
{
    const auto* Run = InEncounter.GetExpeditionUpgradeRun();
    const auto* Offer = Run ? Run->GetPendingOffer() : nullptr;
    auto* Controller = GetOwningPlayerController();
    auto* LocalPlayer = Controller ? Controller->GetLocalPlayer() : nullptr;
    auto* Viewport = UGameViewportSubsystem::Get();
    if (Encounter.Get() != &InEncounter || !Offer || !LocalPlayer || !LocalPlayer->ViewportClient || !Viewport
        || GetWorld()->bIsTearingDown)
    {
        return false;
    }
    if (!UpgradeChoiceWidget || !UpgradeChoiceWidget->IsInViewport())
    {
        UpgradeChoiceWidget = CreateAttachedWidget(Controller, *LocalPlayer, *Viewport, UpgradeChoiceClass, 25);
    }
    if (!UpgradeChoiceWidget || !UpgradeChoiceWidget->SetOffer(InEncounter, *Offer))
    {
        HideExpeditionUpgradeModal();
        return false;
    }
    if (ActiveUpgradesWidget)
    {
        ActiveUpgradesWidget->RemoveFromParent();
        ActiveUpgradesWidget = nullptr;
    }
    return true;
}

bool AGirlSaviorCombatHUD::ShowExpeditionActiveUpgrades(AGirlSaviorCombatEncounter& InEncounter)
{
    auto* Controller = Cast<AGirlSaviorPlayerController>(GetOwningPlayerController());
    auto* LocalPlayer = Controller ? Controller->GetLocalPlayer() : nullptr;
    auto* Viewport = UGameViewportSubsystem::Get();
    if (Encounter.Get() != &InEncounter || !InEncounter.GetExpeditionUpgradeRun() || UpgradeChoiceWidget
        || !LocalPlayer || !LocalPlayer->ViewportClient || !Viewport || GetWorld()->bIsTearingDown)
    {
        return false;
    }
    if (!ActiveUpgradesWidget || !ActiveUpgradesWidget->IsInViewport())
    {
        ActiveUpgradesWidget = CreateAttachedWidget(Controller, *LocalPlayer, *Viewport, ActiveUpgradesClass, 25);
    }
    if (!ActiveUpgradesWidget)
    {
        return false;
    }
    ActiveUpgradesWidget->SetBuild(InEncounter, Controller->GetExpeditionUpgradesKey());
    return true;
}

void AGirlSaviorCombatHUD::HideExpeditionUpgradeModal()
{
    if (UpgradeChoiceWidget)
    {
        UpgradeChoiceWidget->RemoveFromParent();
        UpgradeChoiceWidget = nullptr;
    }
    if (ActiveUpgradesWidget)
    {
        ActiveUpgradesWidget->RemoveFromParent();
        ActiveUpgradesWidget = nullptr;
    }
}

void AGirlSaviorCombatHUD::FocusExpeditionUpgradeModal()
{
    if (CheckpointPauseWidget) return;
    auto* Controller = GetOwningPlayerController();
    UWidget* Target = nullptr;
    if (UpgradeChoiceWidget && UpgradeChoiceWidget->IsInViewport())
    {
        Target = UpgradeChoiceWidget->GetModalFocusTarget();
    }
    else if (ActiveUpgradesWidget && ActiveUpgradesWidget->IsInViewport())
    {
        Target = ActiveUpgradesWidget->GetModalFocusTarget();
    }
    if (Controller && Target)
    {
        Controller->bShowMouseCursor = true;
        FInputModeUIOnly Mode;
        Mode.SetWidgetToFocus(Target->TakeWidget());
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        Controller->SetInputMode(Mode);
        Target->SetUserFocus(Controller);
    }
}

void AGirlSaviorCombatHUD::RefreshExpeditionUpgradeStrip()
{
    if (!VitalsWidget)
    {
        return;
    }
    const auto* Current = Encounter.Get();
    const auto* Run = Current && BoundHero.IsValid() && Current->GetRunState() == EGirlSaviorRunState::Active
        ? Current->GetExpeditionUpgradeRun() : nullptr;
    const auto* Controller = Cast<AGirlSaviorPlayerController>(GetOwningPlayerController());
    VitalsWidget->SetExpeditionUpgradeStrip(Run, Controller ? Controller->GetExpeditionUpgradesKey() : FKey());
}

void AGirlSaviorCombatHUD::RebuildPresentation()
{
    RemovePresentation();
    NextPresentationRetrySeconds = FPlatformTime::Seconds() + 0.25;
    APlayerController* Controller = GetOwningPlayerController();
    ULocalPlayer* LocalPlayer = Controller ? Controller->GetLocalPlayer() : nullptr;
    auto* Viewport = UGameViewportSubsystem::Get();
    if (!Encounter.IsValid() || !LocalPlayer || !LocalPlayer->ViewportClient || !Viewport || GetWorld()->bIsTearingDown)
    {
        return;
    }
    VitalsWidget = CreateAttachedWidget(Controller, *LocalPlayer, *Viewport, VitalsClass, 20);
    OutcomeWidget = CreateAttachedWidget(Controller, *LocalPlayer, *Viewport, OutcomeClass, 30);
    if (!IsPresentationAttached())
    {
        RemovePresentation();
        return;
    }
    VitalsWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
    OutcomeWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    OutcomeWidget->OnRetryRequested.AddUObject(this, &ThisClass::HandleRetry);

    BindHero(Encounter->GetHero());
    HandleRunStateChanged(Encounter->GetRunState());

    // Retry reuses the game viewport. Return focus there once the new HUD exists.
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &ThisClass::FocusGameplayViewport));
}

bool AGirlSaviorCombatHUD::IsPresentationAttached() const
{
    return IsValid(VitalsWidget) && VitalsWidget->IsInViewport() && IsValid(OutcomeWidget) && OutcomeWidget->IsInViewport();
}

void AGirlSaviorCombatHUD::RemovePresentation()
{
    ReleaseOutcomeFocus();
    UnbindExpeditionLoot();
    if (VitalsWidget)
    {
        VitalsWidget->SetExpeditionReadout({});
        VitalsWidget->RemoveFromParent();
        VitalsWidget = nullptr;
    }
    if (OutcomeWidget)
    {
        OutcomeWidget->OnRetryRequested.RemoveAll(this);
        OutcomeWidget->RemoveFromParent();
        OutcomeWidget = nullptr;
    }
}

void AGirlSaviorCombatHUD::UnbindEncounter()
{
    if (auto* Session = UGameInstance::GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>(GetGameInstance()))
    {
        Session->OnTravelRequestFailed.RemoveAll(this);
    }
    if (AGirlSaviorCombatEncounter* Current = Encounter.Get())
    {
        Current->OnExperienceAwarded.RemoveAll(this);
        Current->OnHeroChanged.RemoveAll(this);
        Current->OnRunStateChanged.RemoveAll(this);
        Current->OnSupportChanged.RemoveAll(this);
    }
    Encounter.Reset();
    BindHero(nullptr);
}

// Health and barrier are sampled once on possession, then updated together by the committed damage event.
void AGirlSaviorCombatHUD::BindHero(AGirlSaviorCharacter* Hero)
{
    if (auto* Previous = BoundHero.Get())
    {
        Previous->MovementModeChangedDelegate.RemoveDynamic(this, &ThisClass::HandleMovementModeChanged);
    }
    if (auto* PreviousReceiver = Receiver.Get())
    {
        PreviousReceiver->OnDamageResolved.RemoveDynamic(this, &ThisClass::HandleDamageResolved);
        PreviousReceiver->OnBarrierChanged.RemoveAll(this);
        PreviousReceiver->OnVitalsChanged.RemoveAll(this);
    }
    if (auto* PreviousFire = FireComponent.Get())
    {
        PreviousFire->OnWeaponChanged.RemoveAll(this);
    }
    BoundHero = Hero;
    Receiver = Hero ? Hero->GetDamageReceiver() : nullptr;
    FireComponent = Hero ? Hero->GetFireComponent() : nullptr;
    if (auto* CurrentFire = FireComponent.Get())
    {
        CurrentFire->OnWeaponChanged.AddUObject(this, &ThisClass::HandleWeaponChanged);
    }
    if (Hero)
    {
        Hero->MovementModeChangedDelegate.AddUniqueDynamic(this, &ThisClass::HandleMovementModeChanged);
    }
    auto* Current = Receiver.Get();
    if (Current)
    {
        Current->OnDamageResolved.AddUniqueDynamic(this, &ThisClass::HandleDamageResolved);
        Current->OnBarrierChanged.AddUObject(this, &ThisClass::RefreshVitalsFromReceiver);
        Current->OnVitalsChanged.AddUObject(this, &ThisClass::RefreshVitalsFromReceiver);
    }
    if (VitalsWidget)
    {
        VitalsWidget->SetVisibility(Current ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        if (Current)
        {
            VitalsWidget->SetVitals(Current->GetHealth(), Current->GetMaxHealth(),
                Current->GetBarrier(), Current->GetMaxBarrier());
        }
        else
        {
            VitalsWidget->SetVitals(0.0, 0.0, 0.0, 0.0);
        }
    }
    DashReadout = EDashReadout::Unset;
    CacheDashDeadline();
    RefreshDash();
    RefreshWeaponView();
    RefreshExpeditionLootBinding();
    ResetExperienceProjection();
    RefreshSupportReadouts();
    RefreshExpeditionUpgradeStrip();
}

UGirlSaviorExpeditionBagWidget* AGirlSaviorCombatHUD::GetExpeditionBagWidget() const
{
    return VitalsWidget ? VitalsWidget->GetExpeditionBagWidget() : nullptr;
}

UGirlSaviorLootFeedWidget* AGirlSaviorCombatHUD::GetLootFeedWidget() const
{
    return VitalsWidget ? VitalsWidget->GetLootFeedWidget() : nullptr;
}

void AGirlSaviorCombatHUD::RefreshExpeditionLootBinding()
{
    auto* CurrentEncounter = Encounter.Get();
    auto* Controller = Cast<AGirlSaviorPlayerController>(GetOwningPlayerController());
    auto* Loot = CurrentEncounter ? &CurrentEncounter->GetExpeditionLoot() : nullptr;
    if (!Loot || !BoundHero.IsValid() || !Controller || !VitalsWidget)
    {
        UnbindExpeditionLoot();
        return;
    }
    if (BoundLoot.Get() != Loot || BagController.Get() != Controller)
    {
        UnbindExpeditionLoot();
        BoundLoot = Loot;
        BagController = Controller;
        Loot->OnLootCommitted.AddUObject(this, &ThisClass::HandleLootCommitted);
        Loot->OnRunLootStateReplaced.AddUObject(this, &ThisClass::HandleRunLootStateReplaced);
        Controller->OnExpeditionBagInputChanged.AddUObject(this, &ThisClass::RefreshExpeditionBagInput);
        RefreshExpeditionBagLayout();
        HandleRunLootStateReplaced();
    }
    RefreshExpeditionBagInput();
}

void AGirlSaviorCombatHUD::UnbindExpeditionLoot()
{
    if (auto* Loot = BoundLoot.Get())
    {
        Loot->OnLootCommitted.RemoveAll(this);
        Loot->OnRunLootStateReplaced.RemoveAll(this);
    }
    if (auto* Controller = BagController.Get())
    {
        Controller->OnExpeditionBagInputChanged.RemoveAll(this);
    }
    BoundLoot.Reset();
    BagController.Reset();
    HandleRunLootStateReplaced();
}

void AGirlSaviorCombatHUD::HandleRunLootStateReplaced()
{
    ResetExperienceProjection();
    ResetLootFeed();
    if (auto* Widget = GetExpeditionBagWidget())
    {
        const auto* Loot = BoundLoot.Get();
        if (Loot && Loot->HasActiveRun() && Loot->GetMaterialTable())
        {
            RefreshExpeditionBagView();
            Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        else
        {
            Widget->SetBagHeld(false);
            Widget->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
}

void AGirlSaviorCombatHUD::RefreshExpeditionBagView()
{
    const auto* Loot = BoundLoot.Get();
    const auto* Current = Encounter.Get();
    auto* Widget = GetExpeditionBagWidget();
    if (Loot && Loot->GetMaterialTable() && Current && Widget)
    {
        Widget->SetBagView(UGirlSaviorExpeditionBagWidget::BuildView(Loot->GetBagState(), *Loot->GetMaterialTable(),
            Current->GetExpeditionLootWeaponTable(), Loot->GetOrdinaryMaterialId()));
    }
}

void AGirlSaviorCombatHUD::HandleLootCommitted(const FGirlSaviorLootCommit& Commit)
{
    const auto* Current = Encounter.Get();
    const auto* Loot = BoundLoot.Get();
    if (!Current || !Loot || !Loot->GetMaterialTable() || Commit.RunId != Current->GetCampRunId())
    {
        return;
    }
    RefreshExpeditionBagView();
    if (auto* Feed = GetLootFeedWidget(); Feed && Current->GetRunState() == EGirlSaviorRunState::Active)
    {
        Feed->AddCommit(Commit, *Loot->GetMaterialTable(), Current->GetExpeditionLootWeaponTable());
        ScheduleLootFeedExpiry();
    }
}

void AGirlSaviorCombatHUD::ResetExperienceProjection()
{
    auto* Widget = VitalsWidget ? VitalsWidget->GetExperienceWidget() : nullptr;
    if (Widget)
    {
        const auto* Current = Encounter.Get();
        const bool bCanShowProgress = Current && BoundHero.IsValid()
            && (Current->GetRunState() == EGirlSaviorRunState::Waiting || Current->GetRunState() == EGirlSaviorRunState::Active);
        Widget->ResetProjection(bCanShowProgress ? Current->GetExperienceView() : TOptional<FGirlSaviorHeroLevelView>());
    }
}

void AGirlSaviorCombatHUD::HandleExperienceAwarded(const FGirlSaviorExperienceAward& Award)
{
    auto* Widget = VitalsWidget ? VitalsWidget->GetExperienceWidget() : nullptr;
    if (Widget && BoundHero.IsValid() && Encounter.IsValid() && Encounter->GetRunState() == EGirlSaviorRunState::Active)
    {
        Widget->ShowAward(Award);
    }
}

void AGirlSaviorCombatHUD::ResetLootFeed()
{
    if (auto* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(LootFeedExpiry);
    }
    if (auto* Feed = GetLootFeedWidget())
    {
        Feed->ResetFeed();
    }
}

void AGirlSaviorCombatHUD::ScheduleLootFeedExpiry()
{
    const auto* Feed = GetLootFeedWidget();
    auto* World = GetWorld();
    if (!World)
    {
        return;
    }
    auto& Timers = World->GetTimerManager();
    if (!Feed || Feed->GetEntries().IsEmpty())
    {
        Timers.ClearTimer(LootFeedExpiry);
        return;
    }
    double EarliestExpiry = Feed->GetEntries()[0].ExpiresAtGameSeconds;
    for (const auto& Entry : Feed->GetEntries())
    {
        EarliestExpiry = FMath::Min(EarliestExpiry, Entry.ExpiresAtGameSeconds);
    }
    const float Delay = static_cast<float>(FMath::Max(0.001, EarliestExpiry - World->GetTimeSeconds()));
    Timers.SetTimer(LootFeedExpiry, this, &ThisClass::ExpireLootFeedRows, Delay, false);
}

void AGirlSaviorCombatHUD::ExpireLootFeedRows()
{
    auto* Feed = GetLootFeedWidget();
    const auto* World = GetWorld();
    if (Feed && World)
    {
        Feed->RemoveExpired(World->GetTimeSeconds());
        ScheduleLootFeedExpiry();
    }
}

void AGirlSaviorCombatHUD::RefreshExpeditionBagInput()
{
    const auto* Controller = BagController.Get();
    if (auto* Widget = GetExpeditionBagWidget(); Controller && Widget)
    {
        Widget->SetBagKeyText(Controller->GetExpeditionBagKeyText());
        Widget->SetBagHeld(Controller->IsExpeditionBagHeld());
    }
}

void AGirlSaviorCombatHUD::RefreshExpeditionBagLayout()
{
    const auto* Controller = BagController.Get();
    if (auto* Widget = GetExpeditionBagWidget(); Controller && Widget)
    {
        int32 Width = 0;
        int32 Height = 0;
        Controller->GetViewportSize(Width, Height);
        Widget->SetCompactLayout(Height > 0 && Height < 900);
    }
}

// Sample after binding so the HUD reflects a configured hero before the first switch.
void AGirlSaviorCombatHUD::RefreshWeaponView()
{
    if (VitalsWidget)
    {
        const auto* Fire = FireComponent.Get();
        VitalsWidget->SetWeaponView(Fire && Fire->bUsesExpeditionWeapons ? Fire->GetWeaponView() : FGirlSaviorWeaponView{});
    }
}

void AGirlSaviorCombatHUD::HandleWeaponChanged(int32 ActiveIndex)
{
    RefreshWeaponView();
}

void AGirlSaviorCombatHUD::HandleDamageResolved(const FGirlSaviorDamageResult& Result)
{
    if (VitalsWidget && Receiver.IsValid() && Result.Outcome == EGirlSaviorDamageOutcome::Applied)
    {
        VitalsWidget->SetVitals(Result.HealthAfter, Receiver->GetMaxHealth(),
            Result.BarrierAfter, Receiver->GetMaxBarrier());
    }
}

// Barrier and upgrade changes publish vitals without a new hit.
void AGirlSaviorCombatHUD::RefreshVitalsFromReceiver()
{
    if (VitalsWidget && Receiver.IsValid())
    {
        VitalsWidget->SetVitals(Receiver->GetHealth(), Receiver->GetMaxHealth(),
            Receiver->GetBarrier(), Receiver->GetMaxBarrier());
    }
}

void AGirlSaviorCombatHUD::HandleMovementModeChanged(ACharacter* Character, EMovementMode PreviousMode, uint8 PreviousCustomMode)
{
    // Dash writes its cooldown deadline before entering the custom movement mode.
    CacheDashDeadline();
    RefreshDash();
}

void AGirlSaviorCombatHUD::CacheDashDeadline()
{
    const auto* Hero = BoundHero.Get();
    const auto* Move = Hero ? Cast<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement()) : nullptr;
    DashReadyTime = Move ? GetWorld()->GetTimeSeconds() + Move->GetDashCooldownRemaining() : 0.0;
}

void AGirlSaviorCombatHUD::RefreshDash()
{
    if (!VitalsWidget)
    {
        return;
    }
    const auto* Hero = BoundHero.Get();
    const auto* Move = Hero ? Cast<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement()) : nullptr;
    const auto* Controller = Hero ? Cast<AGirlSaviorPlayerController>(Hero->GetController()) : nullptr;
    EDashReadout State = EDashReadout::Unavailable;
    int32 RemainingTenths = 0;
    if (Move && Controller && Encounter.IsValid() && Encounter->GetRunState() == EGirlSaviorRunState::Active
        && Receiver.IsValid() && Receiver->IsAlive() && Controller->CanUseGameplayInput()
        && !Controller->IsInSafeArea() && !Controller->IsMoveInputIgnored())
    {
        if (Move->IsDashing())
        {
            State = Move->IsDashProtected() ? EDashReadout::Protected : EDashReadout::Dashing;
        }
        else if (Move->MovementMode == MOVE_Walking && Move->DashSettings && Move->DashSettings->IsValidForDash())
        {
            const double Remaining = DashReadyTime - GetWorld()->GetTimeSeconds();
            if (Remaining > 0.0)
            {
                State = EDashReadout::Cooldown;
                RemainingTenths = FMath::CeilToInt32(FMath::Min(Remaining * 10.0, double(MAX_int32)));
            }
            else
            {
                State = UGirlSaviorSlipperySurfaces::IsSlidingSurface(Hero)
                    ? EDashReadout::SlipperyFloor : EDashReadout::Ready;
            }
        }
    }
    if (DashReadout == State && DashCooldownTenths == RemainingTenths)
    {
        return;
    }
    DashReadout = State;
    DashCooldownTenths = RemainingTenths;
    switch (State)
    {
    case EDashReadout::SlipperyFloor:
        VitalsWidget->SetDash(FText::GetEmpty(), DashUnavailableColor);
        break;
    case EDashReadout::Ready:
        VitalsWidget->SetDash(LOCTEXT("DashReady", "Рывок готов · Left Shift"), ReadyColor);
        break;
    case EDashReadout::Protected:
        VitalsWidget->SetDash(LOCTEXT("DashProtected", "Защита от прямых атак"), ProtectedColor);
        break;
    case EDashReadout::Dashing:
        VitalsWidget->SetDash(LOCTEXT("Dashing", "Рывок"), ReadyColor);
        break;
    case EDashReadout::Cooldown:
    {
        FNumberFormattingOptions Format;
        Format.SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(1);
        VitalsWidget->SetDash(FText::Format(LOCTEXT("DashCooldown", "Рывок через {0} с"),
            FText::AsNumber(RemainingTenths / 10.0, &Format)), CooldownColor);
        break;
    }
    default:
        VitalsWidget->SetDash(LOCTEXT("DashUnavailable", "Рывок недоступен"), DashUnavailableColor);
        break;
    }
}

void AGirlSaviorCombatHUD::HandleRunStateChanged(EGirlSaviorRunState State)
{
    ResetExperienceProjection();
    if (State != EGirlSaviorRunState::Active)
    {
        HideExpeditionUpgradeModal();
    }
    ReleaseOutcomeFocus();
    RefreshSupportReadouts();
    const bool bPausedForSave = State == EGirlSaviorRunState::ExtractionSavePending && GetWorld()->IsPaused();
    if (State != EGirlSaviorRunState::Active && State != EGirlSaviorRunState::Waiting && !bPausedForSave)
    {
        ResetLootFeed();
    }
    if (OutcomeWidget && Encounter.IsValid())
    {
        if (State == EGirlSaviorRunState::Defeated
            || (State == EGirlSaviorRunState::ExtractionSavePending && Encounter->GetDefeatResult().bKilled))
        {
            OutcomeWidget->ShowDeathNotice(GetDefeatCause(*Encounter.Get()));
        }
        else
        {
            OutcomeWidget->ClearResult();
        }
        RefreshOutcome();
    }
    RefreshDash();
    RefreshExpeditionLootBinding();
    RefreshExpeditionUpgradeStrip();
}

void AGirlSaviorCombatHUD::RefreshSupportReadouts()
{
    if (!VitalsWidget)
    {
        return;
    }
    const auto* Current = Encounter.Get();
    const auto* World = GetWorld();
    if (!Current || !World || !BoundHero.IsValid())
    {
        VitalsWidget->SetSupportAbilityViews({}, 0.0, false);
        VitalsWidget->SetBarrierRechargeSeconds({});
        return;
    }

    const EGirlSaviorRunState State = Current->GetRunState();
    const bool bActive = State == EGirlSaviorRunState::Active;
    const auto* Run = (bActive || State == EGirlSaviorRunState::Waiting) ? Current->GetSupportRun() : nullptr;
    const double Now = World->GetTimeSeconds();
    VitalsWidget->SetSupportAbilityViews(Run ? Run->GetAbilities() : TConstArrayView<FGirlSaviorSupportAbilityState>(), Now, bActive);

    const TOptional<double> RechargeEndsAt = bActive && Run ? Run->GetBarrierRechargeEndsAt() : TOptional<double>();
    TOptional<int64> RechargeSeconds;
    if (RechargeEndsAt.IsSet() && RechargeEndsAt.GetValue() > Now)
    {
        RechargeSeconds = FMath::CeilToInt64(RechargeEndsAt.GetValue() - Now);
    }
    VitalsWidget->SetBarrierRechargeSeconds(RechargeSeconds);
    NextSupportRefreshAt = Now + 0.10;
}

void AGirlSaviorCombatHUD::RefreshOutcome()
{
    if (!IsPresentationAttached() || !Encounter.IsValid() || OutcomeWidget->IsOutcomePanelVisible()
        || !Encounter->IsOutcomeVisible() || Encounter->IsWaitingForAutomaticCampReturn())
    {
        return;
    }
    const auto State = Encounter->GetRunState();
    FText Action;
    if (Encounter->CanReturnToCamp())
    {
        Action = Encounter->GetBoundExpeditionRoute() && State != EGirlSaviorRunState::Recovery
            ? LOCTEXT("RetryCampTravel", "Повторить переход") : LOCTEXT("ReturnToCamp", "В лагерь");
    }
    else if (Encounter->CanRetry())
    {
        Action = LOCTEXT("Retry", "Повторить");
    }
    if (State == EGirlSaviorRunState::ExtractionSavePending)
    {
        if (Encounter->IsSettlementRejected())
        {
            OutcomeWidget->ShowRecovery(Encounter->GetExtractionSaveMessage(), LOCTEXT("QuitSettlement", "Выйти из игры"));
        }
        else
        {
            OutcomeWidget->ShowExtractionSavePending(Encounter->GetExtractionSaveMessage());
        }
    }
    else if (State == EGirlSaviorRunState::Recovery)
    {
        OutcomeWidget->ShowRecovery(Encounter->GetRecoveryMessage(), Action);
    }
    else
    {
        const bool bDefeated = State == EGirlSaviorRunState::Defeated;
        OutcomeWidget->ShowResult(bDefeated, bDefeated ? GetDefeatCause(*Encounter.Get()) : FText::GetEmpty(), Action,
            GetExpeditionResultText(*Encounter.Get()));
        if (!Encounter->GetRecoveryMessage().IsEmpty())
        {
            OutcomeWidget->SetActionFailure(Encounter->GetRecoveryMessage());
        }
    }
    FocusOutcome();
}

void AGirlSaviorCombatHUD::RefreshExpeditionReadout()
{
    if (!VitalsWidget)
    {
        return;
    }
    FGirlSaviorExpeditionInteractionView View;
    if (const auto* BoundEncounter = Encounter.Get(); BoundEncounter && BoundHero.IsValid()
        && (BoundEncounter->GetRunState() == EGirlSaviorRunState::Waiting
            || BoundEncounter->GetRunState() == EGirlSaviorRunState::Active))
    {
        if (const auto* Route = BoundEncounter->GetBoundExpeditionRoute())
        {
            View = Route->GetInteractionView(*BoundHero.Get());
            if (View.EarlyDepositUnits.IsSet() || View.bTerminalPassage)
            {
                View.NextStep = View.bTerminalPassage
                    ? LOCTEXT("FinalPassage", "Поход завершится")
                    : LOCTEXT("EarlyPassage", "Поход отложится · Возврат через ту же дверь");
                View.Prompt = View.bTerminalPassage
                    ? LOCTEXT("LeaveFinalPassage", "Вернуться в Лагерь")
                    : View.EarlyDepositUnits.GetValue() > 0
                        ? LOCTEXT("DepositAndReturn", "Сдать добычу и уйти")
                        : LOCTEXT("ReturnWithoutDeposit", "Уйти налегке");
                const auto* Controller = Cast<AGirlSaviorPlayerController>(GetOwningPlayerController());
                if (Controller && !Controller->GetExpeditionInteractionKeyText().IsEmpty())
                {
                    View.Prompt = FText::Format(LOCTEXT("PassageInput", "{0} · {1}"),
                        Controller->GetExpeditionInteractionKeyText(), View.Prompt);
                }
                View.Status = View.PassageTransferSummary;
                for (const auto* Enemy : BoundEncounter->GetLivingEnemies())
                {
                    if (!IsValid(Enemy) || !IsValid(Enemy->GetAttackComponent())) continue;
                    const auto Phase = Enemy->GetAttackComponent()->GetAttackPhase();
                    if ((Phase == EGirlSaviorEnemyAttackPhase::Preparation || Phase == EGirlSaviorEnemyAttackPhase::Active)
                        && BoundEncounter->CanEnemyEngage(*Enemy))
                    {
                        View.NextStep = FText::Format(LOCTEXT("PassageThreat", "Атака врага!\n{0}"), View.NextStep);
                        break;
                    }
                }
            }
        }
    }
    VitalsWidget->SetExpeditionReadout(View);
}

void AGirlSaviorCombatHUD::HandleTravelRequestFailed(UWorld& OriginWorld, const FText& Error)
{
    if (&OriginWorld == GetWorld() && OutcomeWidget && Encounter.IsValid() && Encounter->CanReturnToCamp())
    {
        RefreshOutcome();
        OutcomeWidget->SetActionFailure(Error);
        FocusOutcome();
    }
}

// The visible action owns focus. A token without a trusted return still has a diagnostic panel.
void AGirlSaviorCombatHUD::FocusOutcome()
{
    auto* Controller = GetOwningPlayerController();
    UButton* Action = IsPresentationAttached() ? OutcomeWidget->GetRetryButton() : nullptr;
    if (Controller && Action && OutcomeWidget->IsOutcomePanelVisible() && !OutcomeWidget->GetDisplayedActionLabel().IsEmpty()
        && Action->IsVisible() && Action->GetIsEnabled())
    {
        Controller->bShowMouseCursor = true;
        FInputModeUIOnly Mode;
        Mode.SetWidgetToFocus(Action->TakeWidget());
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        Controller->SetInputMode(Mode);
        Action->SetUserFocus(Controller);
        bOwnsOutcomeFocus = true;
    }
}

void AGirlSaviorCombatHUD::ReleaseOutcomeFocus()
{
    if (!bOwnsOutcomeFocus)
    {
        return;
    }
    bOwnsOutcomeFocus = false;
    auto* Controller = Cast<AGirlSaviorPlayerController>(GetOwningPlayerController());
    auto* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
    const auto SlateUser = Player ? Player->GetSlateUser() : nullptr;
    if (Controller && OutcomeWidget && SlateUser && !GetWorld()->bIsTearingDown
        && (!SlateUser->GetFocusedWidget() || OutcomeWidget->HasUserFocusedDescendants(Controller)))
    {
        Controller->RestoreGameplayInputMode();
    }
}

// A failed synchronous return leaves the same result, action and focus in place.
void AGirlSaviorCombatHUD::HandleRetry()
{
    if (Encounter.IsValid() && OutcomeWidget)
    {
        if (Encounter->IsSettlementRejected())
        {
            UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, false);
            return;
        }
        FText Error;
        const bool bRequested = Encounter->GetRunState() == EGirlSaviorRunState::ExtractionSavePending
            ? Encounter->RetryExtractionSave(Error)
            : (Encounter->IsCampOrigin() ? Encounter->ReturnToCamp(Error) : Encounter->Retry());
        if (!bRequested && OutcomeWidget->IsOutcomePanelVisible())
        {
            OutcomeWidget->SetActionFailure(Error);
            FocusOutcome();
        }
    }
}

bool AGirlSaviorCombatHUD::ShowCheckpointPause(const FText& CommittedMarker, const FText& Error, bool bCanRetry)
{
    auto* Controller = GetOwningPlayerController();
    auto* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
    auto* Viewport = UGameViewportSubsystem::Get();
    if (!Player || !Player->ViewportClient || !Viewport || !Encounter.IsValid()) return false;
    if (!CheckpointPauseWidget || !CheckpointPauseWidget->IsInViewport())
    {
        HideCheckpointPause();
        CheckpointPauseWidget = CreateAttachedWidget(Controller, *Player, *Viewport, CheckpointPauseClass, 40);
        if (!CheckpointPauseWidget || !CheckpointPauseWidget->HasRequiredControls())
        {
            HideCheckpointPause();
            return false;
        }
        CheckpointPauseWidget->OnPrimary.BindUObject(this, &ThisClass::HandleCheckpointPrimary);
        CheckpointPauseWidget->OnQuit.BindUObject(this, &ThisClass::HandleCheckpointExit);
        CheckpointPauseWidget->OnMainMenu.BindUObject(this, &ThisClass::ConfirmCheckpointExit, ECheckpointExit::MainMenu);
        CheckpointPauseWidget->OnQuitExpedition.BindUObject(this, &ThisClass::ConfirmCheckpointExit, ECheckpointExit::QuitGame);
        CheckpointPauseWidget->OnBack.BindUObject(this, &ThisClass::HandleCheckpointBack);
    }
    CheckpointMarkerText = CommittedMarker;
    CheckpointError = Error;
    bCheckpointRetry = bCanRetry;
    PendingCheckpointExit.Reset();
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(CheckpointPauseWidget->TakeWidget());
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Controller->SetInputMode(Mode);
    Controller->bShowMouseCursor = true;
    RefreshCheckpointPause();
    return true;
}

void AGirlSaviorCombatHUD::RefreshCheckpointPause()
{
    const bool bConfirm = PendingCheckpointExit.IsSet();
    FText Title = LOCTEXT("RunPause", "Пауза");
    FText ExitLabel = LOCTEXT("LeaveRun", "В лагерь…");
    if (bConfirm)
    {
        switch (*PendingCheckpointExit)
        {
        case ECheckpointExit::Camp:
            Title = LOCTEXT("ConfirmExit","Вернуться в лагерь?");
            ExitLabel = LOCTEXT("ConfirmCamp","Вернуться в лагерь");
            break;
        case ECheckpointExit::MainMenu:
            Title = LOCTEXT("ConfirmMenu","Выйти в главное меню?");
            ExitLabel = LOCTEXT("LeaveToMain","В главное меню");
            break;
        case ECheckpointExit::QuitGame:
            Title = LOCTEXT("ConfirmQuit","Выйти из игры?");
            ExitLabel = LOCTEXT("LeaveGame","Выйти из игры");
            break;
        }
    }
    const auto* ActiveEncounter = Encounter.Get();
    const auto* Route = ActiveEncounter ? ActiveEncounter->GetBoundExpeditionRoute() : nullptr;
    const FText ExitDetail = Route && GirlSavior::FixedTestExpedition::IsMission(Route->MissionId)
        ? LOCTEXT("FixedTestExitDetail", "Выход завершит тестовую вылазку.")
        : FText::Format(LOCTEXT("ExitDetail", "{0}\nПри продолжении вы вернётесь к этой точке. Более поздние изменения будут потеряны."), CheckpointMarkerText);
    const FText Status = bConfirm ? ExitDetail : CheckpointError.IsEmpty() ? CheckpointMarkerText
        : FText::Format(LOCTEXT("CheckpointProblem", "{0}\n{1}"), CheckpointMarkerText, CheckpointError);
    CheckpointPauseWidget->SetActions(Title, Status, bConfirm ? LOCTEXT("CancelExit", "Отмена")
        : bCheckpointRetry ? LOCTEXT("RetryWrite", "Повторить") : LOCTEXT("ContinueRun", "Продолжить"));
    CheckpointPauseWidget->SetSecondaryActionLabel(ExitLabel);
    CheckpointPauseWidget->SetConfirmationLayout(bConfirm, ActiveEncounter && !ActiveEncounter->IsPassageEncounter());
    CheckpointPauseWidget->FocusPrimaryAction();
}

void AGirlSaviorCombatHUD::HandleCheckpointPrimary()
{
    if (PendingCheckpointExit)
    {
        const auto Destination = *PendingCheckpointExit;
        PendingCheckpointExit.Reset();
        RefreshCheckpointPause();
        CheckpointPauseWidget->FocusExitAction(Destination == ECheckpointExit::QuitGame, Destination == ECheckpointExit::Camp);
    }
    else if (auto* Current = Encounter.Get())
    {
        if (bCheckpointRetry) Current->RetryCheckpointPause();
        else Current->ContinueCheckpointPause();
    }
}

void AGirlSaviorCombatHUD::ConfirmCheckpointExit(ECheckpointExit Destination)
{
    PendingCheckpointExit = Destination;
    RefreshCheckpointPause();
}

void AGirlSaviorCombatHUD::HandleCheckpointExit()
{
    if (!PendingCheckpointExit)
    {
        if (Encounter.IsValid() && !Encounter->IsPassageEncounter())
        {
            ConfirmCheckpointExit(ECheckpointExit::Camp);
        }
        return;
    }
    if (auto* Current = Encounter.Get())
    {
        if (*PendingCheckpointExit == ECheckpointExit::Camp) Current->ExitCheckpointToCamp();
        else Current->LeaveCheckpointSession(*PendingCheckpointExit == ECheckpointExit::QuitGame);
    }
}

void AGirlSaviorCombatHUD::HandleCheckpointBack()
{
    if (PendingCheckpointExit || !bCheckpointRetry) HandleCheckpointPrimary();
}

void AGirlSaviorCombatHUD::HideCheckpointPause()
{
    if (CheckpointPauseWidget)
    {
        CheckpointPauseWidget->UnbindActions();
        CheckpointPauseWidget->RemoveFromParent();
        CheckpointPauseWidget = nullptr;
    }
}

void AGirlSaviorCombatHUD::FocusGameplayViewport()
{
    const auto* Controller = GetOwningPlayerController();
    const auto* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
    const auto* Viewport = Player ? Player->ViewportClient.Get() : nullptr;
    const TSharedPtr<SViewport> GameWidget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
    if (!CheckpointPauseWidget && FSlateApplication::IsInitialized() && GameWidget && Encounter.IsValid()
        && (!OutcomeWidget || !OutcomeWidget->IsOutcomePanelVisible())
        && Encounter->GetRunState() == EGirlSaviorRunState::Waiting)
    {
        FSlateApplication::Get().SetKeyboardFocus(GameWidget, EFocusCause::SetDirectly);
    }
}

void AGirlSaviorCombatHUD::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Encounter.IsValid() && !IsPresentationAttached())
    {
        if (!GetWorld()->bIsTearingDown && FPlatformTime::Seconds() >= NextPresentationRetrySeconds)
        {
            RebuildPresentation();
        }
        return;
    }
    if (GetWorld()->IsPaused())
    {
        return;
    }
    if (Encounter.IsValid() && Encounter->GetSupportRun() && GetWorld()->GetTimeSeconds() >= NextSupportRefreshAt)
    {
        RefreshSupportReadouts();
    }
    RefreshDash();
    RefreshExpeditionReadout();
    RefreshOutcome();
    RefreshExpeditionBagLayout();
}

void AGirlSaviorCombatHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearAllTimersForObject(this);
    ReleasePresentation();
    Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
