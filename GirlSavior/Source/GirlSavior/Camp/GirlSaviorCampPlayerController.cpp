#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampPaths.h"
#include "InputKeyEventArgs.h"
#include "InputMappingContext.h"
#include "Expeditions/GirlSaviorExpeditionTransitionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorFinalReward.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampInteractable.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Components/Button.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Expeditions/GirlSaviorExpeditionAccess.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorFixedTestExpedition.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "GameFramework/Character.h"
#include "GameFramework/PawnMovementComponent.h"
#include "InputAction.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SceneView.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Story/GirlSaviorRelationshipProgression.h"
#include "Progression/GirlSaviorProgressionItems.h"
#include "Camp/GirlSaviorCampHeroine.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Story/GirlSaviorVisualNovelView.h"
#include "TimerManager.h"
#include "Camp/GirlSaviorWeaponLoadoutWidget.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampPlayerController"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorCamp, Log, All);

namespace
{
constexpr FName FGirlSaviorWeaponLoadout::* WeaponSlots[] = {
    &FGirlSaviorWeaponLoadout::Slot1, &FGirlSaviorWeaponLoadout::Slot2, &FGirlSaviorWeaponLoadout::Slot3
};
static_assert(UE_ARRAY_COUNT(WeaponSlots) == FGirlSaviorWeaponLoadout::SlotCount);

// Preserve empty positions and keep player-facing names in the catalog.
TArray<FText> BuildWeaponSlotLabels(const UDataTable* Table, const FGirlSaviorWeaponLoadout* Loadout)
{
    TArray<FText> Labels;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(WeaponSlots); ++Index)
    {
        const FName Id = Loadout ? Loadout->*WeaponSlots[Index] : NAME_None;
        const auto* Row = Table && !Id.IsNone()
            ? Table->FindRow<FGirlSaviorWeaponRow>(Id, TEXT("Camp weapon slot preview"), false) : nullptr;
        const FText Name = Row ? Row->DisplayName : LOCTEXT("EmptyWeaponSlot", "Пусто");
        Labels.Add(FText::Format(LOCTEXT("WeaponSlotLabel", "Слот {0} · {1}"), FText::AsNumber(Index + 1), Name));
    }
    return Labels;
}

FText ExpeditionEnemyLabel(EGirlSaviorEnemyRole EnemyRole)
{
    switch (EnemyRole)
    {
    case EGirlSaviorEnemyRole::Shieldbearer:
        return LOCTEXT("ExpeditionShieldbearer", "Щитоносец");
    case EGirlSaviorEnemyRole::Pursuer:
        return LOCTEXT("ExpeditionPursuer", "Преследователь");
    case EGirlSaviorEnemyRole::Shooter:
        return LOCTEXT("ExpeditionShooter", "Стрелок");
    case EGirlSaviorEnemyRole::Charger:
        return LOCTEXT("ExpeditionCharger", "Таранщик");
    case EGirlSaviorEnemyRole::RiftWeaver: return LOCTEXT("ExpeditionWeaver", "Ткач разломов");
    case EGirlSaviorEnemyRole::Stonebreaker:
        return LOCTEXT("ExpeditionStonebreaker", "Камнелом");
    }
    return FText::GetEmpty();
}

bool IsWeaponPath(EGirlSaviorExpeditionMode Mode)
{
    return Mode == EGirlSaviorExpeditionMode::WeaponSearch || Mode == EGirlSaviorExpeditionMode::ResourceGathering;
}

FText ExpeditionHallName(EGirlSaviorExpeditionMode Mode)
{
    switch (Mode)
    {
    case EGirlSaviorExpeditionMode::WeaponSearch: return LOCTEXT("WeaponHall", "Поиск оружия");
    case EGirlSaviorExpeditionMode::HeroineRescue: return LOCTEXT("RescueHall", "Спасение");
    case EGirlSaviorExpeditionMode::Hunt: return LOCTEXT("HuntHall", "Охота");
    case EGirlSaviorExpeditionMode::ResourceGathering: return LOCTEXT("GatheringHall", "Сбор ресурсов");
    case EGirlSaviorExpeditionMode::Reconnaissance: return LOCTEXT("SurveyHall", "Разведка");
    default: return FText::GetEmpty();
    }
}

FText CampPathLabel(const FGirlSaviorExpeditionSpec& Spec)
{
    const FText Path = ExpeditionHallName(Spec.Mode);
    return IsWeaponPath(Spec.Mode) || Spec.Mode == EGirlSaviorExpeditionMode::Reconnaissance
        ? FText::Format(LOCTEXT("RightRoomPath", "Справа · {0}"), Path)
        : FText::Format(LOCTEXT("LeftRoomPath", "Слева · {0}"), Path);
}

FText ResourceReplayObjective()
{
    return LOCTEXT("ResourceReplayObjective", "Соберите материалы и вернитесь в лагерь.");
}

bool MeetsHuntPrerequisite(const FGirlSaviorExpeditionSpec& Spec, const UGirlSaviorWeaponProfileSubsystem* Profile)
{
    if (Spec.Mode != EGirlSaviorExpeditionMode::Hunt)
    {
        return true;
    }
    const auto* Campaign = Profile ? Profile->GetCampaignSave() : nullptr;
    return Campaign && Campaign->HasCommittedHeroineRescue(Profile->GetCampaignId(), Spec.Hunt.RequiredRescuedHeroineId);
}

FText HuntLockedStatus(const UGirlSaviorCampDefinition& Camp, const FGirlSaviorExpeditionSpec& Spec)
{
    const auto* Heroine = Camp.FindUniqueRosterHeroine(Spec.Hunt.RequiredRescuedHeroineId);
    return Heroine
        ? FText::Format(LOCTEXT("HuntLocked", "Требуется подтверждённое спасение · {0}"), Heroine->DisplayName)
        : LOCTEXT("HuntUnavailable", "Охота недоступна.");
}

FText HuntObjectiveText(const FGirlSaviorExpeditionSpec& Spec)
{
    return FText::Format(LOCTEXT("HuntObjective", "Отмеченная цель · {0}"), Spec.Hunt.TargetDisplayName);
}

FText HuntObjectiveRewardText(const FGirlSaviorExpeditionSpec& Spec)
{
    TArray<FText> Materials;
    const auto* Table = Spec.CombatLootProfile ? Spec.CombatLootProfile->MaterialTable.Get() : nullptr;
    for (const FGirlSaviorMaterialAward& Award : Spec.Hunt.ObjectiveAwards)
    {
        const auto* Material = Table
            ? Table->FindRow<FGirlSaviorMaterialRow>(Award.MaterialId, TEXT("Camp Hunt objective award"), false) : nullptr;
        if (Material)
        {
            Materials.Add(FText::Format(LOCTEXT("HuntMaterialAmount", "{0} × {1}"),
                Material->DisplayName, FText::AsNumber(Award.Count)));
        }
    }
    return FText::Join(LOCTEXT("HuntAwardSeparator", ", "), Materials);
}

void BuildObjectiveAwardLabels(const UDataTable* Materials, TConstArrayView<FGirlSaviorMaterialAward> Awards,
    TArray<FText>& UpgradeAwards, TArray<FText>& ConstructionAwards)
{
    for (const auto& Award : Awards)
    {
        const auto* Material = Materials
            ? Materials->FindRow<FGirlSaviorMaterialRow>(Award.MaterialId, TEXT("Camp objective award"), false)
            : nullptr;
        if (Material)
        {
            auto& Group = Material->Group == EGirlSaviorMaterialGroup::Construction
                ? ConstructionAwards : UpgradeAwards;
            Group.Add(FText::Format(LOCTEXT("RescueMaterialAmount", "{0} × {1}"),
                Material->DisplayName, FText::AsNumber(Award.Count)));
        }
    }
}

FGirlSaviorRescueCardView BuildRescueCardView(const UGirlSaviorCampDefinition& Camp,
    const FGirlSaviorExpeditionSpec& Spec)
{
    FGirlSaviorRescueCardView View;
    if (Spec.Mode != EGirlSaviorExpeditionMode::HeroineRescue)
    {
        return View;
    }

    View.HeroineName = Spec.RescueHeroineDisplayName;
    if (const auto* Heroine = Camp.FindUniqueRosterHeroine(Spec.RescuedHeroineId))
    {
        View.HeroinePortrait = Heroine->Portrait;
    }
    const auto* Materials = Spec.CombatLootProfile ? Spec.CombatLootProfile->MaterialTable.Get() : nullptr;
    BuildObjectiveAwardLabels(Materials, Spec.RescueObjectiveAwards, View.UpgradeAwards, View.ConstructionAwards);
    return View;
}

FText GatheringObjectiveText()
{
    return LOCTEXT("GatheringObjective", "Откройте два тайника с метками. Первый — у раннего выхода.");
}

const FGirlSaviorCampaignState* FindTableCampaignState(const UGirlSaviorWeaponProfileSubsystem* Profile, FGuid VisitCampaignId)
{
    const auto* Save = Profile ? Profile->GetCampaignSave() : nullptr;
    return Save && VisitCampaignId.IsValid() && Save->GetCampaignId() == VisitCampaignId
        ? Save->GetCommittedCampaignState() : nullptr;
}

FName GetMissionRegionId(const UGirlSaviorExpeditionDefinition& Definition)
{
    return Definition.RegionId.IsNone() || GirlSavior::FixedTestExpedition::IsMission(Definition.MissionId)
        ? UGirlSaviorExpeditionCatalog::GetStartingRegionId() : Definition.RegionId;
}

TArray<FName> GetOpenTableRegionIds(const UGirlSaviorExpeditionCatalog& Catalog, const FGirlSaviorCampaignState* Campaign)
{
    TArray<FName> OpenRegions { UGirlSaviorExpeditionCatalog::GetStartingRegionId() };
    if (Campaign)
    {
        for (const auto& Region : Catalog.Regions)
        {
            if (Campaign->UnlockedRegionIds.Contains(Region.RegionId))
            {
                OpenRegions.AddUnique(Region.RegionId);
            }
        }
    }
    return OpenRegions;
}

TArray<FGirlSaviorExpeditionCardView> BuildExpeditionCardViews(const UGirlSaviorCampDefinition& Camp, FName SelectedRegionId, bool bTablePrerequisitesMet,
    const UGirlSaviorWeaponProfileSubsystem* LoadedProfile, const FGirlSaviorCampaignState* CampaignState, bool bSharedPaths)
{
    TArray<FGirlSaviorExpeditionCardView> Cards;
    if (!IsValid(Camp.ExpeditionCatalog))
    {
        return Cards;
    }

    TSet<FName> RescuedIds;
    const auto* Campaign = LoadedProfile ? LoadedProfile->GetCampaignSave() : nullptr;
    if (Campaign && CampaignState)
    {
        Campaign->GetRescuedHeroineIds(LoadedProfile->GetCampaignId(), RescuedIds);
    }

    auto MissionIds = bSharedPaths ? GirlSavior::CampPaths::Missions(Camp, CampaignState) : Camp.GetListedMissionIds();
#if !UE_BUILD_SHIPPING
    if (!bSharedPaths && SelectedRegionId == UGirlSaviorExpeditionCatalog::GetStartingRegionId())
    {
        MissionIds.AddUnique(GirlSavior::FixedTestExpedition::MissionId);
    }
#endif
    for (const FName MissionId : MissionIds)
    {
        FText Error;
        const auto* Definition = Camp.ExpeditionCatalog->FindUniqueExpedition(MissionId, Error);
        if (!Definition || (!bSharedPaths && GetMissionRegionId(*Definition) != SelectedRegionId) || Definition->DisplayName.IsEmptyOrWhitespace())
        {
            continue;
        }

        FGirlSaviorExpeditionCardView& View = Cards.AddDefaulted_GetRef();
        View.MissionId = MissionId;
        View.DisplayName = Definition->DisplayName;
        View.Description = Definition->Description;
        View.LocationIcon = Definition->LocationIcon;
        for (const EGirlSaviorEnemyRole EnemyRole : Definition->EnemyRoles)
        {
            const FText Label = ExpeditionEnemyLabel(EnemyRole);
            if (!Label.IsEmpty())
            {
                View.EnemyLabels.Add(Label);
            }
        }

        FGirlSaviorExpeditionSpec Spec;
        if (!Camp.ResolveExpedition(MissionId, Spec, Error))
        {
            View.StatusText = LOCTEXT("InvalidExpeditionCard", "Вылазка недоступна");
            UE_LOG(LogGirlSaviorCamp, Warning, TEXT("%s"), *Error.ToString());
            continue;
        }
        if (bSharedPaths)
        {
            View.DisplayName = CampPathLabel(Spec);
        }
        if (GirlSavior::FixedTestExpedition::IsMission(MissionId))
        {
            View.Rescue = BuildRescueCardView(Camp, Spec);
            if (LoadedProfile && CampaignState && bTablePrerequisitesMet)
            {
                View.Status = EGirlSaviorExpeditionCardStatus::Available;
                View.StatusText = LOCTEXT("RepeatableTest", "Повторяемая тестовая вылазка");
            }
            else
            {
                View.StatusText = LOCTEXT("UnavailableExpeditionCard", "Вылазка недоступна");
            }
            continue;
        }
        if (Spec.Mode == EGirlSaviorExpeditionMode::Reconnaissance)
        {
            View.bReconnaissance = true;
            View.Description = bSharedPaths ? LOCTEXT("AbyssSurveyGoal", "Активируйте два ориентира и вернитесь в Лагерь.")
                : LOCTEXT("ReconnaissanceCardGoal", "Активируйте два ориентира и вынесите карту. Ранний выход сохранит добычу. При поражении карта потеряется.");
            View.RewardName = bSharedPaths ? FText::GetEmpty() : LOCTEXT("ReconnaissanceCardReward", "Карта региона");
        }
        if (LoadedProfile && !CampaignState && Spec.Mode != EGirlSaviorExpeditionMode::LegacyCombat)
        {
            View.StatusText = LOCTEXT("MissionCampaignUnavailable", "Не удалось подтвердить данные кампании.");
            continue;
        }
        if (CampaignState)
        {
            using EAccess = EGirlSaviorExpeditionCampaignAccess;
            const auto Access = GirlSavior::ExpeditionAccess::GetExpeditionCampaignAccess(Spec, *CampaignState);
            if (Access != EAccess::Available)
            {
                View.Status = Access == EAccess::ReconnaissanceCompleted
                    ? EGirlSaviorExpeditionCardStatus::Completed : EGirlSaviorExpeditionCardStatus::Unavailable;
                View.StatusText = GirlSavior::ExpeditionAccess::GetAccessMessage(Access);
                continue;
            }
        }
        const auto* Reward = Spec.Mode == EGirlSaviorExpeditionMode::WeaponSearch && Camp.WeaponTable
            ? Camp.WeaponTable->FindRow<FGirlSaviorWeaponRow>(Spec.RewardWeaponId, TEXT("Expedition rewards"), false)
            : nullptr;
        if (Reward)
        {
            View.RewardName = Reward->DisplayName;
            View.RewardIcon = Reward->Icon;
        }
        View.Rescue = BuildRescueCardView(Camp, Spec);
        const auto* Materials = Spec.CombatLootProfile ? Spec.CombatLootProfile->MaterialTable.Get() : nullptr;
        if (Spec.Mode == EGirlSaviorExpeditionMode::ResourceGathering)
        {
            const auto* Ordinary = Materials ? Materials->FindRow<FGirlSaviorMaterialRow>(Spec.CombatLootProfile->OrdinaryMaterialId,
                TEXT("Gathering material group"), false) : nullptr;
            if (!Ordinary)
            {
                View.StatusText = LOCTEXT("UnavailableExpeditionCard", "Вылазка недоступна");
                continue;
            }
            const FText Group = Ordinary->Group == EGirlSaviorMaterialGroup::Weapon
                ? LOCTEXT("GatheringWeaponMaterials", "Материалы для оружия")
                : LOCTEXT("GatheringSupportMaterials", "Материалы для умений поддержки");
            View.Description = FText::Format(LOCTEXT("GatheringCardGoal", "{0}\n{1}\nРанний выход сохраняет добычу."),
                Group, GatheringObjectiveText());
            TArray<FText> UpgradeAwards;
            TArray<FText> ConstructionAwards;
            BuildObjectiveAwardLabels(Materials, Spec.ResourceGathering.ObjectiveAwards, UpgradeAwards, ConstructionAwards);
            const FText Separator = LOCTEXT("GatheringAwardSeparator", ", ");
            View.RewardName = FText::Format(LOCTEXT("GatheringCardReward", "за оба тайника: {0}\nСтройматериалы за цель: {1}\nФинальный сундук по желанию: нити, призма и 1 уникальный материал."),
                FText::Join(Separator, UpgradeAwards), FText::Join(Separator, ConstructionAwards));
            if (LoadedProfile && bTablePrerequisitesMet)
            {
                View.Status = EGirlSaviorExpeditionCardStatus::Available;
                View.StatusText = LOCTEXT("GatheringRepeatable", "Повторяемая вылазка");
            }
            else
            {
                View.StatusText = LOCTEXT("UnavailableExpeditionCard", "Вылазка недоступна");
            }
        }
        else if (Spec.Mode == EGirlSaviorExpeditionMode::Hunt)
        {
            View.Description = FText::Format(LOCTEXT("HuntCardDescription", "{0}\n{1}"), HuntObjectiveText(Spec), Spec.Description);
            View.RewardName = HuntObjectiveRewardText(Spec);
            if (!MeetsHuntPrerequisite(Spec, LoadedProfile))
            {
                View.StatusText = HuntLockedStatus(Camp, Spec);
            }
            else if (bTablePrerequisitesMet)
            {
                View.Status = EGirlSaviorExpeditionCardStatus::Available;
                View.StatusText = LOCTEXT("RepeatableHunt", "Повторяемая охота");
            }
            else
            {
                View.StatusText = LOCTEXT("UnavailableHuntCard", "Охота недоступна.");
            }
        }
        else if (Spec.Mode == EGirlSaviorExpeditionMode::HeroineRescue && RescuedIds.Contains(Spec.RescuedHeroineId))
        {
            View.Status = EGirlSaviorExpeditionCardStatus::Completed;
            View.StatusText = LOCTEXT("RescueAlreadyCompleted", "Завершена · героиня спасена");
        }
        else if (Spec.Mode == EGirlSaviorExpeditionMode::WeaponSearch && LoadedProfile
            && LoadedProfile->GetUnlockedWeaponIds().Contains(Spec.RewardWeaponId))
        {
            View.Status = EGirlSaviorExpeditionCardStatus::Completed;
            if (Spec.CanReplayForResources() && bTablePrerequisitesMet)
            {
                View.StatusText = LOCTEXT("ResourceReplayExpeditionCard", "Оружие вынесено · сбор ресурсов");
                View.Description = ResourceReplayObjective();
            }
            else
            {
                View.StatusText = LOCTEXT("CompletedExpeditionCard", "Завершена · оружие вынесено");
            }
        }
        else if (LoadedProfile && bTablePrerequisitesMet)
        {
            View.Status = EGirlSaviorExpeditionCardStatus::Available;
        }
        else
        {
            View.StatusText = LOCTEXT("UnavailableExpeditionCard", "Вылазка недоступна");
        }
    }
    return Cards;
}
}

TArray<FKey> AGirlSaviorCampPlayerController::GetCampPreparationKeys() const
{
    const auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    if (Input && InteractAction)
    {
        TArray<FKey> Keys = Input->QueryKeysMappedToAction(InteractAction);
        if (!Keys.IsEmpty()) return Keys;
    }
    // The passage walking context has no Camp interaction action.
    return {EKeys::E};
}

FKey AGirlSaviorCampPlayerController::GetCampAbandonKey(const TArray<FKey>& PreparationKeys)
{
    if (!PreparationKeys.Contains(EKeys::R)) return EKeys::R;
    return PreparationKeys.Contains(EKeys::E) ? EKeys::BackSpace : EKeys::E;
}

FText AGirlSaviorCampPlayerController::GetCampPreparationKeyText() const
{
    return GetCampPreparationKeys()[0].GetDisplayName();
}

FText AGirlSaviorCampPlayerController::GetCampAbandonKeyText() const
{
    return GetCampAbandonKey(GetCampPreparationKeys()).GetDisplayName();
}

bool AGirlSaviorCampPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
    if (bLiveExpedition || Params.Event != IE_Pressed || Page != EGirlSaviorCampPage::Walking
        || !CanUseGameplayInput()) return Super::InputKey(Params);
    const TArray<FKey> PreparationKeys = GetCampPreparationKeys();
    if (PreparationKeys.Contains(Params.Key) && IsSeamlessWorld())
    {
        const auto* Transition = GetWorld()->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
        const FName MissionId = Transition ? Transition->GetPreparationMissionId() : NAME_None;
        const auto* Camp = ResolveAuthoredCampCatalog();
        if (Camp && !MissionId.IsNone())
        {
            FGirlSaviorExpeditionSpec Mission;
            FText Error;
            if (Camp->ResolveExpedition(MissionId, Mission, Error))
            {
                OpenExpeditionTable(*Camp);
                if (TrySelectExpeditionMission(MissionId, Error))
                {
                    OpenPreparationPage();
                }
            }
            return true;
        }
    }
    if (Params.Key == GetCampAbandonKey(PreparationKeys) && OpenAbandonConfirmation())
    {
        return true;
    }
    if (Params.Key == EKeys::Escape)
    {
        OpenResultsPause();
        return Page == EGirlSaviorCampPage::ResultsPause;
    }
    return Super::InputKey(Params);
}

// Use an input action edge so holding E cannot reopen a panel.
void AGirlSaviorCampPlayerController::SetupInputComponent()
{
    if (const auto* Mode = GetWorld()->GetAuthGameMode<AGirlSaviorSeamlessGameMode>())
    {
        CopyExpeditionActions(*Mode->ActionDefaults.GetDefaultObject());
    }
    Super::SetupInputComponent();
    auto* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
    if (EnhancedInput && InteractAction && InteractAction->ValueType == EInputActionValueType::Boolean)
    {
        EnhancedInput->BindAction(InteractAction, ETriggerEvent::Started, this, &ThisClass::OnInteractPressed);
    }
    else
    {
        UE_LOG(LogGirlSaviorCamp, Error, TEXT("%s requires Enhanced Input and a Boolean InteractAction."), *GetName());
    }
}

// Preserve the shared pawn, movement and camera while installing Camp-only restrictions and polling.
void AGirlSaviorCampPlayerController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    SetFireAllowed(false);
    SetGameplayInputAvailable(false);

    auto* CampPawn = Cast<ACharacter>(GetPawn());
    if (!IsLocalController() || !CampPawn)
    {
        return;
    }
    if (IsSeamlessWorld())
    {
        CampContext = GameplayMappingContext;
        CampPawn->GetCapsuleComponent()->SetGenerateOverlapEvents(true);
        Page = EGirlSaviorCampPage::CampEntryStatus;
        return;
    }
    if (auto* Session = GetExpeditionSession())
    {
        Session->NotifyCampReady(*GetWorld());
        Session->OnTravelRequestFailed.RemoveAll(this);
        Session->OnTravelRequestFailed.AddUObject(this, &ThisClass::HandleLaunchFailure);
    }
    ResetCamp();
    if (!ValidateInteractionIds())
    {
        ExpeditionTable.Reset();
    }

    UCapsuleComponent* Capsule = CampPawn->GetCapsuleComponent();
    Capsule->SetGenerateOverlapEvents(true);
    Capsule->UpdateOverlaps();

    Page = EGirlSaviorCampPage::CampEntryStatus;
    CampArrivalTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::ResolveCampArrival);
}

// A fresh possession must not inherit widgets, overlaps or a draft from an earlier pawn.
void AGirlSaviorCampPlayerController::OnUnPossess()
{
    ResetCamp();
    Super::OnUnPossess();
}

// Avoid changing viewport focus while the play world is being destroyed.
void AGirlSaviorCampPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (auto* Session = GetExpeditionSession())
    {
        Session->OnTravelRequestFailed.RemoveAll(this);
    }
    ResetCamp();
    Super::EndPlay(EndPlayReason);
}

bool AGirlSaviorCampPlayerController::IsSeamlessWorld() const
{
    return GetWorld() && Cast<AGirlSaviorSeamlessGameMode>(GetWorld()->GetAuthGameMode()) != nullptr;
}

void AGirlSaviorCampPlayerController::LeaveLiveExpedition(bool bReturnThroughPassage)
{
    bLiveExpedition = false;
    SetPassageWalking(bReturnThroughPassage, false);
    if (!bReturnThroughPassage) FlushPressedKeys();
    SetFireAllowed(false);
    RemoveWeaponInput();
    RemoveExpeditionInteractionInput();
    RestoreGameplayInputMode();
    bShowMouseCursor = !bReturnThroughPassage;
    SetGameplayInputAvailable(true);
    // Cold Continue can enter combat before mounting Camp or creating its interaction prompt.
    if (!PromptWidget) ResumeCampWalking();
    if (!GetWorldTimerManager().IsTimerActive(InteractionPoll))
        GetWorldTimerManager().SetTimer(InteractionPoll, this, &ThisClass::PollInteraction, .1f, true);
}

void AGirlSaviorCampPlayerController::EnterLiveExpedition()
{
    Page = EGirlSaviorCampPage::Walking;
    bLiveExpedition = true;
    bInPassage = true;
    bPassageDash = true;
    GetWorldTimerManager().ClearTimer(InteractionPoll);
    ShowPassagePrompt(FText::GetEmpty());
    RestoreGameplayInputMode();
    SetGameplayInputAvailable(true);
}

bool AGirlSaviorCampPlayerController::RegisterMountedCamp(ULevel& Level)
{
    if (MountedCamp.Get() == &Level && ExpeditionTable.IsValid()) return true;
    MountedCamp = &Level;
    if (!ValidateInteractionIds() || !ResolveAuthoredCampCatalog())
    {
        MountedCamp.Reset();
        return false;
    }
    if (Page == EGirlSaviorCampPage::CampEntryStatus)
    {
        ResolveCampArrival();
    }
    else
    {
        RefreshCampHeroines();
        RefreshCampConstructionPresentation();
        SetDisplayedTarget(nullptr);
        PollInteraction();
    }
    return true;
}

void AGirlSaviorCampPlayerController::UnregisterMountedCamp()
{
    GetWorldTimerManager().ClearTimer(CampArrivalTimer);
    SetDisplayedTarget(nullptr);
    ExpeditionTable.Reset();
    MountedCamp.Reset();
}

void AGirlSaviorCampPlayerController::SetPassageWalking(bool bOutsideCamp, bool bAllowDash)
{
    if (bInPassage == bOutsideCamp && bPassageDash == bAllowDash) return;
    bPassageDash = bAllowDash;
    bInPassage = bOutsideCamp;
    const auto* Mode = GetWorld()->GetAuthGameMode<AGirlSaviorSeamlessGameMode>();
    SwitchWalkingContext(bOutsideCamp && Mode ? Mode->PassageContext.Get() : CampContext.Get());
    SetDisplayedTarget(nullptr);
    if (Page == EGirlSaviorCampPage::Walking)
    {
        RestoreGameplayInputMode();
        bShowMouseCursor = !bOutsideCamp;
        PollInteraction();
    }
}

void AGirlSaviorCampPlayerController::ShowPassagePrompt(const FText& Message)
{
    if (PassagePrompt.EqualTo(Message)) return;
    PassagePrompt = Message;
    if (PromptWidget && Page == EGirlSaviorCampPage::Walking)
    {
        SetDisplayedTarget(nullptr);
        PromptWidget->SetPrompt(Message);
        if (Message.IsEmpty()) PollInteraction();
    }
}

// Stable, unique IDs make the same set of candidates resolve in a predictable order.
bool AGirlSaviorCampPlayerController::ValidateInteractionIds()
{
    ExpeditionTable.Reset();
    TSet<FName> Ids;
    for (TActorIterator<AGirlSaviorCampInteractable> It(GetWorld()); It; ++It)
    {
        if (MountedCamp.IsValid() && It->GetLevel() != MountedCamp.Get()) continue;
        const FName Id = It->GetInteractionId();
        if (Id.IsNone() || Ids.Contains(Id))
        {
            UE_LOG(LogGirlSaviorCamp, Error, TEXT("%s has an empty or repeated Camp InteractionId: %s."),
                *It->GetPathName(), *Id.ToString());
            return false;
        }
        Ids.Add(Id);

        if (auto* Table = Cast<AGirlSaviorExpeditionTable>(*It))
        {
            if (ExpeditionTable.IsValid())
            {
                UE_LOG(LogGirlSaviorCamp, Error, TEXT("Camp requires one expedition table."));
                return false;
            }
            ExpeditionTable = Table;
        }
    }
    if (!ExpeditionTable.IsValid())
    {
        UE_LOG(LogGirlSaviorCamp, Error, TEXT("Camp is missing its expedition table."));
        return false;
    }
    return true;
}

// Start with overlap candidates, then use exact range, constrained projection and chest-height visibility.
AGirlSaviorCampInteractable* AGirlSaviorCampPlayerController::PickInteractionTarget() const
{
    const auto* CampPawn = Cast<ACharacter>(GetPawn());
    const ULocalPlayer* LocalPlayer = GetLocalPlayer();
    FViewport* Viewport = LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->Viewport : nullptr;
    FSceneViewProjectionData Projection;
    if (!CampPawn || !Viewport || !LocalPlayer->GetProjectionData(Viewport, Projection))
    {
        return nullptr;
    }

    const FIntRect& Rect = Projection.GetConstrainedViewRect();
    if (Rect.IsEmpty())
    {
        return nullptr;
    }
    const FMatrix ViewProjection = Projection.ComputeViewProjectionMatrix();
    const FVector Origin = CampPawn->GetActorLocation();
    const FVector Chest = Origin + FVector(0.f, 0.f, CampPawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.45f);
    TArray<AActor*> Overlaps;
    CampPawn->GetOverlappingActors(Overlaps, AGirlSaviorCampInteractable::StaticClass());

    AGirlSaviorCampInteractable* Closest = nullptr;
    double ClosestDistanceSquared = FMath::Square(AGirlSaviorCampInteractable::InteractionRange);
    for (AActor* Actor : Overlaps)
    {
        auto* Target = Cast<AGirlSaviorCampInteractable>(Actor);
        if (!IsValid(Target) || !Target->IsInteractionEnabled()
            || (IsSeamlessWorld() && Target->GetLevel() != MountedCamp.Get()))
        {
            continue;
        }

        const FVector Anchor = Target->GetInteractionLocation();
        const double DistanceSquared = FVector::DistSquared(Origin, Anchor);
        if (DistanceSquared > ClosestDistanceSquared
            || (Closest && DistanceSquared == ClosestDistanceSquared
                && !Target->GetInteractionId().LexicalLess(Closest->GetInteractionId())))
        {
            continue;
        }

        FVector2D Pixel;
        if (!FSceneView::ProjectWorldToScreen(Anchor, Rect, ViewProjection, Pixel)
            || Pixel.X < Rect.Min.X || Pixel.X >= Rect.Max.X || Pixel.Y < Rect.Min.Y || Pixel.Y >= Rect.Max.Y)
        {
            continue;
        }
        FCollisionQueryParams Trace(SCENE_QUERY_STAT(CampInteraction), false, CampPawn);
        Trace.AddIgnoredActor(Target);
        if (GetWorld()->LineTraceTestByChannel(Chest, Anchor, ECC_Visibility, Trace))
        {
            continue;
        }

        Closest = Target;
        ClosestDistanceSquared = DistanceSquared;
    }
    return Closest;
}

// The sole prompt follows the current candidate while walking.
void AGirlSaviorCampPlayerController::PollInteraction()
{
    if (bInPassage || !PassagePrompt.IsEmpty())
    {
        if (PromptWidget && Page == EGirlSaviorCampPage::Walking) PromptWidget->SetPrompt(PassagePrompt);
        return;
    }
    SetDisplayedTarget(Page == EGirlSaviorCampPage::Walking && CanUseGameplayInput() ? PickInteractionTarget() : nullptr);
}

// Reuse the same widget and clear the weak target when it becomes unavailable.
void AGirlSaviorCampPlayerController::SetDisplayedTarget(AGirlSaviorCampInteractable* Target)
{
    const auto* Save = Target ? GetCampaignSave() : nullptr;
    const FGuid CampaignId = Save ? Save->GetCampaignId() : FGuid{};
    const int64 Generation = Save ? Save->GetGeneration() : INDEX_NONE;
    if ((Target ? DisplayedTarget.Get() == Target : DisplayedTarget.IsExplicitlyNull())
        && CampaignId == PromptCampaignId && Generation == PromptCampaignGeneration)
    {
        return;
    }
    FText Prompt = Target ? Target->GetPrompt() : FText::GetEmpty();
    if (const auto* Heroine = Cast<AGirlSaviorCampHeroine>(Target); Heroine && Heroine->GetHeroineId() == TEXT("Liora"))
    {
        Prompt = GetMeetingPrompt(TEXT("ExpeditionTable"), Prompt);
    }
    else if (const auto* Station = Cast<AGirlSaviorCampUpgradeStation>(Target);
        Station && Station->GetStation() == EGirlSaviorCampProgressionStation::Campfire)
    {
        Prompt = GetMeetingPrompt(TEXT("Campfire"), Prompt);
    }
    DisplayedTarget = Target;
    PromptCampaignId = CampaignId;
    PromptCampaignGeneration = Generation;
    if (PromptWidget)
    {
        PromptWidget->SetPrompt(Prompt);
    }
}

// A changed target refreshes the prompt immediately. The next press confirms the new target.
void AGirlSaviorCampPlayerController::OnInteractPressed()
{
    if (bInPassage || Page != EGirlSaviorCampPage::Walking || !PromptWidget || !CanUseGameplayInput())
    {
        return;
    }
    AGirlSaviorCampInteractable* Target = PickInteractionTarget();
    if (Target && DisplayedTarget == Target)
    {
        Target->Interact(*this);
        return;
    }
    SetDisplayedTarget(Target);
}

// Opening the table creates one draft for the visit, initially on the mission page.
void AGirlSaviorCampPlayerController::OpenExpeditionTable(const UGirlSaviorCampDefinition& Catalog)
{
    if (Page != EGirlSaviorCampPage::Walking || !CanUseGameplayInput() || !PreparationWidgetClass)
    {
        return;
    }
    auto* Widget = CreateWidget<UGirlSaviorCampPreparationWidget>(this, PreparationWidgetClass);
    if (PresentModal(Widget, EGirlSaviorCampPage::Missions))
    {
        TableWidget = Widget;
        ActiveCatalog = &Catalog;
        const auto* Save = GetCampaignSave();
        const auto* Campaign = Save ? Save->GetCommittedCampaignState() : nullptr;
        if (!IsSeamlessWorld() && Campaign && Campaign->GetActiveExpeditionCheckpoint())
        {
            const auto& Checkpoint = Campaign->ActiveExpeditionCheckpoint;
            Page = EGirlSaviorCampPage::ContinueExpedition;
            PresentedCheckpointCampaignId = Save->GetCampaignId();
            PresentedCheckpointGeneration = Save->GetGeneration();
            PresentedCheckpointRunId = Checkpoint.RunId;
            PresentedCheckpointLabel = GirlSavior::CampUI::GetCheckpointLabel(Checkpoint);
            if (Checkpoint.Launch.PersonalRequestId == GirlSavior::ExpeditionRequests::LioraCopperRingId)
            {
                const bool bCarryingRing = Checkpoint.Loot.Bag.IndividualFinds.Contains(
                    GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(Checkpoint.RunId));
                PresentedCheckpointLabel = FText::Format(bCarryingRing
                    ? LOCTEXT("SavedRingCarried", "{0}\nПросьба Лиоры · кольцо в сумке")
                    : LOCTEXT("SavedRingSearch", "{0}\nПросьба Лиоры · поиск медного кольца"), PresentedCheckpointLabel);
            }
            for (const auto& Slot : Checkpoint.SupportSlots)
            {
                if (Slot.HeroineId == GirlSavior::Story::LioraHeroineId)
                {
                    PresentedCheckpointLabel = FText::Format(LOCTEXT("SavedLioraRanks", "{0}\nЛиора · Цепная молния {1} · Статический след {2}"),
                        PresentedCheckpointLabel, Slot.ActiveRank, Slot.PassiveRank);
                }
            }
            Widget->ShowCheckpoint(PresentedCheckpointLabel, FText::GetEmpty(), true);
            return;
        }
#if !UE_BUILD_SHIPPING
        if (!IsSeamlessWorld() && Catalog.ExpeditionCatalog && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorLegacyCombatRoute")))
        {
            LegacyProbeCatalog = DuplicateObject(&Catalog, this);
            LegacyProbeCatalog->SetFlags(RF_Transient);
            LegacyProbeCatalog->ClearFlags(RF_Public | RF_Standalone);
            LegacyProbeCatalog->ExpeditionCatalog = nullptr;
            ActiveCatalog = LegacyProbeCatalog.Get();
        }
        else if (!IsSeamlessWorld() && Catalog.ExpeditionCatalog && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorSettlementTrial")))
        {
            auto* Trial = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
                TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_SettlementTrial.DA_Expedition_SettlementTrial"));
            if (Trial)
            {
                LegacyProbeCatalog = DuplicateObject(&Catalog, this);
                LegacyProbeCatalog->SetFlags(RF_Transient);
                LegacyProbeCatalog->ClearFlags(RF_Public | RF_Standalone);
                auto* ProbeExpeditions = DuplicateObject(Catalog.ExpeditionCatalog.Get(), LegacyProbeCatalog.Get());
                ProbeExpeditions->SetFlags(RF_Transient);
                ProbeExpeditions->ClearFlags(RF_Public | RF_Standalone);
                ProbeExpeditions->Expeditions.Insert(Trial, 0);
                LegacyProbeCatalog->ExpeditionCatalog = ProbeExpeditions;
                ActiveCatalog = LegacyProbeCatalog.Get();
            }
            else
            {
                UE_LOG(LogGirlSaviorCamp, Error, TEXT("Settlement trial expedition asset is missing."));
            }
        }
#endif
        const auto& VisitCatalog = *ActiveCatalog.Get();
        SelectedRegionId = UGirlSaviorExpeditionCatalog::GetStartingRegionId();
        Draft.Begin(VisitCatalog);
        Draft.bKeepGatheringPreference = IsSeamlessWorld();
        InspectedMissionId = Draft.GetMissionId();
        auto* Profile = GetWeaponProfile();
        if (TryLoadWeaponProfile())
        {
            RestoreSupportDraft(VisitCatalog);
        }
        RefreshCampConstructionPresentation();
        RefreshPreparation();
        if (bWeaponProfileLoaded && !PendingWeaponLoadout.IsSet())
        {
            Widget->FocusMissionSelection();
        }
        else if (!Profile || bWeaponProfileLoaded || !PresentCampaignRecovery(VisitCatalog, EGirlSaviorCampPage::CampaignRecovery, WeaponProfileLoadStatus))
        {
            Widget->FocusWeaponEntry(false);
        }
    }
}

TSet<FName> AGirlSaviorCampPlayerController::GetRescuedHeroineIds() const
{
    TSet<FName> HeroineIds;
    if (const auto* Campaign = GetCampaignSave())
    {
        Campaign->GetRescuedHeroineIds(Campaign->GetCampaignId(), HeroineIds);
    }
    return HeroineIds;
}

void AGirlSaviorCampPlayerController::RestoreSupportDraft(const UGirlSaviorCampDefinition& Catalog)
{
    const auto* Campaign = GetCampaignSave();
    const auto* Session = GetExpeditionSession();
    RefreshCampHeroines();
    if (Campaign && Session)
    {
        if (IsSeamlessWorld())
        {
            if (const auto* State = Campaign->GetCommittedCampaignState())
            {
                Draft.RestoreSupportSlots(Catalog, State->ConfirmedSupportIds, GetRescuedHeroineIds());
                Draft.HuntTargetId = State->HuntTargetId;
                Draft.bSearchForLioraRing = State->bSearchForLioraRing && GirlSavior::Story::CanSearchForLioraCopperRing(*State);
            }
            return;
        }
        Draft.RestoreSupportSlots(Catalog, Session->GetLastConfirmedAbilityIds(Campaign->GetCampaignId()),
            GetRescuedHeroineIds());
    }
}

bool AGirlSaviorCampPlayerController::TryLoadWeaponProfile()
{
    const auto* Catalog = ActiveCatalog.Get();
    auto* Profile = GetWeaponProfile();
    WeaponProfileLoadStatus = FText::GetEmpty();
    const bool bWasLoaded = bWeaponProfileLoaded;
    bWeaponProfileLoaded = Catalog && Catalog->WeaponTable && Profile
        && Profile->EnsureLoaded(*Catalog->WeaponTable, WeaponProfileLoadStatus);
    if (!bWeaponProfileLoaded && WeaponProfileLoadStatus.IsEmpty())
    {
        WeaponProfileLoadStatus = LOCTEXT("WeaponCatalogUnavailable", "Данные оружия недоступны.");
    }
    if (bWeaponProfileLoaded && !TableVisitCampaignId.IsValid())
    {
        TableVisitCampaignId = Profile->GetCampaignId();
    }
    if (bWeaponProfileLoaded && !bWasLoaded && Catalog->ExpeditionCatalog)
    {
        SelectInitialExpedition(*Catalog, *Profile);
    }
    return bWeaponProfileLoaded;
}

void AGirlSaviorCampPlayerController::SelectInitialExpedition(const UGirlSaviorCampDefinition& Catalog,
    const UGirlSaviorWeaponProfileSubsystem& Profile, bool bPreferUnfinishedMission)
{
    FText Error;
    if (PendingWeaponLoadout.IsSet() || !Catalog.ValidateTablePrerequisites(Error))
    {
        return;
    }
    FGirlSaviorExpeditionSpec Current;
    if (ResolvePreparableExpedition(Current, Error))
    {
        return;
    }
    FName FirstRepeatableMission;
    const auto RescuedIds = GetRescuedHeroineIds();
    const auto* CampaignState = FindTableCampaignState(&Profile, TableVisitCampaignId);
    const auto Missions = IsSeamlessWorld() ? GirlSavior::CampPaths::Missions(Catalog, CampaignState) : Catalog.GetListedMissionIds();
    for (const FName MissionId : Missions)
    {
        FGirlSaviorExpeditionSpec Spec;
        if (!Catalog.ResolveExpedition(MissionId, Spec, Error) || (!IsSeamlessWorld() && Spec.RegionId != SelectedRegionId))
        {
            continue;
        }
        if (IsSeamlessWorld())
        {
            const auto* Save = GetCampaignSave();
            if (!CampaignState || !Save) continue;
            const auto Door = Save->ProjectVisitDoor(Catalog, MissionId);
            if (Door.bPendingTransfer || (Door.Availability != EGirlSaviorVisitAvailability::Available
                && Door.Availability != EGirlSaviorVisitAvailability::Suspended)) continue;
            if (Draft.SelectMission(MissionId, Catalog, Error)) InspectedMissionId = MissionId;
            return;
        }
        if (CampaignState && !GirlSavior::ExpeditionAccess::ValidateExpeditionCampaignAccess(Spec, *CampaignState, Error))
        {
            continue;
        }
        if (!MeetsHuntPrerequisite(Spec, &Profile))
        {
            continue;
        }
        if (Spec.Mode == EGirlSaviorExpeditionMode::HeroineRescue && RescuedIds.Contains(Spec.RescuedHeroineId))
        {
            continue;
        }
        if (Spec.Mode != EGirlSaviorExpeditionMode::WeaponSearch
            || !Profile.GetUnlockedWeaponIds().Contains(Spec.RewardWeaponId)
            || (!bPreferUnfinishedMission && Spec.CanReplayForResources()))
        {
            if (Draft.SelectMission(MissionId, Catalog, Error))
            {
                InspectedMissionId = MissionId;
            }
            return;
        }
        if (FirstRepeatableMission.IsNone() && Spec.CanReplayForResources())
        {
            FirstRepeatableMission = MissionId;
        }
    }
    if (!FirstRepeatableMission.IsNone() && Draft.SelectMission(FirstRepeatableMission, Catalog, Error))
    {
        InspectedMissionId = FirstRepeatableMission;
    }
}

bool AGirlSaviorCampPlayerController::TrySelectExpeditionRegion(FName RegionId)
{
    const auto* Catalog = ActiveCatalog.Get();
    const auto* Profile = GetWeaponProfile();
    if (Page != EGirlSaviorCampPage::Missions || !TableWidget || !Catalog || !Catalog->ExpeditionCatalog
        || !bWeaponProfileLoaded || !Profile || IsLaunchInProgress() || PendingWeaponLoadout.IsSet()) return false;
    const auto* Campaign = FindTableCampaignState(Profile, TableVisitCampaignId);
    if (IsSeamlessWorld() || !Campaign || !GetOpenTableRegionIds(*Catalog->ExpeditionCatalog, Campaign).Contains(RegionId)) return false;
    if (SelectedRegionId == RegionId) return true;
    SelectedRegionId = RegionId;
    InspectedMissionId = NAME_None;
    SelectInitialExpedition(*Catalog, *Profile, false);
    RefreshPreparation();
    TableWidget->FocusMissionSelection();
    return true;
}

bool AGirlSaviorCampPlayerController::TrySelectExpeditionMission(FName MissionId, FText& OutError)
{
    const auto* Catalog = ActiveCatalog.Get();
    if (Page != EGirlSaviorCampPage::Missions || !Catalog || IsLaunchInProgress())
    {
        OutError = LOCTEXT("SelectionUnavailable", "Сейчас выбрать вылазку нельзя.");
        return false;
    }
    if (Catalog->ExpeditionCatalog)
    {
        const auto* Definition = Catalog->ExpeditionCatalog->FindUniqueExpedition(MissionId, OutError);
        if (!Definition) return false;
        if (IsSeamlessWorld())
        {
            const auto* State = FindTableCampaignState(GetWeaponProfile(), TableVisitCampaignId);
            if (!State || !GirlSavior::CampPaths::Missions(*Catalog, State).Contains(MissionId)) return false;
        }
        else if (GetMissionRegionId(*Definition) != SelectedRegionId) return false;
    }
    FText SelectionStatus;
    if (!Draft.SelectMission(MissionId, *Catalog, OutError))
    {
        FText FindError;
        const auto* Definition = Catalog->ExpeditionCatalog
            ? Catalog->ExpeditionCatalog->FindUniqueExpedition(MissionId, FindError) : nullptr;
        if (!Definition || Definition->DisplayName.IsEmptyOrWhitespace())
        {
            return false;
        }
        SelectionStatus = LOCTEXT("UnknownMission", "Вылазка недоступна.");
    }
    InspectedMissionId = MissionId;
    OutError = FText::GetEmpty();
    RefreshPreparation(SelectionStatus);
    return true;
}

// The profile shows the skill this heroine actually offers in the table's catalog.
void AGirlSaviorCampPlayerController::OpenHeroineInfo(const UGirlSaviorHeroineDefinition& Heroine)
{
    if (!GetRescuedHeroineIds().Contains(Heroine.HeroineId))
    {
        return;
    }
    if (Page != EGirlSaviorCampPage::Walking || !CanUseGameplayInput() || !HeroineInfoWidgetClass)
    {
        return;
    }

    const UGirlSaviorSupportAbilityDefinition* OfferedAbility = nullptr;
    const AGirlSaviorExpeditionTable* Table = ExpeditionTable.Get();
    const UGirlSaviorCampDefinition* Catalog = Table ? Table->GetCatalog() : nullptr;
    if (Catalog)
    {
        for (const UGirlSaviorSupportAbilityDefinition* Ability : Heroine.Abilities)
        {
            if (IsValid(Ability) && Catalog->FindOffer(Ability->AbilityId).Heroine == &Heroine)
            {
                OfferedAbility = Ability;
                break;
            }
        }
    }

    auto* Widget = CreateWidget<UGirlSaviorCampHeroineInfoWidget>(this, HeroineInfoWidgetClass);
    if (PresentModal(Widget, EGirlSaviorCampPage::Heroine))
    {
        ProfileHeroineId = Heroine.HeroineId;
        const auto* Save = GetCampaignSave();
        const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
        const bool bLiora = State && Heroine.HeroineId == GirlSavior::Story::LioraHeroineId;
        Widget->SetHeroine(Heroine, OfferedAbility, bLiora ? State->Progression.LioraChainLightningRank : 0,
            bLiora ? State->Progression.LioraStaticTraceRank : 0);
        RefreshLioraTopics();
    }
}

// Stop inherited movement immediately and give the unpaused modal exclusive input.
bool AGirlSaviorCampPlayerController::PresentModal(UUserWidget* Widget, EGirlSaviorCampPage NewPage, int32 ZOrder)
{
    if (!Widget || !Widget->AddToPlayerScreen(ZOrder))
    {
        return false;
    }
    ModalWidget = Widget;
    Page = NewPage;
    SetDisplayedTarget(nullptr);
    SetGameplayInputAvailable(false);
    FlushPressedKeys();
    APawn* ControlledPawn = GetPawn();
    if (UPawnMovementComponent* Movement = ControlledPawn ? ControlledPawn->GetMovementComponent() : nullptr)
    {
        Movement->StopMovementImmediately();
    }

    bShowMouseCursor = true;
    FInputModeUIOnly InputMode;
    InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    InputMode.SetWidgetToFocus(Widget->TakeWidget());
    SetInputMode(InputMode);
    Widget->SetUserFocus(this);
    return true;
}

// Keep the parent widget and support draft alive while the weapon page owns focus.
void AGirlSaviorCampPlayerController::OpenWeaponLoadout()
{
    const auto* Catalog = ActiveCatalog.Get();
    auto* Profile = GetWeaponProfile();
    if (PendingConstruction && bWeaponProfileLoaded)
    {
        RefreshPreparation();
        return;
    }
    if ((Page != EGirlSaviorCampPage::Missions && Page != EGirlSaviorCampPage::Preparation)
        || GirlSavior::FixedTestExpedition::IsMission(InspectedMissionId) || !Catalog || !TableWidget || IsLaunchInProgress())
    {
        return;
    }
    if (!Catalog->WeaponTable || !Profile)
    {
        RefreshPreparation(LOCTEXT("WeaponCatalogUnavailable", "Данные оружия недоступны."));
        return;
    }
    if (!PendingWeaponLoadout.IsSet() && !TryLoadWeaponProfile())
    {
        if (!PresentCampaignRecovery(*Catalog, EGirlSaviorCampPage::CampaignRecovery, WeaponProfileLoadStatus))
        {
            RefreshPreparation(WeaponProfileLoadStatus);
        }
        return;
    }
    FText VerificationError;
    if (!PendingWeaponLoadout.IsSet() && Profile->HasUncertainWrite() && !Profile->VerifyPendingWrite(VerificationError))
    {
        RefreshPreparation(VerificationError);
        return;
    }

    UClass* WidgetClass = WeaponLoadoutWidgetClass.Get();
    auto* Widget = CreateWidget<UGirlSaviorWeaponLoadoutWidget>(this,
        WidgetClass ? WidgetClass : UGirlSaviorWeaponLoadoutWidget::StaticClass());
    const EGirlSaviorCampPage ReturnPage = Page;
    if (PresentModal(Widget, EGirlSaviorCampPage::Weapons))
    {
        TableReturnPage = ReturnPage;
        TableWidget->SetVisibility(ESlateVisibility::Collapsed);
        WeaponDraft = PendingWeaponLoadout.IsSet() ? *PendingWeaponLoadout : Profile->GetConfirmedLoadout();
        SelectedWeapon = NAME_None;
        RefreshWeaponLoadout();
        if (PendingWeaponLoadout.IsSet() && Widget->GetConfirmButton())
        {
            Widget->GetConfirmButton()->SetUserFocus(this);
        }
        else
        {
            Widget->FocusInitialAction();
        }
    }
}

// Validate a card intent by stable ID before the player can assign it to a slot.
void AGirlSaviorCampPlayerController::SelectWeaponCard(FName WeaponId)
{
    const auto* Catalog = ActiveCatalog.Get();
    const auto* Profile = GetWeaponProfile();
    if (Page != EGirlSaviorCampPage::Weapons || PendingWeaponLoadout.IsSet()
        || !Catalog || !Catalog->WeaponTable || !Profile || IsLaunchInProgress())
    {
        return;
    }
    if (!Profile->GetUnlockedWeaponIds().Contains(WeaponId)
        || !Catalog->WeaponTable->FindRow<FGirlSaviorWeaponRow>(WeaponId, TEXT("Camp weapon selection"), false))
    {
        RefreshWeaponLoadout(LOCTEXT("WeaponUnavailable", "Это оружие недоступно."));
        return;
    }
    SelectedWeapon = WeaponId;
    RefreshWeaponLoadout();
}

// Move or swap an equipped weapon; a newly selected weapon replaces the destination.
void AGirlSaviorCampPlayerController::PlaceSelectedWeapon(int32 SlotIndex)
{
    if (Page != EGirlSaviorCampPage::Weapons || PendingWeaponLoadout.IsSet() || SlotIndex < 0
        || SlotIndex >= UE_ARRAY_COUNT(WeaponSlots) || SelectedWeapon.IsNone() || IsLaunchInProgress())
    {
        return;
    }
    FName& Destination = WeaponDraft.*WeaponSlots[SlotIndex];
    if (Destination == SelectedWeapon)
    {
        return;
    }
    for (const auto Slot : WeaponSlots)
    {
        FName& Occupant = WeaponDraft.*Slot;
        if (Occupant == SelectedWeapon)
        {
            Swap(Occupant, Destination);
            RefreshWeaponLoadout();
            return;
        }
    }
    Destination = SelectedWeapon;
    RefreshWeaponLoadout();
}

// Allow temporary empty drafts; only confirmation requires an occupied slot.
void AGirlSaviorCampPlayerController::RemoveWeapon(int32 SlotIndex)
{
    if (Page == EGirlSaviorCampPage::Weapons && !PendingWeaponLoadout.IsSet() && SlotIndex >= 0
        && SlotIndex < UE_ARRAY_COUNT(WeaponSlots) && !IsLaunchInProgress())
    {
        WeaponDraft.*WeaponSlots[SlotIndex] = NAME_None;
        RefreshWeaponLoadout();
        if (auto* Widget = Cast<UGirlSaviorWeaponLoadoutWidget>(ModalWidget))
        {
            Widget->FocusInitialAction();
        }
    }
}

// Keep the draft open on validation or storage failure so confirmation can be retried.
void AGirlSaviorCampPlayerController::ConfirmWeapons()
{
    const auto* Catalog = ActiveCatalog.Get();
    auto* Profile = GetWeaponProfile();
    if (Page != EGirlSaviorCampPage::Weapons || !Catalog || !Catalog->WeaponTable || !Profile || IsLaunchInProgress())
    {
        return;
    }
    FText Error;
    if (Profile->TryConfirmLoadout(*Catalog->WeaponTable, WeaponDraft, Error))
    {
        PendingWeaponLoadout.Reset();
        PendingWeaponWriteStatus = FText::GetEmpty();
        CloseWeaponLoadout();
    }
    else
    {
        const FText Failure = Error.IsEmpty()
            ? LOCTEXT("WeaponConfirmFailed", "Не удалось сохранить набор оружия. Попробуйте ещё раз.") : Error;
        if (Profile->HasUncertainWrite())
        {
            PendingWeaponLoadout = WeaponDraft;
            PendingWeaponWriteStatus = FText::Format(
                LOCTEXT("RetryUncertainWeaponWrite", "{0} Чтобы проверить этот набор снова, нажмите «Подтвердить»."),
                Failure);
        }
        else
        {
            PendingWeaponLoadout.Reset();
            PendingWeaponWriteStatus = FText::GetEmpty();
        }
        RefreshWeaponLoadout(Failure);
        if (const auto* Widget = Cast<UGirlSaviorWeaponLoadoutWidget>(ModalWidget))
        {
            if (auto* Button = Widget->GetConfirmButton())
            {
                Button->SetUserFocus(this);
            }
        }
    }
}

// Render stable catalog order, ownership, and the controller's current weapon draft.
void AGirlSaviorCampPlayerController::RefreshWeaponLoadout(const FText& Status)
{
    const auto* Catalog = ActiveCatalog.Get();
    const auto* Profile = GetWeaponProfile();
    auto* Widget = Cast<UGirlSaviorWeaponLoadoutWidget>(ModalWidget);
    if (!Catalog || !Catalog->WeaponTable || !Profile || !Widget)
    {
        return;
    }
    const UDataTable& Table = *Catalog->WeaponTable;
    const TConstArrayView<FName> Unlocked = Profile->GetUnlockedWeaponIds();
    TArray<FGirlSaviorWeaponCardView> Cards;
    for (const FName Id : Table.GetRowNames())
    {
        if (const auto* Row = Table.FindRow<FGirlSaviorWeaponRow>(Id, TEXT("Camp weapon cards")))
        {
            const bool bOwned = Unlocked.Contains(Id);
            Cards.Add({Id, Row->DisplayName, Row->Description,
                bOwned ? FText::GetEmpty() : LOCTEXT("WeaponLocked", "Оружие ещё не получено."),
                Row->Icon, bOwned, Id == SelectedWeapon, Row->DisplayOrder});
        }
    }
    Cards.Sort([](const FGirlSaviorWeaponCardView& A, const FGirlSaviorWeaponCardView& B)
    {
        return A.DisplayOrder == B.DisplayOrder ? A.WeaponId.LexicalLess(B.WeaponId) : A.DisplayOrder < B.DisplayOrder;
    });

    const FName SlotIds[] = {WeaponDraft.Slot1, WeaponDraft.Slot2, WeaponDraft.Slot3};
    TArray<FGirlSaviorResolvedWeaponSlot> Resolved;
    FText Error;
    const bool bEmpty = WeaponDraft.Slot1.IsNone() && WeaponDraft.Slot2.IsNone() && WeaponDraft.Slot3.IsNone();
    const bool bPendingWrite = PendingWeaponLoadout.IsSet();
    const bool bCanConfirm = bPendingWrite || (!bEmpty && Profile->ValidateLoadout(Table, WeaponDraft, Resolved, Error));
    if (bEmpty)
    {
        Error = LOCTEXT("ChooseWeapon", "Добавьте хотя бы одно оружие.");
    }
    const FText VisibleStatus = bPendingWrite ? PendingWeaponWriteStatus : (Status.IsEmpty() ? Error : Status);
    Widget->Refresh(Cards, BuildWeaponSlotLabels(&Table, &WeaponDraft), SlotIds, !SelectedWeapon.IsNone(),
        bCanConfirm, VisibleStatus);
    if (bPendingWrite)
    {
        for (const auto& Card : Cards)
        {
            if (auto* Button = Widget->GetCardButton(Card.WeaponId))
            {
                Button->SetIsEnabled(false);
            }
        }
        for (int32 Index = 0; Index < FGirlSaviorWeaponLoadout::SlotCount; ++Index)
        {
            if (auto* Button = Widget->GetSlotButton(Index))
            {
                Button->SetIsEnabled(false);
            }
            if (auto* Button = Widget->GetRemoveButton(Index))
            {
                Button->SetIsEnabled(false);
            }
        }
    }
}

void AGirlSaviorCampPlayerController::CloseWeaponLoadout()
{
    WeaponDraft = {};
    SelectedWeapon = NAME_None;
    ReturnToTable(FText::GetEmpty());
}

bool AGirlSaviorCampPlayerController::PresentCampaignRecovery(const UGirlSaviorCampDefinition& Catalog,
    EGirlSaviorCampPage RecoveryPage, const FText& Status)
{
    const bool bReturningToTable = RecoveryPage == EGirlSaviorCampPage::CampaignRecovery;
    const auto* Save = GetCampaignSave();
    const auto* Offer = Save ? Save->GetRecoveryOffer() : nullptr;
    if (!Offer || !Catalog.WeaponTable || (bReturningToTable && !TableWidget))
    {
        return false;
    }
    const FGirlSaviorCampaignRecoveryOffer OfferToPresent = *Offer;
    const EGirlSaviorCampPage ReturnPage = Page;
    UUserWidget* PreviousModal = ModalWidget;
    auto* Widget = CreateWidget<UGirlSaviorCampRecoveryWidget>(this, UGirlSaviorCampRecoveryWidget::StaticClass());
    if (!PresentModal(Widget, RecoveryPage))
    {
        return false;
    }
    PresentedRecoveryOffer = OfferToPresent;
    TableReturnPage = ReturnPage;
    if (bReturningToTable)
    {
        TableWidget->SetVisibility(ESlateVisibility::Collapsed);
    }
    else if (PreviousModal)
    {
        if (SecondaryModal)
        {
            SecondaryModal->UnbindActions();
        }
        PreviousModal->RemoveFromParent();
        SecondaryModal = nullptr;
    }
    Widget->ShowOffer(Status.IsEmpty()
        ? LOCTEXT("RecoveryOffer", "Одна запись повреждена. Восстановить предыдущую исправную запись?") : Status);
    if (!bReturningToTable)
    {
        DeferModalFocus();
    }
    return true;
}

void AGirlSaviorCampPlayerController::ConfirmCampaignRecovery()
{
    const bool bCampArrival = Page == EGirlSaviorCampPage::CampEntryRecovery;
    const auto* Catalog = bCampArrival ? ResolveAuthoredCampCatalog() : ActiveCatalog.Get();
    auto* Save = GetCampaignSave();
    if ((!bCampArrival && Page != EGirlSaviorCampPage::CampaignRecovery) || !PresentedRecoveryOffer.IsSet()
        || !Catalog || !Catalog->WeaponTable || !Save)
    {
        return;
    }
    const FGirlSaviorCampaignRecoveryOffer Offer = *PresentedRecoveryOffer;
    FText Error;
    const bool bRecovered = Save->ConfirmCampaignRecovery(*Catalog->WeaponTable, Offer, Error);
    if (bCampArrival)
    {
        PresentedRecoveryOffer.Reset();
        if (bRecovered)
        {
            ResolveCampArrival();
        }
        else
        {
            PresentCampEntryStatus(Error);
        }
        return;
    }
    bWeaponProfileLoaded = bRecovered;
    if (bRecovered)
    {
        RefreshCampConstructionPresentation();
        TableVisitCampaignId = Save->GetCampaignId();
        RestoreSupportDraft(*Catalog);
    }
    WeaponProfileLoadStatus = bRecovered ? FText::GetEmpty()
        : (Error.IsEmpty() ? LOCTEXT("CampaignRecoveryFailed", "Не удалось восстановить сохранение. Повторите загрузку.") : Error);
    if (const auto* Profile = GetWeaponProfile(); bRecovered && Catalog->ExpeditionCatalog && Profile)
    {
        SelectInitialExpedition(*Catalog, *Profile);
    }
    CloseCampaignRecovery(bRecovered ? LOCTEXT("CampaignRecovered", "Сохранение восстановлено.") : WeaponProfileLoadStatus);
}

void AGirlSaviorCampPlayerController::CloseCampaignRecovery(const FText& Status)
{
    PresentedRecoveryOffer.Reset();
    if (Page == EGirlSaviorCampPage::CampEntryRecovery)
    {
        PresentCampEntryStatus(LOCTEXT("CampEntryRecoveryCancelled", "Восстановление отменено. Повторите загрузку кампании."));
        return;
    }
    ReturnToTable(Status);
}

// Return to the exact view and action that opened the page.
void AGirlSaviorCampPlayerController::ReturnToTable(const FText& Status)
{
    if (ModalWidget)
    {
        ModalWidget->RemoveFromParent();
    }
    ModalWidget = TableWidget;
    Page = TableReturnPage;
    if (TableWidget)
    {
        TableWidget->SetVisibility(ESlateVisibility::Visible);
        RefreshPreparation(Status);
        FInputModeUIOnly InputMode;
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        InputMode.SetWidgetToFocus(TableWidget->TakeWidget());
        SetInputMode(InputMode);
        TableWidget->FocusWeaponEntry(Page == EGirlSaviorCampPage::Preparation);
    }
}

// Keep the same draft and modal when moving from missions to preparation.
void AGirlSaviorCampPlayerController::OpenPreparationPage()
{
    const auto* Catalog = ActiveCatalog.Get();
    if (Page == EGirlSaviorCampPage::Missions && bWeaponProfileLoaded && Catalog && ModalWidget && !IsLaunchInProgress())
    {
        FText Error;
        FGirlSaviorExpeditionSpec SelectedExpedition;
        if (Catalog->ValidateTablePrerequisites(Error) && ResolvePreparableExpedition(SelectedExpedition, Error))
        {
            Page = EGirlSaviorCampPage::Preparation;
        }
        RefreshPreparation(Error);
        if (Page == EGirlSaviorCampPage::Preparation && TableWidget && IsSeamlessWorld())
            TableWidget->FocusPreparationAction();
        else
            ModalWidget->SetUserFocus(this);
    }
}

bool AGirlSaviorCampPlayerController::ResolvePreparableExpedition(FGirlSaviorExpeditionSpec& OutSpec, FText& OutError) const
{
    const auto* Catalog = ActiveCatalog.Get();
    if (Catalog && InspectedMissionId != Draft.GetMissionId())
    {
        OutError = LOCTEXT("CannotPrepareInspectedExpedition", "Вылазка недоступна.");
        return false;
    }
    if (!Catalog || Draft.GetMissionId().IsNone())
    {
        OutError = LOCTEXT("NoMissions", "Нет доступных вылазок.");
        return false;
    }
    if (!Catalog->ResolveExpedition(Draft.GetMissionId(), OutSpec, OutError))
    {
        return false;
    }
    if (!IsSeamlessWorld() && Catalog->ExpeditionCatalog && !GirlSavior::FixedTestExpedition::IsMission(OutSpec.MissionId)
        && OutSpec.RegionId != SelectedRegionId)
    {
        OutError = LOCTEXT("MissionOutsideSelectedRegion", "Выберите вылазку в этом регионе.");
        return false;
    }
    if (IsSeamlessWorld())
    {
        const auto* Save = GetCampaignSave();
        if (!Save || !bWeaponProfileLoaded || Save->GetCampaignId() != TableVisitCampaignId
            || !GirlSavior::CampPaths::Missions(*Catalog, Save->GetCommittedCampaignState()).Contains(OutSpec.MissionId))
        {
            OutError = LOCTEXT("PreparationUnavailable", "Подготовка недоступна.");
            return false;
        }
        const auto Door = Save->ProjectVisitDoor(*Catalog, OutSpec.MissionId);
        using EAvailability = EGirlSaviorVisitAvailability;
        if (!Door.bPendingTransfer && (Door.Availability == EAvailability::Available
            || Door.Availability == EAvailability::Suspended)) return true;
        if (Door.Availability == EAvailability::Completed)
        {
            OutError = LOCTEXT("DoorCompleted", "Вылазка завершена.");
            return false;
        }
        if (Door.Availability != EAvailability::Locked)
        {
            OutError = LOCTEXT("DoorUnavailable", "Вход временно недоступен.");
            return false;
        }
        const auto* State = Save->GetCommittedCampaignState();
        if (State && !GirlSavior::ExpeditionAccess::ValidateExpeditionCampaignAccess(OutSpec, *State, OutError)) return false;
        OutError = OutSpec.Mode == EGirlSaviorExpeditionMode::Hunt ? HuntLockedStatus(*Catalog, OutSpec)
            : LOCTEXT("DoorLocked", "Вход закрыт.");
        return false;
    }
    if (OutSpec.Mode == EGirlSaviorExpeditionMode::LegacyCombat)
    {
        return true;
    }
    auto* Profile = GetWeaponProfile();
    if (!bWeaponProfileLoaded || !Profile)
    {
        OutError = WeaponProfileLoadStatus;
        return false;
    }
    const auto* CampaignState = FindTableCampaignState(Profile, TableVisitCampaignId);
    if (!CampaignState)
    {
        OutError = LOCTEXT("MissionCampaignUnavailable", "Не удалось подтвердить данные кампании.");
        return false;
    }
    if (GirlSavior::FixedTestExpedition::IsMission(OutSpec.MissionId))
    {
        return true;
    }
    if (!GirlSavior::ExpeditionAccess::ValidateExpeditionCampaignAccess(OutSpec, *CampaignState, OutError))
    {
        return false;
    }
    if (!MeetsHuntPrerequisite(OutSpec, Profile))
    {
        OutError = HuntLockedStatus(*Catalog, OutSpec);
        return false;
    }
    if (OutSpec.Mode == EGirlSaviorExpeditionMode::HeroineRescue
        && GetRescuedHeroineIds().Contains(OutSpec.RescuedHeroineId))
    {
        OutError = LOCTEXT("HeroineAlreadyRescued", "Эта героиня уже спасена. Её можно выбрать в поддержку.");
        return false;
    }
    if (OutSpec.Mode == EGirlSaviorExpeditionMode::WeaponSearch
        && Profile->GetUnlockedWeaponIds().Contains(OutSpec.RewardWeaponId) && !OutSpec.CanReplayForResources())
    {
        OutError = LOCTEXT("AlreadyExtracted", "Оружие из этой вылазки уже вынесено.");
        return false;
    }
    return true;
}

// Apply a toggle by stable ID and keep any rejected selection feedback on the same page.
void AGirlSaviorCampPlayerController::ToggleAbility(FName AbilityId)
{
    const auto* Catalog = ActiveCatalog.Get();
    if (Page != EGirlSaviorCampPage::Preparation || !Catalog || IsLaunchInProgress())
    {
        return;
    }

    const auto Offer = Catalog->FindOffer(AbilityId);
    const EGirlSaviorCampSelectionChange Change = Offer.Heroine && GetRescuedHeroineIds().Contains(Offer.Heroine->HeroineId)
        ? Draft.ToggleAbility(*Catalog, AbilityId) : EGirlSaviorCampSelectionChange::Unavailable;
    FText Status;
    if (Change == EGirlSaviorCampSelectionChange::Full)
    {
        Status = LOCTEXT("SelectionFull", "Уберите одно умение, чтобы выбрать другое.");
    }
    else if (Change == EGirlSaviorCampSelectionChange::Unavailable)
    {
        Status = LOCTEXT("AbilityUnavailable", "Это умение недоступно.");
    }
    RefreshPreparation(Status);
}

void AGirlSaviorCampPlayerController::AssignSupportSlot(int32 SlotIndex, FName AbilityId)
{
    const auto* Catalog = ActiveCatalog.Get();
    if (Page != EGirlSaviorCampPage::Preparation || !Catalog || IsLaunchInProgress())
    {
        return;
    }
    const auto Offer = Catalog->FindOffer(AbilityId);
    const bool bAvailable = AbilityId.IsNone()
        || (Offer.Heroine && GetRescuedHeroineIds().Contains(Offer.Heroine->HeroineId));
    if (bAvailable && Draft.TryAssignSupportSlot(*Catalog, SlotIndex, AbilityId))
    {
        RefreshPreparation();
    }
    else
    {
        RefreshPreparation(LOCTEXT("SupportSlotUnavailable", "Эту героиню нельзя выбрать в слот."));
    }
}

// Refresh only the presentation. There is one native eligibility rule for both the UI and the action.
void AGirlSaviorCampPlayerController::RefreshPreparation(const FText& Status)
{
    if (Page == EGirlSaviorCampPage::ContinueExpedition || Page == EGirlSaviorCampPage::Buildings)
    {
        return;
    }
    const auto* Catalog = ActiveCatalog.Get();
    auto* Widget = Cast<UGirlSaviorCampPreparationWidget>(ModalWidget);
    if (!Catalog || !Widget)
    {
        return;
    }

    FGirlSaviorSupportOffer First;
    FGirlSaviorSupportOffer Second;
    FText Error;
    const bool bFixedTest = GirlSavior::FixedTestExpedition::IsMission(InspectedMissionId);
    const bool bOnPreparation = Page == EGirlSaviorCampPage::Preparation;
    const bool bLaunchInProgress = IsLaunchInProgress();
    const bool bValidCatalog = bOnPreparation || Catalog->ValidateTablePrerequisites(Error);
    FGirlSaviorExpeditionSpec SelectedExpedition;
    FText MissionError;
    const bool bCanPrepare = bValidCatalog && ResolvePreparableExpedition(SelectedExpedition, MissionError);
    const bool bValidSupport = bCanPrepare && bOnPreparation && !bLaunchInProgress
        && Draft.ResolveForLaunch(*Catalog, First, Second, Error);
    const auto* Profile = GetWeaponProfile();
    const bool bProfileAvailable = bWeaponProfileLoaded && Profile;
    const bool bStaleVisit = bProfileAvailable && TableVisitCampaignId.IsValid() && Profile->GetCampaignId() != TableVisitCampaignId;
    const bool bPendingLoadout = PendingWeaponLoadout.IsSet();
    const bool bWriteUncertain = Profile && Profile->HasUncertainWrite();
    const auto RescuedHeroineIds = GetRescuedHeroineIds();
    const bool bOwnedSupport = (!First.Heroine || RescuedHeroineIds.Contains(First.Heroine->HeroineId))
        && (!Second.Heroine || RescuedHeroineIds.Contains(Second.Heroine->HeroineId));
    const bool bIsolatedLaunch = bProfileAvailable && Profile->GetCampaignSave()
        && (IsSeamlessWorld() || Profile->GetCampaignSave()->UsesIsolatedCampaignStorage());
    bool bCanLaunch = bValidSupport && bOwnedSupport && bIsolatedLaunch && !bPendingLoadout && !bWriteUncertain && !PendingConstruction;
    FText VisibleStatus = Status;
    if (bStaleVisit)
    {
        VisibleStatus = LOCTEXT("OpenTableForCurrentCampaign", "Кампания изменилась. Откройте стол заново.");
    }
    else if (!bValidCatalog)
    {
        UE_LOG(LogGirlSaviorCamp, Warning, TEXT("%s"), *Error.ToString());
        VisibleStatus = LOCTEXT("InvalidCatalog", "Данные вылазки недоступны.");
    }
    else if (bOnPreparation && Draft.GetAbilityIds().Num() == FGirlSaviorCampPreparation::SlotCount
        && !bValidSupport && VisibleStatus.IsEmpty() && !bLaunchInProgress)
    {
        UE_LOG(LogGirlSaviorCamp, Warning, TEXT("%s"), *Error.ToString());
        VisibleStatus = LOCTEXT("InvalidPreparation", "Проверьте карты вылазки и выбранные умения.");
    }
    if (!bProfileAvailable && VisibleStatus.IsEmpty())
    {
        VisibleStatus = WeaponProfileLoadStatus;
    }
    if (bPendingLoadout)
    {
        VisibleStatus = PendingWeaponWriteStatus;
    }
    else if (bProfileAvailable && bWriteUncertain && VisibleStatus.IsEmpty())
    {
        VisibleStatus = LOCTEXT("CampaignWriteUncertain", "Не удалось проверить результат записи кампании.");
    }
    if (PendingConstruction)
    {
        VisibleStatus = LOCTEXT("CheckConstruction", "Откройте «Постройки» и повторите проверку покупки.");
    }
    if (!bCanPrepare && VisibleStatus.IsEmpty())
    {
        VisibleStatus = MissionError;
    }
    if (VisibleStatus.IsEmpty() && bOnPreparation && bCanPrepare && bFixedTest)
    {
        VisibleStatus = LOCTEXT("FixedTestLoadout", "Тестовый набор: стартовый пистолет, без поддержки.");
    }
    if (VisibleStatus.IsEmpty() && bOnPreparation && bCanPrepare && bProfileAvailable
        && SelectedExpedition.CanReplayForResources()
        && Profile->GetUnlockedWeaponIds().Contains(SelectedExpedition.RewardWeaponId))
    {
        VisibleStatus = ResourceReplayObjective();
    }
    if (VisibleStatus.IsEmpty() && bOnPreparation && bCanPrepare && SelectedExpedition.Mode == EGirlSaviorExpeditionMode::Hunt)
    {
        VisibleStatus = HuntObjectiveText(SelectedExpedition);
    }
    if (VisibleStatus.IsEmpty() && bOnPreparation && bCanPrepare && SelectedExpedition.Mode == EGirlSaviorExpeditionMode::ResourceGathering)
    {
        VisibleStatus = GatheringObjectiveText();
    }
    const FGirlSaviorWeaponLoadout StarterLoadout;
    const auto* DisplayLoadout = bProfileAvailable ? &Profile->GetConfirmedLoadout() : nullptr;
    const auto Labels = BuildWeaponSlotLabels(Catalog->WeaponTable.Get(), bFixedTest ? &StarterLoadout : DisplayLoadout);
    if (!bOnPreparation)
    {
        FText RegionName;
        FName NextOpenRegion;
        const auto* CampaignState = FindTableCampaignState(bProfileAvailable ? Profile : nullptr, TableVisitCampaignId);
        if (const auto* Regions = (bStaleVisit || IsSeamlessWorld()) ? nullptr : Catalog->ExpeditionCatalog.Get())
        {
            const auto OpenRegions = GetOpenTableRegionIds(*Regions, CampaignState);
            const int32 Index = OpenRegions.IndexOfByKey(SelectedRegionId);
            if (OpenRegions.Num() > 1 && Index != INDEX_NONE) NextOpenRegion = OpenRegions[(Index + 1) % OpenRegions.Num()];
            const auto* Row = Regions->Regions.FindByPredicate([this](const auto& Region) { return Region.RegionId == SelectedRegionId; });
            RegionName = Row ? Row->DisplayName : LOCTEXT("ImplicitStartingRegion", "Стартовый район");
        }
        Widget->RefreshRegionSelector(RegionName, NextOpenRegion);
        auto Cards = bStaleVisit ? TArray<FGirlSaviorExpeditionCardView>{}
            : BuildExpeditionCardViews(*Catalog, SelectedRegionId, bValidCatalog, bProfileAvailable ? Profile : nullptr, CampaignState, IsSeamlessWorld());
        if (IsSeamlessWorld())
        {
            if (const auto* Save = GetCampaignSave(); Save && CampaignState && bValidCatalog)
            {
                for (auto& Card : Cards)
                {
                    const auto Door = Save->ProjectVisitDoor(*Catalog, Card.MissionId);
                    using EAvailability = EGirlSaviorVisitAvailability;
                    if (Door.bPendingTransfer || Door.Availability == EAvailability::Unavailable
                        || Door.Availability == EAvailability::Active)
                    {
                        Card.Status = EGirlSaviorExpeditionCardStatus::Unavailable;
                        Card.StatusText = LOCTEXT("DoorUnavailable", "Вход временно недоступен.");
                    }
                    else if (Door.Availability == EAvailability::Completed)
                    {
                        Card.Status = EGirlSaviorExpeditionCardStatus::Completed;
                    }
                    else if (Door.Availability == EAvailability::Locked)
                    {
                        Card.Status = EGirlSaviorExpeditionCardStatus::Unavailable;
                    }
                    else
                    {
                        Card.Status = EGirlSaviorExpeditionCardStatus::Available;
                        if (Door.Door.Mode == EGirlSaviorExpeditionResultRunType::ResourceReplay)
                        {
                            Card.DisplayName = LOCTEXT("SavedReplayPath", "Справа · Сбор ресурсов");
                            Card.RewardIcon = nullptr;
                            Card.RewardName = LOCTEXT("ReplayLoot", "Материалы для улучшений");
                        }
                        if (const auto* Visit = CampaignState->Visits.FindDoor(Card.MissionId);
                            Door.Availability == EAvailability::Suspended && Visit)
                        {
                            Card.StatusText = FText::Format(LOCTEXT("ReturnToDoor", "Поход отложен · {0}"),
                                DescribeSuspendedObjective(Visit->Checkpoint));
                        }
                    }
                }
            }
        }
        if (Cards.IsEmpty() && Catalog->ExpeditionCatalog && bProfileAvailable && !bStaleVisit && Status.IsEmpty() && bValidCatalog
            && !bPendingLoadout && !bWriteUncertain && !PendingConstruction)
        {
            VisibleStatus = LOCTEXT("RegionWithoutMissions", "Пока нет доступных вылазок.");
        }
        Widget->RefreshExpeditionCards(Cards, InspectedMissionId);
    }
    FText WeaponActionLabel = LOCTEXT("WeaponLoadout", "Набор оружия");
    if (bPendingLoadout)
    {
        WeaponActionLabel = LOCTEXT("RetryWeaponWrite", "Повторить сохранение");
    }
    else if (!bProfileAvailable && Profile && Profile->GetRecoveryOffer())
    {
        WeaponActionLabel = LOCTEXT("OpenCampaignRecovery", "Восстановить сохранение");
    }
    else if (bWriteUncertain && bProfileAvailable)
    {
        WeaponActionLabel = LOCTEXT("VerifyCampaignWrite", "Проверить запись");
    }
    else if (!bProfileAvailable)
    {
        WeaponActionLabel = LOCTEXT("RetryCampaignLoad", "Повторить загрузку");
    }
    const auto* PreparationState = FindTableCampaignState(bProfileAvailable ? Profile : nullptr, TableVisitCampaignId);
    if (bOnPreparation && bProfileAvailable && !bIsolatedLaunch && VisibleStatus.IsEmpty())
    {
        VisibleStatus = LOCTEXT("PassagePending", "Входы в Бездну пока закрыты.");
    }
    const bool bRingRequested = PreparationState && GirlSavior::Story::CanSearchForLioraCopperRing(*PreparationState);
    const auto* Suspended = PreparationState ? PreparationState->Visits.FindDoor(Draft.GetMissionId()) : nullptr;
    const FGuid ReservedRun = PreparationState ? PreparationState->Visits.FindRequestReservation(
        GirlSavior::ExpeditionRequests::LioraCopperRingId, PreparationState->GetActiveExpeditionCheckpoint()) : FGuid{};
    const bool bRequestReserved = ReservedRun.IsValid();
    const bool bCanSearch = bRingRequested && bOnPreparation && bCanPrepare && !Suspended && !bRequestReserved
        && (IsSeamlessWorld() ? IsWeaponPath(SelectedExpedition.Mode)
            : Draft.GetMissionId() == GirlSavior::ExpeditionRequests::GatheringMissionId);
    FText FinalReward;
    bool bCanChooseReward = false;
    if (IsSeamlessWorld() && bOnPreparation && bCanPrepare && PreparationState)
    {
        if (SelectedExpedition.Mode == EGirlSaviorExpeditionMode::Hunt)
        {
            bCanChooseReward = !Suspended && !bWriteUncertain && !bLaunchInProgress;
            const FName MaterialId = Suspended ? GirlSavior::ExpeditionRewards::GetFrozenMaterial(Suspended->Checkpoint.Loot)
                : GirlSavior::ExpeditionRewards::ForWeapon(Draft.HuntTargetId);
            const auto* Materials = SelectedExpedition.CombatLootProfile
                ? SelectedExpedition.CombatLootProfile->MaterialTable.Get() : nullptr;
            const auto* Material = Materials && !MaterialId.IsNone()
                ? Materials->FindRow<FGirlSaviorMaterialRow>(MaterialId, TEXT("Camp Hunt reward"), false) : nullptr;
            const auto* Weapon = Catalog->WeaponTable && !Draft.HuntTargetId.IsNone()
                ? Catalog->WeaponTable->FindRow<FGirlSaviorWeaponRow>(Draft.HuntTargetId, TEXT("Camp Hunt target"), false) : nullptr;
            if (Suspended)
            {
                FinalReward = Material ? FText::Format(LOCTEXT("FrozenReward", "Награда похода · {0}"), Material->DisplayName)
                    : LOCTEXT("SavedReward", "Награда сохранена в походе");
            }
            else if (Weapon && Material && Profile->GetUnlockedWeaponIds().Contains(Draft.HuntTargetId))
            {
                FinalReward = FText::Format(LOCTEXT("HuntReward", "Сундук · {0} · {1}  ›"), Weapon->DisplayName, Material->DisplayName);
            }
            else
            {
                FinalReward = LOCTEXT("ChooseReward", "Выберите оружие для награды из сундука  ›");
                bCanLaunch = false;
            }
        }
        else
        {
            FinalReward = LOCTEXT("RandomReward", "Финальный сундук · 1 случайный уникальный ресурс");
        }
        if (Status.IsEmpty() && !bWriteUncertain && !bPendingLoadout && !PendingConstruction)
        {
            if (Suspended)
            {
                VisibleStatus = FText::Format(LOCTEXT("FrozenObjective", "Поход отложен · {0}. Можно изменить снаряжение и поддержку."),
                    DescribeSuspendedObjective(Suspended->Checkpoint));
            }
            if (bRequestReserved && IsWeaponPath(SelectedExpedition.Mode))
            {
                VisibleStatus = Suspended && Suspended->Visit.RunId == ReservedRun
                    ? FText::Format(LOCTEXT("RingThisRun", "{0} · Поиск медного кольца"), VisibleStatus)
                    : FText::Format(LOCTEXT("RingOtherRun", "{0} · Кольцо Лиоры ищем в другом походе."), VisibleStatus);
            }
        }
    }
    Widget->ShowFinalReward(FinalReward, bCanChooseReward);
    if (bRingRequested && !bRequestReserved && !bFixedTest && !bOnPreparation && VisibleStatus.IsEmpty())
    {
        VisibleStatus = LOCTEXT("BoardRingSearch", "Просьба Лиоры · включите поиск кольца при подготовке похода за оружием или ресурсами.");
    }
    if (IsSeamlessWorld() && bCanPrepare)
    {
        SelectedExpedition.DisplayName = SelectedExpedition.CanReplayForResources() && bProfileAvailable
            && Profile->GetUnlockedWeaponIds().Contains(SelectedExpedition.RewardWeaponId)
            ? LOCTEXT("SavedReplayPath", "Справа · Сбор ресурсов") : CampPathLabel(SelectedExpedition);
        if (SelectedExpedition.Mode == EGirlSaviorExpeditionMode::Reconnaissance)
        {
            SelectedExpedition.Description = LOCTEXT("AbyssSurveyGoal", "Активируйте два ориентира и вернитесь в Лагерь.");
        }
    }
    if (IsSeamlessWorld() && bCanPrepare && !bOnPreparation && VisibleStatus.IsEmpty())
    {
        VisibleStatus = SelectedExpedition.DisplayName;
    }
    Widget->Refresh(*Catalog, SelectedExpedition.DisplayName, SelectedExpedition.Description,
        BuildRescueCardView(*Catalog, SelectedExpedition), bFixedTest ? TConstArrayView<FName>{} : Draft.GetAbilityIds(),
        bOnPreparation, bCanLaunch, VisibleStatus, Labels, WeaponActionLabel,
        !bFixedTest && Catalog->WeaponTable && Profile && !bLaunchInProgress && (!PendingConstruction || !bProfileAvailable), bCanPrepare && bProfileAvailable && !bLaunchInProgress,
        bCanSearch, Draft.bSearchForLioraRing, PreparationState ? PreparationState->Progression.LioraChainLightningRank : 0,
        PreparationState ? PreparationState->Progression.LioraStaticTraceRank : 0, !bFixedTest);
}

// The session validates and snapshots the draft before scheduling absolute map travel.
void AGirlSaviorCampPlayerController::RequestResume()
{
    if (IsSeamlessWorld() || Page != EGirlSaviorCampPage::ContinueExpedition || !TableWidget || !ActiveCatalog.IsValid() || IsLaunchInProgress()) return;
    auto* Session = GetExpeditionSession();
    FText Error;
    if (!Session || !Session->RequestResume(*GetWorld(), *ActiveCatalog.Get(), PresentedCheckpointCampaignId,
        PresentedCheckpointRunId, PresentedCheckpointGeneration, Error))
    {
        HandleLaunchFailure(*GetWorld(), Error);
        return;
    }
    TableWidget->ShowCheckpoint(PresentedCheckpointLabel, LOCTEXT("ResumeTravel", "Загрузка контрольной точки…"), false);
}

void AGirlSaviorCampPlayerController::CycleHuntTarget()
{
    const auto* Profile = GetWeaponProfile();
    FGirlSaviorExpeditionSpec Spec;
    FText Error;
    if (!IsSeamlessWorld() || Page != EGirlSaviorCampPage::Preparation || !Profile || IsLaunchInProgress()
        || !ResolvePreparableExpedition(Spec, Error) || Spec.Mode != EGirlSaviorExpeditionMode::Hunt) return;
    const auto* State = FindTableCampaignState(Profile, TableVisitCampaignId);
    if (!State || State->Visits.FindDoor(Spec.MissionId)) return;
    const auto& Owned = Profile->GetUnlockedWeaponIds();
    const int32 Current = Owned.IndexOfByKey(Draft.HuntTargetId);
    for (int32 Offset = 1; Offset <= Owned.Num(); ++Offset)
    {
        const FName Candidate = Owned[(Current + Offset) % Owned.Num()];
        if (GirlSavior::ExpeditionRewards::ForWeapon(Candidate).IsNone()) continue;
        Draft.HuntTargetId = Candidate;
        RefreshPreparation();
        return;
    }
}

void AGirlSaviorCampPlayerController::ToggleRingSearch()
{
    const auto* State = FindTableCampaignState(GetWeaponProfile(), TableVisitCampaignId);
    if (Page == EGirlSaviorCampPage::Preparation && !IsLaunchInProgress() && State
        && !State->Visits.FindDoor(Draft.GetMissionId())
        && !State->Visits.FindRequestReservation(GirlSavior::ExpeditionRequests::LioraCopperRingId,
            State->GetActiveExpeditionCheckpoint()).IsValid()
        && GirlSavior::Story::CanSearchForLioraCopperRing(*State))
    {
        FGirlSaviorExpeditionSpec Spec;
        FText Error;
        if (!ResolvePreparableExpedition(Spec, Error) || !IsWeaponPath(Spec.Mode)
            || (!IsSeamlessWorld() && Draft.GetMissionId() != GirlSavior::ExpeditionRequests::GatheringMissionId)) return;
        Draft.bSearchForLioraRing = !Draft.bSearchForLioraRing;
        RefreshPreparation();
    }
}

void AGirlSaviorCampPlayerController::RequestLaunch()
{
    const auto* Catalog = ActiveCatalog.Get();
    if (Page != EGirlSaviorCampPage::Preparation || !Catalog || IsLaunchInProgress())
    {
        return;
    }

    FText Error;
    const auto* Profile = GetWeaponProfile();
    if (!bWeaponProfileLoaded || PendingWeaponLoadout.IsSet() || PendingConstruction || !Profile || Profile->HasUncertainWrite())
    {
        RefreshPreparation();
        return;
    }
    if (IsSeamlessWorld())
    {
        auto* Save = GetCampaignSave();
        FGirlSaviorExpeditionSpec Spec;
        if (Save && ResolvePreparableExpedition(Spec, Error))
        {
            const auto* State = Save->GetCommittedCampaignState();
            if (!State) return;
            const bool bSuspended = State->Visits.FindDoor(Spec.MissionId) != nullptr;
            const bool bChooseTarget = !bSuspended && Spec.Mode == EGirlSaviorExpeditionMode::Hunt;
            if (bChooseTarget && GirlSavior::ExpeditionRewards::ForWeapon(Draft.HuntTargetId).IsNone())
            {
                RefreshPreparation(LOCTEXT("MissingHuntTarget", "Выберите оружие для награды."));
                return;
            }
            const auto Result = Save->TryConfirmPreparation(*Catalog, TableVisitCampaignId, Save->GetGeneration(),
                Draft.GetAbilityIds(), Draft.GetMissionId(), bSuspended ? State->bSearchForLioraRing : Draft.bSearchForLioraRing,
                Error, bChooseTarget ? Draft.HuntTargetId : NAME_None);
            if (Result == EGirlSaviorCampaignCommitResult::Applied || Result == EGirlSaviorCampaignCommitResult::AlreadyApplied
                || Result == EGirlSaviorCampaignCommitResult::NoChange)
            {
                CloseModal();
                if (auto* Transition = GetWorld()->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>())
                {
                    Transition->ShowCampReturnFeedback(LOCTEXT("PreparationSaved", "Подготовка сохранена. Пройдите через дверь нужной вылазки."));
                }
                return;
            }
        }
        RefreshPreparation(Error.IsEmpty() ? LOCTEXT("PreparationFailed", "Не удалось сохранить подготовку.") : Error);
        return;
    }
    auto* Session = GetExpeditionSession();
    if (!Session || !Draft.RequestExpeditionLaunch(*GetWorld(), *Catalog, *Session, Error, TableVisitCampaignId))
    {
        HandleLaunchFailure(*GetWorld(), Error);
        return;
    }
    RefreshPreparation(LOCTEXT("TravelPending", "Загрузка боевого маршрута…"));
}

void AGirlSaviorCampPlayerController::HandleLaunchFailure(UWorld& OriginWorld, const FText& Error)
{
    if (&OriginWorld == GetWorld() && Page == EGirlSaviorCampPage::ContinueExpedition && TableWidget)
    {
        TableWidget->ShowCheckpoint(PresentedCheckpointLabel, Error.IsEmpty()
            ? LOCTEXT("ResumeFailed", "Не удалось продолжить вылазку.") : Error, true);
        return;
    }
    if (&OriginWorld != GetWorld() || Page != EGirlSaviorCampPage::Preparation)
    {
        return;
    }
    RefreshPreparation(Error.IsEmpty() ? LOCTEXT("InvalidLaunch", "Не удалось отправиться в вылазку.") : Error);
    if (auto* Preparation = Cast<UGirlSaviorCampPreparationWidget>(ModalWidget))
    {
        Preparation->FocusAfterLaunchFailure();
    }
}

UGirlSaviorExpeditionSessionSubsystem* AGirlSaviorCampPlayerController::GetExpeditionSession() const
{
    return UGameInstance::GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>(GetGameInstance());
}

UGirlSaviorWeaponProfileSubsystem* AGirlSaviorCampPlayerController::GetWeaponProfile() const
{
    return UGameInstance::GetSubsystem<UGirlSaviorWeaponProfileSubsystem>(GetGameInstance());
}

// Keep button, keyboard and Blueprint requests behind the same pending-travel gate.
bool AGirlSaviorCampPlayerController::IsLaunchInProgress() const
{
    const auto* Session = GetExpeditionSession();
    return Session && Session->IsLaunchPendingFrom(*GetWorld());
}

// Back from preparation preserves the draft. Back from a top-level panel ends the visit.
void AGirlSaviorCampPlayerController::RequestBack()
{
    if (IsLaunchInProgress() || (PendingStoryAction.IsSet()
        && (Page == EGirlSaviorCampPage::Progression || Page == EGirlSaviorCampPage::Heroine)))
    {
        return;
    }
    if (Page == EGirlSaviorCampPage::VisualNovel)
    {
        HandleStoryAction(EGirlSaviorVisualNovelAction::Back, NAME_None);
    }
    else if (Page == EGirlSaviorCampPage::AbandonConfirmation)
    {
        CancelAbandon();
    }
    else if (Page == EGirlSaviorCampPage::ResultsPause)
    {
        CloseResultsPause();
    }
    else if (Page == EGirlSaviorCampPage::Results)
    {
        OpenResultsPause();
    }
    else if (Page == EGirlSaviorCampPage::CampEntryStatus)
    {
        return;
    }
    else if (Page == EGirlSaviorCampPage::Weapons)
    {
        CloseWeaponLoadout();
    }
    else if (Page == EGirlSaviorCampPage::CampaignRecovery || Page == EGirlSaviorCampPage::CampEntryRecovery)
    {
        CloseCampaignRecovery();
    }
    else if (Page == EGirlSaviorCampPage::Preparation && ModalWidget)
    {
        Page = EGirlSaviorCampPage::Missions;
        RefreshPreparation();
        if (TableWidget)
        {
            TableWidget->FocusMissionSelection();
        }
    }
    else if (Page != EGirlSaviorCampPage::Walking)
    {
        CloseModal();
    }
}

// Restore gameplay only after clearing held keys and returning keyboard focus to the viewport.
void AGirlSaviorCampPlayerController::CloseModal()
{
    if (Page == EGirlSaviorCampPage::CampEntryStatus || Page == EGirlSaviorCampPage::CampEntryRecovery
        || Page == EGirlSaviorCampPage::Results || Page == EGirlSaviorCampPage::ResultsPause)
    {
        return;
    }
    ResumeCampWalking();
}

void AGirlSaviorCampPlayerController::ResumeCampWalking()
{
    ResetPanel();
    FlushPressedKeys();
    RestoreGameplayInputMode();
    if (bInPassage) bShowMouseCursor = false;
    UWidgetBlueprintLibrary::SetFocusToGameViewport();
    SetGameplayInputAvailable(true);
    if (PromptWidgetClass && !PromptWidget)
    {
        PromptWidget = CreateWidget<UGirlSaviorCampPromptWidget>(this, PromptWidgetClass);
        if (PromptWidget && PromptWidget->AddToPlayerScreen())
        {
            PromptWidget->SetPrompt(FText::GetEmpty());
            GetWorldTimerManager().SetTimer(InteractionPoll, this, &ThisClass::PollInteraction, 0.1f, true);
        }
        else
        {
            UE_LOG(LogGirlSaviorCamp, Error, TEXT("%s could not create the Camp prompt."), *GetName());
            PromptWidget = nullptr;
        }
    }
    PollInteraction();
}

// Dismiss the modal and discard visit state without touching the input mode.
void AGirlSaviorCampPlayerController::ResetPanel()
{
    ResetStoryVisit();
    ResetResultModals();
    if (TableWidget && TableWidget.Get() != ModalWidget.Get())
    {
        TableWidget->RemoveFromParent();
    }
    TableWidget = nullptr;
    if (ModalWidget)
    {
        ModalWidget->RemoveFromParent();
        ModalWidget = nullptr;
    }
    PresentedConstruction.Reset();
    TableVisitCampaignId.Invalidate();
    SelectedBuilding = EGirlSaviorCampBuilding::ExpeditionTable;
    ActiveCatalog.Reset();
    LegacyProbeCatalog = nullptr;
    Draft = {};
    InspectedMissionId = NAME_None;
    WeaponDraft = {};
    SelectedWeapon = NAME_None;
    PresentedRecoveryOffer.Reset();
    WeaponProfileLoadStatus = FText::GetEmpty();
    bWeaponProfileLoaded = false;
    Page = EGirlSaviorCampPage::Walking;
}

// Clear timers and widget references when leaving or replacing the Camp pawn.
void AGirlSaviorCampPlayerController::ResetCamp()
{
    GetWorldTimerManager().ClearTimer(CampArrivalTimer);
    GetWorldTimerManager().ClearTimer(InteractionPoll);
    ResetPanel();
    DisplayedTarget.Reset();
    ExpeditionTable.Reset();
    if (PromptWidget)
    {
        PromptWidget->RemoveFromParent();
        PromptWidget = nullptr;
    }
}

#undef LOCTEXT_NAMESPACE
