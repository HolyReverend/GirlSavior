#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/GirlSaviorFixedTestExpedition.h"
#include "UObject/StrongObjectPtr.h"
#include "Algo/AllOf.h"

#include "Story/GirlSaviorRelationshipProgression.h"

#include "Camp/GirlSaviorCampDefinition.h"
#include "Core/GirlSaviorMainMenu.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionAccess.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Progression/GirlSaviorRescueObjectiveReceipt.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleRewards.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDefinition.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Kismet/GameplayStatics.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Weapons/GirlSaviorFirearm.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionSession"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorExpeditionSession, Log, All);

namespace GirlSavior::ExpeditionTravel
{
constexpr const TCHAR* RunOption = TEXT("CampRunId");
constexpr float LoadedWorldAcknowledgementSeconds = 15.f;

// Compare full asset packages after removing only Unreal's play-world prefix.
FString MapPackage(const UWorld& World)
{
    return UWorld::RemovePIEPrefix(World.GetPackage()->GetName());
}

bool MatchesMap(const UWorld& World, const TSoftObjectPtr<UWorld>& Map)
{
    return !Map.IsNull() && FName(*MapPackage(World)) == Map.ToSoftObjectPath().GetLongPackageFName();
}

// The engine may rewrite this string during validation. Keep the original soft reference immutable.
bool CanOpenMap(const TSoftObjectPtr<UWorld>& Map)
{
    FString Package = Map.ToSoftObjectPath().GetLongPackageName();
    return GEngine && !Package.IsEmpty() && GEngine->MakeSureMapNameIsValid(Package);
}

FString AbilityList(const TArray<FName>& Ids)
{
    return FString::JoinBy(Ids, TEXT(","), [](FName Id) { return Id.ToString(); });
}

EGirlSaviorExpeditionResultRunType GetRunType(const FGirlSaviorExpeditionLaunch& Launch)
{
    using FRunType = EGirlSaviorExpeditionResultRunType;
    switch (Launch.MissionSpec.Mode)
    {
    case EGirlSaviorExpeditionMode::WeaponSearch:
        return Launch.bReplayForResources ? FRunType::ResourceReplay : FRunType::Weapon;
    case EGirlSaviorExpeditionMode::HeroineRescue:
        return FRunType::HeroineRescue;
    case EGirlSaviorExpeditionMode::Hunt:
        return FRunType::Hunt;
    case EGirlSaviorExpeditionMode::ResourceGathering:
        return FRunType::ResourceGathering;
    case EGirlSaviorExpeditionMode::Reconnaissance:
        return FRunType::Reconnaissance;
    default:
        return FRunType::CombatClear;
    }
}

bool MatchesCheckpointMission(const FGirlSaviorExpeditionLaunch& Launch, const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto& Spec = Launch.MissionSpec;
    if (Spec.Mode == EGirlSaviorExpeditionMode::LegacyCombat
        || Checkpoint.RunId != Launch.RunId || Checkpoint.MissionId != Launch.MissionId
        || Checkpoint.RunType != GetRunType(Launch)
        || Checkpoint.DestinationMap != Launch.ExpeditionMap.ToSoftObjectPath()
        || (!Checkpoint.Launch.MissionDefinition.IsNull() && Checkpoint.Launch.MissionDefinition != Launch.MissionDefinition)
        || (!Checkpoint.Launch.WeaponTable.IsNull() && Checkpoint.Launch.WeaponTable != FSoftObjectPath(Launch.WeaponTable.Get()))
        || (Checkpoint.RecordVersion >= 4 && Checkpoint.Launch.RewardWeaponId != Spec.RewardWeaponId)
        || Checkpoint.Launch.PersonalRequestId != Launch.PersonalRequestId
        || Checkpoint.TypeSnapshot != Launch.TypeSnapshot
        || Checkpoint.Launch.MaximumHealthMultiplier != Launch.PermanentBuild.MaximumHealthMultiplier
        || Checkpoint.Experience.StartingExperience != Launch.PermanentBuild.StartingExperience
        || Checkpoint.Experience.Rules != Launch.PermanentBuild.ExperienceRules)
    {
        return false;
    }
    if (Spec.Mode == EGirlSaviorExpeditionMode::Hunt)
    {
        return Checkpoint.Objective.ObjectiveId == Spec.Hunt.TargetInstanceId && Checkpoint.Objective.TargetCount == 1;
    }
    if (Spec.Mode == EGirlSaviorExpeditionMode::ResourceGathering)
    {
        return Checkpoint.Objective.Kind == EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches
            && Checkpoint.Objective.ObjectiveId == Spec.ResourceGathering.ObjectiveId
            && Checkpoint.Objective.TargetCount == 2
            && Checkpoint.ResourceGatheringEarlyTargetCacheId == Spec.ResourceGathering.EarlyTargetCacheId
            && Checkpoint.ResourceGatheringSharedTargetCacheId == Spec.ResourceGathering.SharedTargetCacheId
            && (!Checkpoint.Objective.bCompleted
                || Checkpoint.ResourceGatheringObjectiveAwards == Spec.ResourceGathering.ObjectiveAwards);
    }
    if (Spec.Mode == EGirlSaviorExpeditionMode::Reconnaissance)
    {
        return Checkpoint.Reconnaissance == Spec.Reconnaissance
            && Checkpoint.Objective.Kind == EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks
            && Checkpoint.Objective.ObjectiveId == Spec.Reconnaissance.ObjectiveId;
    }
    if (Spec.Mode == EGirlSaviorExpeditionMode::HeroineRescue)
    {
        return Checkpoint.Objective.ObjectiveId == Spec.RescuedHeroineId
            && (!Checkpoint.Objective.bCompleted || Checkpoint.RescueObjectiveAwards == Spec.RescueObjectiveAwards);
    }
    if (Spec.Mode == EGirlSaviorExpeditionMode::WeaponSearch && !Launch.bReplayForResources)
    {
        return Checkpoint.Objective.ObjectiveId == FName(TEXT("FindWeapon"))
            && !Checkpoint.Loot.Bag.IndividualFinds.ContainsByPredicate([&Spec](const auto& Find)
                { return Find.DefinitionId != Spec.RewardWeaponId; });
    }
    return Checkpoint.Objective.ObjectiveId == FName(TEXT("ClearRequiredEnemies"));
}

bool MatchesCheckpointSupport(const FGirlSaviorExpeditionLaunch& Launch, const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    int32 MatchingSlots = 0;
    for (int32 Index = 0; Index < Checkpoint.SupportSlots.Num(); ++Index)
    {
        const auto& Saved = Checkpoint.SupportSlots[Index];
        if (Saved.HeroineId.IsNone())
        {
            continue;
        }
        const auto* Frozen = Launch.SupportSlots.FindByPredicate([Index](const auto& Slot) { return Slot.SlotIndex == Index; });
        if (!Frozen || Frozen->HeroineId != Saved.HeroineId || Frozen->ActiveAbilityId != Saved.ActiveAbilityId
            || Frozen->PassiveAbilityId != Saved.PassiveAbilityId || Frozen->ActiveRank != Saved.ActiveRank
            || Frozen->PassiveRank != Saved.PassiveRank)
        {
            return false;
        }
        ++MatchingSlots;
    }
    return MatchingSlots == Launch.SupportSlots.Num();
}

bool TryAddSupportSlot(FGirlSaviorExpeditionLaunch& Launch, const UGirlSaviorHeroineDefinition& Heroine,
    int32 Index, const TSet<FName>& RescuedHeroineIds, FText& OutError)
{
    if (!RescuedHeroineIds.Contains(Heroine.HeroineId) || !IsValid(Heroine.ActiveAbility) || !IsValid(Heroine.PassiveAbility))
    {
        OutError = LOCTEXT("HeroineUnavailable", "Выбранная героиня больше недоступна.");
        return false;
    }
    auto& Slot = Launch.SupportSlots.AddDefaulted_GetRef();
    Slot.SlotIndex = Index;
    Slot.Heroine = &Heroine;
    Slot.HeroineId = Heroine.HeroineId;
    Slot.ActiveAbility = Heroine.ActiveAbility.Get();
    Slot.PassiveAbility = Heroine.PassiveAbility.Get();
    Slot.ActiveAbilityId = Slot.ActiveAbility->AbilityId;
    Slot.PassiveAbilityId = Slot.PassiveAbility->AbilityId;
    Launch.Abilities.Add(Slot.PassiveAbility);
    Launch.AbilityIds.SetNum(Index + 1);
    Launch.AbilityIds[Index] = Slot.PassiveAbilityId;
    (Index == 0 ? Launch.SupportLoadout.Slot1HeroineId : Launch.SupportLoadout.Slot2HeroineId) = Slot.HeroineId;
    return true;
}

bool TryResolveCheckpointWeapons(const UGirlSaviorWeaponProfileSubsystem& Profile, const UDataTable& Table,
    const FGirlSaviorExpeditionCheckpointHero& Hero, FGirlSaviorExpeditionLaunch& Launch, FText& OutError)
{
    if (Hero.WeaponSlots.Num() != FGirlSaviorWeaponLoadout::SlotCount)
    {
        OutError = LOCTEXT("CheckpointWeaponsUnavailable", "Набор оружия из контрольной точки недоступен.");
        return false;
    }
    Launch.WeaponLoadout = {Hero.WeaponSlots[0].WeaponId, Hero.WeaponSlots[1].WeaponId, Hero.WeaponSlots[2].WeaponId};
    if (!Profile.ValidateLoadout(Table, Launch.WeaponLoadout, Launch.WeaponSlots, OutError))
    {
        return false;
    }
    for (int32 Index = 0; Index < Launch.WeaponSlots.Num(); ++Index)
    {
        const auto& Saved = Hero.WeaponSlots[Index];
        if (Saved.WeaponId.IsNone())
        {
            continue;
        }
        auto& Row = Launch.WeaponSlots[Index].Row;
        if (Saved.FirearmClass != FSoftObjectPath(Row.FirearmClass.Get())
            || Saved.ProjectileClass != FSoftObjectPath(Row.ProjectileClass.Get()))
        {
            OutError = LOCTEXT("CheckpointWeaponClassUnavailable", "Класс оружия из контрольной точки изменился.");
            return false;
        }
        Saved.ApplySavedTuningTo(Row);
    }
    return Launch.ValidateWeapons(OutError);
}

bool TryResolvePermanentBuild(const FGirlSaviorCampaignProgression& Progression, const UGirlSaviorProgressionRules* Rules,
    TArray<FGirlSaviorResolvedWeaponSlot>& WeaponSlots, FGirlSaviorResolvedPermanentBuild& OutBuild, FText& OutError)
{
    OutBuild.StartingExperience = Progression.BankedExperience;
    if (IsValid(Rules))
    {
        OutBuild.ExperienceRules = Rules->ExperienceRules;
    }

    const FName Pistol = GirlSavior::Weapons::GetStarterWeaponId();
    const bool bHasHealthRank = Progression.GetUpgradeRank(EGirlSaviorProgressionUpgrade::MaximumHealth, NAME_None) > 0;
    const bool bHasPistolRank = Progression.GetUpgradeRank(EGirlSaviorProgressionUpgrade::WeaponDamage, Pistol) > 0;
    if (!bHasHealthRank && !bHasPistolRank)
    {
        return true;
    }
    if (!IsValid(Rules))
    {
        OutError = LOCTEXT("UpgradeRulesUnavailable", "Не удалось загрузить правила купленных улучшений.");
        return false;
    }
    if (!Rules->ValidatePurchaseCatalog(OutError))
    {
        return false;
    }

    if (bHasHealthRank)
    {
        OutBuild.MaximumHealthMultiplier = Rules->FindPurchaseOffer(
            EGirlSaviorProgressionUpgrade::MaximumHealth, NAME_None)->EffectMultiplier;
    }
    if (bHasPistolRank)
    {
        if (auto* PistolSlot = WeaponSlots.FindByPredicate([Pistol](const auto& Slot) { return Slot.WeaponId == Pistol; }))
        {
            PistolSlot->Row.DamagePerProjectile *= Rules->FindPurchaseOffer(
                EGirlSaviorProgressionUpgrade::WeaponDamage, Pistol)->EffectMultiplier;
            return PistolSlot->Row.Validate(OutError);
        }
    }
    return true;
}
}

// Check that both referenced definitions still match the immutable selection and can coexist.
bool FGirlSaviorExpeditionLaunch::ValidateAbilities(FText& OutError) const
{
    OutError = LOCTEXT("InvalidPayload", "Данные выбранных героинь недоступны.");
    if (!RunId.IsValid() || MissionId.IsNone() || SupportSlots.Num() > FGirlSaviorSupportLoadout::SlotCount
        || (SupportLoadout.Slot1HeroineId == SupportLoadout.Slot2HeroineId && !SupportLoadout.Slot1HeroineId.IsNone()))
    {
        return false;
    }

    TArray<const UGirlSaviorSupportAbilityDefinition*, TInlineAllocator<4>> SelectedAbilities;
    int32 EntryIndex = 0;
    for (int32 SlotIndex = 0; SlotIndex < FGirlSaviorSupportLoadout::SlotCount; ++SlotIndex)
    {
        const FName HeroineId = SupportLoadout.GetHeroineId(SlotIndex);
        if (HeroineId.IsNone())
        {
            continue;
        }
        if (!SupportSlots.IsValidIndex(EntryIndex))
        {
            return false;
        }
        const FGirlSaviorResolvedSupportSlot& Slot = SupportSlots[EntryIndex++];
        if (Slot.SlotIndex != SlotIndex || Slot.HeroineId != HeroineId || !IsValid(Slot.Heroine)
            || Slot.Heroine->HeroineId != HeroineId || !Slot.Heroine->Validate(OutError) || !IsValid(Slot.ActiveAbility) || !IsValid(Slot.PassiveAbility)
            || Slot.ActiveAbility.Get() != Slot.Heroine->ActiveAbility.Get()
            || Slot.PassiveAbility.Get() != Slot.Heroine->PassiveAbility.Get()
            || Slot.ActiveAbilityId != Slot.ActiveAbility->AbilityId || Slot.PassiveAbilityId != Slot.PassiveAbility->AbilityId
            || Slot.ActiveRank < 0 || Slot.ActiveRank > 3 || Slot.PassiveRank < 0 || Slot.PassiveRank > 3
            || (HeroineId != GirlSavior::Story::LioraHeroineId && (Slot.ActiveRank != 0 || Slot.PassiveRank != 0)))
        {
            return false;
        }
        SelectedAbilities.Add(Slot.ActiveAbility.Get());
        SelectedAbilities.Add(Slot.PassiveAbility.Get());
    }
    if (EntryIndex != SupportSlots.Num())
    {
        return false;
    }
    OutError = FText::GetEmpty();
    for (int32 First = 0; First < SelectedAbilities.Num(); ++First)
    {
        for (int32 Second = First + 1; Second < SelectedAbilities.Num(); ++Second)
        {
            if (!UGirlSaviorSupportAbilityDefinition::ValidatePair(*SelectedAbilities[First], *SelectedAbilities[Second], OutError))
            {
                return false;
            }
        }
    }
    return true;
}

// The destination consumes copies. It can validate them without consulting mutable Camp state.
bool FGirlSaviorExpeditionLaunch::ValidateWeapons(FText& OutError) const
{
    const FName Ids[] = {WeaponLoadout.Slot1, WeaponLoadout.Slot2, WeaponLoadout.Slot3};
    if (WeaponSlots.Num() != UE_ARRAY_COUNT(Ids))
    {
        OutError = LOCTEXT("MissingWeaponSlots", "Данные слотов оружия недоступны.");
        return false;
    }

    TSet<FName> Used;
    for (int32 Index = 0; Index < WeaponSlots.Num(); ++Index)
    {
        const auto& Slot = WeaponSlots[Index];
        if (Slot.WeaponId != Ids[Index] || (!Slot.WeaponId.IsNone() && Used.Contains(Slot.WeaponId)))
        {
            OutError = LOCTEXT("MismatchedWeapons", "Данные выбранного оружия изменились.");
            return false;
        }
        if (!Slot.WeaponId.IsNone())
        {
            if (!Slot.Row.Validate(OutError))
            {
                return false;
            }
            Used.Add(Slot.WeaponId);
        }
    }
    if (Used.IsEmpty())
    {
        OutError = LOCTEXT("EmptyWeapons", "Выберите хотя бы одно оружие.");
        return false;
    }
    return true;
}

bool FGirlSaviorExpeditionLaunch::ValidateMission(FText& OutError) const
{
    const bool bValidMode = MissionSpec.Mode == EGirlSaviorExpeditionMode::LegacyCombat
        || MissionSpec.Mode == EGirlSaviorExpeditionMode::WeaponSearch
        || MissionSpec.Mode == EGirlSaviorExpeditionMode::CombatClear
        || MissionSpec.Mode == EGirlSaviorExpeditionMode::HeroineRescue
        || MissionSpec.Mode == EGirlSaviorExpeditionMode::Hunt
        || MissionSpec.Mode == EGirlSaviorExpeditionMode::ResourceGathering
        || MissionSpec.Mode == EGirlSaviorExpeditionMode::Reconnaissance;
    if (!bValidMode || MissionId.IsNone() || MissionSpec.MissionId != MissionId
        || ExpeditionMap.IsNull() || ExpeditionMap != MissionSpec.DestinationMap || CampMap.IsNull()
        || CampMap.ToSoftObjectPath().GetLongPackageFName() == ExpeditionMap.ToSoftObjectPath().GetLongPackageFName()
        || !IsValid(WeaponTable)
        || (!PersonalRequestId.IsNone()
            && (PersonalRequestId != GirlSavior::ExpeditionRequests::LioraCopperRingId
                || MissionId != GirlSavior::ExpeditionRequests::GatheringMissionId
                || MissionSpec.Mode != EGirlSaviorExpeditionMode::ResourceGathering))
        || ((MissionSpec.Mode == EGirlSaviorExpeditionMode::HeroineRescue) != !MissionSpec.RescuedHeroineId.IsNone())
        || (bReplayForResources && !MissionSpec.CanReplayForResources())
        || (MissionSpec.Mode == EGirlSaviorExpeditionMode::WeaponSearch && MissionSpec.RewardWeaponId.IsNone()))
    {
        OutError = LOCTEXT("InvalidMissionSnapshot", "Данные выбранной вылазки недоступны.");
        return false;
    }
    if (AssemblyRecord.IsValid() && (!IsValid(AssemblyCatalog)
        || !GirlSavior::ExpeditionAssembly::IsSupportedGeneratedCatalogPath(MissionSpec, AssemblyRecord->Catalog)
        || AssemblyRecord->Catalog != FSoftObjectPath(AssemblyCatalog)
        || AssemblyRecord->RunId != RunId || AssemblyRecord->Destination != ExpeditionMap.ToSoftObjectPath()
        || AssemblyRecord->Layout.Request.MissionId != MissionId
        || AssemblyRecord->Layout.Request.ObjectiveId != GirlSavior::ExpeditionAssembly::GetGeneratedExpeditionObjectiveId(MissionSpec)
        || (!AssemblyRecord->bAuthoredFallback && ExpeditionMap != AssemblyCatalog->DestinationMap)))
    {
        OutError = LOCTEXT("InvalidAssemblySnapshot", "Данные сборки выбранной вылазки недоступны.");
        return false;
    }
    return (MissionSpec.RouteTopology == EGirlSaviorExpeditionRouteTopology::Linear
            || GirlSavior::ExpeditionValidation::ValidateRoomRules(MissionSpec.Mode, MissionSpec.RouteTopology,
                MissionSpec.Rooms, OutError))
        && MissionSpec.ValidateRescueObjectiveAwards(OutError)
        && MissionSpec.ValidateHunt(OutError)
        && MissionSpec.ValidateResourceGathering(OutError)
        && MissionSpec.ValidateReconnaissance(OutError)
        && (MissionSpec.Mode == EGirlSaviorExpeditionMode::ResourceGathering
            || !MissionSpec.CombatLootProfile || MissionSpec.CombatLootProfile->ValidateProfile(OutError));
}

bool FGirlSaviorExpeditionLaunch::IsGeneratedLayout() const
{
    return AssemblyRecord.IsValid() && !AssemblyRecord->bAuthoredFallback;
}

#if WITH_EDITOR
void UGirlSaviorExpeditionSessionSubsystem::SetGeneratedLaunchForTest(int32 Seed, EGirlSaviorGeneratedLaunchFault Fault)
{
    GeneratedSeedForTest = Seed;
    GeneratedFaultForTest = Fault;
}

void UGirlSaviorExpeditionSessionSubsystem::SetWeaponProfileForTest(UGirlSaviorWeaponProfileSubsystem* Profile)
{
    check(!Profile || Profile->GetOuter() == GetGameInstance());
    WeaponProfileForTest = Profile;
}

void UGirlSaviorExpeditionSessionSubsystem::InjectSurvivingOriginTravelFailureForTest(UWorld& World)
{
    // Calling the global engine delegate would also schedule an actual disconnect.
    HandleTravelFailure(&World, ETravelFailure::LoadMapFailure, TEXT("Injected surviving origin"));
}
#endif

// The delegates are global. The handlers match both our game instance and the pending origin.
void UGirlSaviorExpeditionSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (GEngine)
    {
        GEngine->OnTravelFailure().AddUObject(this, &ThisClass::HandleTravelFailure);
    }
    FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::HandlePostLoadMap);
}

// Leaving the game instance also discards the remembered selection.
void UGirlSaviorExpeditionSessionSubsystem::Deinitialize()
{
    if (GEngine)
    {
        GEngine->OnTravelFailure().RemoveAll(this);
    }
    FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
    ClearRun();
    FixedTestResultCampaign = nullptr;
    FixedTestResultWorld.Reset();
    LastConfirmedAbilityIds.Reset();
#if WITH_EDITOR
    NextDispatchForTest = {};
    WeaponProfileForTest.Reset();
#endif
    Super::Deinitialize();
}

// Camp travel is defined for the local single-player world, including single-player PIE.
bool UGirlSaviorExpeditionSessionSubsystem::OwnsWorld(const UWorld& World) const
{
    return World.IsGameWorld() && World.GetGameInstance() == GetGameInstance() && World.GetNetMode() == NM_Standalone;
}

UGirlSaviorWeaponProfileSubsystem* UGirlSaviorExpeditionSessionSubsystem::GetWeaponProfile() const
{
#if WITH_EDITOR
    if (auto* TestProfile = WeaponProfileForTest.Get())
    {
        return TestProfile;
    }
#endif
    return GetGameInstance()->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
}

UGirlSaviorCampaignSaveSubsystem* UGirlSaviorExpeditionSessionSubsystem::GetRunCampaignSave() const
{
    if (GirlSavior::FixedTestExpedition::IsMission(Launch.MissionId))
    {
        return FixedTestCampaign.Get();
    }
    const auto* Profile = GetWeaponProfile();
    return Profile ? Profile->GetCampaignSave() : nullptr;
}

// Confirm and retain the entire draft before queuing the one effective travel request.
bool UGirlSaviorExpeditionSessionSubsystem::RequestLaunch(UWorld& World, const UGirlSaviorCampDefinition& Camp,
    TFunctionRef<bool(FGirlSaviorExpeditionSelection&, FText&)> ResolveSelection, FText& OutError,
    TOptional<FGuid> ExpectedCampaignId)
{
    using namespace GirlSavior::ExpeditionTravel;

    const auto& CampMap = Camp.CampMap;
    const auto* WeaponTable = Camp.WeaponTable.Get();
    if (Phase != EPhase::Idle || !OwnsWorld(World) || !MatchesMap(World, CampMap) || GetFixedTestResultCampaign(World))
    {
        OutError = LOCTEXT("LaunchUnavailable", "Сейчас нельзя отправиться на вылазку.");
        return false;
    }

    auto* Profile = GetWeaponProfile();
    if (!Profile || !IsValid(WeaponTable))
    {
        OutError = LOCTEXT("WeaponsUnavailable", "Набор оружия недоступен.");
        return false;
    }
    if (!Profile->EnsureLoaded(*WeaponTable, OutError))
    {
        return false;
    }
    if (Profile->HasUncertainWrite())
    {
        OutError = LOCTEXT("LoadoutWritePending", "Сначала проверьте сохранение набора оружия.");
        return false;
    }
    const UGirlSaviorCampaignSaveSubsystem* Campaign = Profile->GetCampaignSave();
    const auto* VerifiedCampaign = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
    FGuid CampaignId = Profile->GetCampaignId();
    if (Campaign && Campaign->GetPendingExpeditionResult())
    {
        OutError = LOCTEXT("ExpeditionResultPending", "Сначала закройте итоги предыдущей вылазки.");
        return false;
    }
    if (VerifiedCampaign && VerifiedCampaign->GetActiveExpeditionCheckpoint())
    {
        OutError = LOCTEXT("ExpeditionCheckpointPending", "Сначала продолжите сохранённую вылазку.");
        return false;
    }
    if (ExpectedCampaignId.IsSet() && ExpectedCampaignId.GetValue() != CampaignId)
    {
        OutError = LOCTEXT("TableCampaignChanged", "Кампания изменилась. Откройте Стол экспедиций снова.");
        return false;
    }

    FGirlSaviorExpeditionSelection Selection;
    FText ValidationError;
    if (!ResolveSelection(Selection, ValidationError))
    {
        UE_LOG(LogGirlSaviorExpeditionSession, Warning, TEXT("Launch validation failed in %s: %s"),
            *MapPackage(World), *ValidationError.ToString());
        OutError = LOCTEXT("ValidateDraft", "Проверьте карты вылазки и выбранные умения.");
        return false;
    }
    VerifiedCampaign = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
    if (!VerifiedCampaign || !CampaignId.IsValid() || Campaign != Profile->GetCampaignSave()
        || CampaignId != Campaign->GetCampaignId() || Campaign->HasUncertainWrite()
        || VerifiedCampaign->PendingExpeditionResultRunId.IsValid() || VerifiedCampaign->GetActiveExpeditionCheckpoint())
    {
        OutError = LOCTEXT("LaunchCampaignUnavailable", "Не удалось подтвердить данные этой кампании для вылазки.");
        return false;
    }
    FGirlSaviorExpeditionSpec SelectedExpedition;
    if (!Camp.ResolveExpedition(Selection.Mission.MissionId, SelectedExpedition, OutError))
    {
        return false;
    }
    FSoftObjectPath MissionDefinition;
    if (IsValid(Camp.ExpeditionCatalog))
    {
        const auto* Definition = Camp.ExpeditionCatalog->FindUniqueExpedition(SelectedExpedition.MissionId, OutError);
        if (!Definition)
        {
            return false;
        }
        MissionDefinition = FSoftObjectPath(Definition);
    }
    if ((!Selection.MissionDefinition.IsNull() && Selection.MissionDefinition != MissionDefinition)
        || Selection.Mission.Mode != SelectedExpedition.Mode || Selection.Mission.RegionId != SelectedExpedition.RegionId
        || Selection.Mission.DestinationMap != SelectedExpedition.DestinationMap
        || Selection.Mission.Reconnaissance != SelectedExpedition.Reconnaissance
        || Selection.Mission.RescueChargeDurationSeconds != SelectedExpedition.RescueChargeDurationSeconds)
    {
        OutError = LOCTEXT("SelectionChanged", "Карточка вылазки изменилась. Выберите её снова.");
        return false;
    }
    const bool bFixedTestExpedition = GirlSavior::FixedTestExpedition::IsMission(SelectedExpedition.MissionId);
    TStrongObjectPtr<UGirlSaviorCampaignSaveSubsystem> TestCampaign;
#if !UE_BUILD_SHIPPING
    if (bFixedTestExpedition)
    {
        TestCampaign.Reset(NewObject<UGirlSaviorCampaignSaveSubsystem>(GetGameInstance()));
        if (!TestCampaign->InitializeFixedTestCampaign(*WeaponTable, OutError))
        {
            return false;
        }
        Campaign = TestCampaign.Get();
        VerifiedCampaign = Campaign->GetCommittedCampaignState();
        CampaignId = Campaign->GetCampaignId();
    }
#endif
    if (!GirlSavior::ExpeditionAccess::ValidateExpeditionCampaignAccess(SelectedExpedition, *VerifiedCampaign, OutError))
    {
        return false;
    }
    FGirlSaviorExpeditionTypeSnapshot TypeSnapshot;
    if (IsValid(Camp.ExpeditionCatalog)
        && !Camp.ExpeditionCatalog->TryResolveDepartureType(SelectedExpedition.Mode, TypeSnapshot, OutError))
    {
        return false;
    }
    const auto* Rules = Selection.ProgressionRules;
    if (SelectedExpedition.Mode != EGirlSaviorExpeditionMode::LegacyCombat
        && (!IsValid(Rules) || !Rules->ExperienceRules.IsValid()))
    {
        OutError = LOCTEXT("ExperienceUnavailable", "Не удалось загрузить опыт героя или правила его начисления.");
        return false;
    }
    if (!bFixedTestExpedition && SelectedExpedition.Mode == EGirlSaviorExpeditionMode::Hunt
        && !Campaign->HasCommittedHeroineRescue(CampaignId, SelectedExpedition.Hunt.RequiredRescuedHeroineId))
    {
        OutError = LOCTEXT("HuntRequiresRescue", "Для Охоты нужно подтверждённое спасение героини.");
        return false;
    }
    const bool bRewardOwned = SelectedExpedition.Mode == EGirlSaviorExpeditionMode::WeaponSearch
        && VerifiedCampaign->UnlockedWeaponIds.Contains(SelectedExpedition.RewardWeaponId);
    if (bRewardOwned && !SelectedExpedition.CanReplayForResources())
    {
        OutError = LOCTEXT("RewardAlreadyOwned", "Это оружие уже вынесено.");
        return false;
    }
    if (!CanOpenMap(SelectedExpedition.DestinationMap))
    {
        OutError = LOCTEXT("RouteUnavailable", "Карта боевого маршрута недоступна.");
        return false;
    }

    const auto WeaponLoadout = VerifiedCampaign->ConfirmedLoadout;
    TArray<FGirlSaviorResolvedWeaponSlot> WeaponSlots;
    FGirlSaviorResolvedPermanentBuild PermanentBuild;
    if (!Profile->ValidateLoadout(*WeaponTable, WeaponLoadout, WeaponSlots, OutError)
        || !TryResolvePermanentBuild(VerifiedCampaign->Progression, Rules, WeaponSlots, PermanentBuild, OutError))
    {
        return false;
    }

    Launch.RunId = FGuid::NewGuid();
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (SelectedExpedition.Mode == EGirlSaviorExpeditionMode::Hunt && NextHuntRunIdForTest.IsValid())
    {
        Launch.RunId = NextHuntRunIdForTest;
        NextHuntRunIdForTest.Invalidate();
    }
#endif
    LaunchCampaignId = CampaignId;
    ExpeditionGeneration = Campaign->GetGeneration();
    if (!bFixedTestExpedition && !Selection.PersonalRequestId.IsNone()
        && (Selection.PersonalRequestId != GirlSavior::ExpeditionRequests::LioraCopperRingId
            || SelectedExpedition.MissionId != GirlSavior::ExpeditionRequests::GatheringMissionId
            || SelectedExpedition.Mode != EGirlSaviorExpeditionMode::ResourceGathering
            || !GirlSavior::Story::CanSearchForLioraCopperRing(*VerifiedCampaign)))
    {
        OutError = LOCTEXT("PersonalRequestUnavailable", "Выбранная просьба больше недоступна.");
        Launch = {};
        return false;
    }
    Launch.PersonalRequestId = bFixedTestExpedition ? NAME_None : Selection.PersonalRequestId;
    Launch.MissionId = SelectedExpedition.MissionId;
    Launch.MissionDefinition = MoveTemp(MissionDefinition);
    Launch.PermanentBuild = MoveTemp(PermanentBuild);
    Launch.TypeSnapshot = MoveTemp(TypeSnapshot);
    Launch.bReplayForResources = bRewardOwned;
    TSet<FName> RescuedHeroineIds;
    if (!Campaign || !Campaign->GetRescuedHeroineIds(LaunchCampaignId, RescuedHeroineIds))
    {
        OutError = LOCTEXT("SupportUnavailable", "Состав поддержки недоступен.");
        Launch = {};
        return false;
    }
    if (SelectedExpedition.Mode == EGirlSaviorExpeditionMode::HeroineRescue
        && RescuedHeroineIds.Contains(SelectedExpedition.RescuedHeroineId))
    {
        OutError = LOCTEXT("RescueAlreadyCompleted", "Эта героиня уже спасена.");
        Launch = {};
        return false;
    }
    for (int32 Index = 0; !bFixedTestExpedition && Index < UE_ARRAY_COUNT(Selection.SupportHeroines); ++Index)
    {
        const auto* Heroine = Selection.SupportHeroines[Index];
        if (!Heroine)
        {
            continue;
        }
        if (!TryAddSupportSlot(Launch, *Heroine, Index, RescuedHeroineIds, OutError))
        {
            Launch = {};
            return false;
        }
    }
    for (auto& Slot : Launch.SupportSlots)
    {
        if (Slot.HeroineId == GirlSavior::Story::LioraHeroineId)
        {
            Slot.ActiveRank = VerifiedCampaign->Progression.LioraChainLightningRank;
            Slot.PassiveRank = VerifiedCampaign->Progression.LioraStaticTraceRank;
        }
    }
    if (!Launch.ValidateAbilities(OutError))
    {
        Launch = {};
        return false;
    }
    Launch.WeaponLoadout = WeaponLoadout;
    Launch.WeaponSlots = MoveTemp(WeaponSlots);
    Launch.WeaponTable = WeaponTable;
    Launch.CampMap = CampMap;
    Launch.ExpeditionMap = SelectedExpedition.DestinationMap;
    Launch.MissionSpec = MoveTemp(SelectedExpedition);
    if (!Launch.MissionSpec.ValidateLaunchPolicy(OutError))
    {
        ClearRun();
        return false;
    }
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (Launch.MissionId == TEXT("Rescue.Liora") && Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::HeroineRescue)
    {
        const bool bGeneratePuzzles = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorGeneratedRescuePuzzles"));
        const bool bHighPuzzleBudget = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorGeneratedRescuePuzzleProgressIII"));
        FString SmallRoomComparison;
        const bool bCompareSmallRooms = FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorSmallRoomComparison="), SmallRoomComparison);
        bool bGenerate = bGeneratePuzzles || bCompareSmallRooms || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorGeneratedRescue"));
        TArray<FString> CommandLineTokens;
        TArray<FString> CommandLineSwitches;
        FCommandLine::Parse(FCommandLine::Get(), CommandLineTokens, CommandLineSwitches);
        constexpr FStringView FixedPuzzleSwitchName(TEXT("GirlSaviorFixedRescuePuzzle"));
        int32 FixedPuzzleSwitchCount = 0;
        FString FixedPuzzleOption;
        for (const FString& Switch : CommandLineSwitches)
        {
            const FStringView SwitchText(Switch);
            if (SwitchText.StartsWith(FixedPuzzleSwitchName, ESearchCase::IgnoreCase)
                && (SwitchText.Len() == FixedPuzzleSwitchName.Len() || SwitchText[FixedPuzzleSwitchName.Len()] == TEXT('=')))
            {
                ++FixedPuzzleSwitchCount;
                FixedPuzzleOption = Switch.Mid(FixedPuzzleSwitchName.Len() + 1);
                FixedPuzzleOption.TrimQuotesInline();
            }
        }
        TOptional<int32> TestSeed;
        auto Fault = EGirlSaviorGeneratedLaunchFault::None;
#if WITH_EDITOR
        if (GeneratedSeedForTest.IsSet())
        {
            bGenerate = true;
            TestSeed = GeneratedSeedForTest;
            GeneratedSeedForTest.Reset();
            Fault = GeneratedFaultForTest;
            GeneratedFaultForTest = EGirlSaviorGeneratedLaunchFault::None;
        }
#endif
        if (FixedPuzzleSwitchCount > 0)
        {
            const int32 SideTier = FixedPuzzleOption == TEXT("SideI") ? 1 : FixedPuzzleOption == TEXT("SideIII") ? 3 : 0;
            const bool bGateFixture = FixedPuzzleOption == TEXT("GateI");
            const auto* Fixture = FixedPuzzleSwitchCount == 1 && !bGenerate
                && (bGateFixture || SideTier > 0) && Campaign->UsesIsolatedCampaignStorage()
                ? LoadObject<UGirlSaviorExpeditionDefinition>(nullptr, bGateFixture
                    ? TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_Expedition_RescueLioraPuzzleGate.DA_Expedition_RescueLioraPuzzleGate")
                    : TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_Expedition_RescueLioraPuzzleSide.DA_Expedition_RescueLioraPuzzleSide"))
                : nullptr;
            FGirlSaviorExpeditionProgressInputs Progress;
            const auto& Spec = Launch.MissionSpec;
            if (!Fixture || !Fixture->ValidateDefinition(OutError) || Fixture->MissionId != Spec.MissionId
                || Fixture->Mode != Spec.Mode || Fixture->RouteTopology != Spec.RouteTopology
                || Fixture->RescuedHeroineId != Spec.RescuedHeroineId || Fixture->RescueObjectiveAwards != Spec.RescueObjectiveAwards
                || Fixture->RescueChargeDurationSeconds != Spec.RescueChargeDurationSeconds || Fixture->CombatLootProfile != Spec.CombatLootProfile
                || !IsValid(Fixture->CombatLootProfile) || Fixture->CombatLootProfile->OrdinaryMaterialId != TEXT("EchoThread")
                || !CanOpenMap(Fixture->DestinationMap)
                || !GirlSavior::ExpeditionSelection::TryCaptureExpeditionProgress(
                    *VerifiedCampaign, Launch.PermanentBuild.ExperienceRules, Progress))
            {
                ClearRun();
                OutError = LOCTEXT("InvalidFixedPuzzleFixture", "Для тестовой загадки выберите её карту и отдельное сохранение.");
                return false;
            }
            if (SideTier == 3)
            {
                // This fixture exercises tier III from a fresh isolated campaign without granting progress.
                Progress.HeroLevel = FMath::Max(Progress.HeroLevel, 7);
            }
            const auto Budget = Launch.TypeSnapshot.IsSet()
                ? GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Launch.TypeSnapshot, Progress)
                : GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(EGirlSaviorExpeditionSelectionProfile::Rescue, Progress);
            if (SideTier > 0)
            {
                const auto* Plates = LoadObject<UGirlSaviorMusicalPlatesDefinition>(nullptr, SideTier == 1
                    ? TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_Puzzle_MusicalPlates_I.DA_Puzzle_MusicalPlates_I")
                    : TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_Puzzle_MusicalPlates_III.DA_Puzzle_MusicalPlates_III"));
                if (!Plates || Plates->Tier != SideTier || !Plates->IsValidDefinition(OutError)
                    || GirlSavior::ExpeditionSelection::ResolveExpeditionContentTier(Budget, false) < SideTier)
                {
                    ClearRun();
                    OutError = LOCTEXT("InvalidFixedPlates", "Не удалось подготовить выбранную раскладку Музыкальных плит.");
                    return false;
                }
                Launch.MissionSpec.FixedPlatesDefinition = Plates;
            }
            const bool bRewardReady = bGateFixture
                ? GirlSavior::Puzzles::TryResolveGateReward(Budget.DifficultyBudget, *Fixture->CombatLootProfile, Launch.MissionSpec.FixedPuzzleAwards)
                : GirlSavior::Puzzles::TryResolveSidePuzzleReward(Budget.DifficultyBudget, SideTier, *Fixture->CombatLootProfile,
                    Launch.MissionSpec.FixedPuzzleAwards);
            if (!bRewardReady)
            {
                ClearRun();
                OutError = LOCTEXT("InvalidFixedPuzzleAwards", "Не удалось подготовить награду загадки.");
                return false;
            }
            Launch.MissionSpec.FixedPuzzleId = bGateFixture ? TEXT("Rescue.Liora.CapriciousDoor.Vase.I")
                : TEXT("Rescue.Liora.MusicalPlates");
            Launch.ExpeditionMap = Fixture->DestinationMap;
            Launch.MissionSpec.DestinationMap = Fixture->DestinationMap;
            Launch.MissionSpec.Rooms = Fixture->Rooms;
            if (!GirlSavior::ExpeditionAssembly::TryRecordFixedPuzzleWitness(*Fixture, Budget, Launch, OutError))
            {
                ClearRun();
                return false;
            }
        }
        if (bGenerate)
        {
            FString SeedText;
            FString ReplayText;
            FString FaultText;
            const bool bHasSeed = FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorExpeditionSeed="), SeedText);
            const bool bHasReplay = FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorExpeditionReplay="), ReplayText);
            const bool bHasFault = FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorExpeditionFault="), FaultText);
            if ((bHasSeed || bHasReplay || bHasFault || bHighPuzzleBudget || TestSeed.IsSet() || bCompareSmallRooms)
                && !Campaign->UsesIsolatedCampaignStorage())
            {
                ClearRun();
                OutError = LOCTEXT("GenerationRequiresTestProfile", "Для заданной раскладки используйте отдельное тестовое сохранение.");
                return false;
            }
            int32 Seed = TestSeed.IsSet() ? TestSeed.GetValue() : static_cast<int32>(GetTypeHash(FGuid::NewGuid()));
            FGuid ReplayRunId;
            if (bHasFault)
            {
                if (FaultText == TEXT("Fallback")) { Fault = EGirlSaviorGeneratedLaunchFault::UseFallback; }
                if (FaultText == TEXT("Reject")) { Fault = EGirlSaviorGeneratedLaunchFault::RejectPreflight; }
                if (FaultText == TEXT("Readiness")) { Fault = EGirlSaviorGeneratedLaunchFault::FailReadiness; }
                if (FaultText == TEXT("Timeout")) { Fault = EGirlSaviorGeneratedLaunchFault::TimeoutReadiness; }
                if (FaultText == TEXT("Geometry")) { Fault = EGirlSaviorGeneratedLaunchFault::ImpossibleGeometry; }
                if (FaultText == TEXT("GeometryNoFallback")) { Fault = EGirlSaviorGeneratedLaunchFault::ImpossibleGeometryWithoutFallback; }
                if (FaultText == TEXT("MissingPackage")) { Fault = EGirlSaviorGeneratedLaunchFault::MissingShellPackage; }
                if (FaultText == TEXT("MissingGate")) { Fault = EGirlSaviorGeneratedLaunchFault::MissingGateRegistration; }
            }
            FName SmallRoomComparisonShapeId;
            if (bCompareSmallRooms
                && (SmallRoomComparison == TEXT("Baseline") || SmallRoomComparison == TEXT("TwoTransitions")
                    || SmallRoomComparison == TEXT("Full")))
            {
                SmallRoomComparisonShapeId = FName(*(TEXT("SmallRooms34.Comparison.") + SmallRoomComparison));
            }
            if (bCompareSmallRooms && SmallRoomComparison == TEXT("LargeJunctions"))
            {
                SmallRoomComparisonShapeId = TEXT("MediumRooms35.Comparison.EastArcLargeJunctions");
            }
            if ((bHasSeed && !LexTryParseString(Seed, *SeedText))
                || (bHasReplay && (!FGuid::ParseExact(ReplayText, EGuidFormats::Digits, ReplayRunId) || !ReplayRunId.IsValid()))
                || (bHasFault && Fault == EGirlSaviorGeneratedLaunchFault::None) || (bHasReplay && bHasFault)
                || (bHighPuzzleBudget && !bGeneratePuzzles)
                || (bCompareSmallRooms && (SmallRoomComparisonShapeId.IsNone() || !bHasSeed || bHasReplay || bHasFault
                    || bGeneratePuzzles || bHighPuzzleBudget || Fault != EGirlSaviorGeneratedLaunchFault::None)))
            {
                ClearRun();
                OutError = LOCTEXT("InvalidAssemblyFixture", "Проверьте параметры тестового маршрута.");
                return false;
            }
            if (!GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(*VerifiedCampaign, Seed, ReplayRunId, Fault,
                    Launch, OutError, bGeneratePuzzles, bHighPuzzleBudget, SmallRoomComparisonShapeId)
                || !CanOpenMap(Launch.ExpeditionMap))
            {
                ClearRun();
                if (OutError.IsEmpty())
                {
                    OutError = LOCTEXT("GeneratedMapUnavailable", "Карта собранного маршрута недоступна.");
                }
                return false;
            }
        }
    }
#endif
    using ELaunchPolicy = EGirlSaviorExpeditionLaunchPolicy;
    const auto& Policy = Launch.MissionSpec.LaunchPolicy;
    const bool bUseStandardGeneration = Policy.Policy == ELaunchPolicy::Generated
        || (Policy.Policy == ELaunchPolicy::AuthoredTeachingThenGenerated
            && VerifiedCampaign->CompletedExpeditionTeachingMissionIds.Contains(Launch.MissionId));
    if (!Launch.AssemblyRecord.IsValid() && bUseStandardGeneration)
    {
        int32 Seed = static_cast<int32>(GetTypeHash(FGuid::NewGuid()));
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
        if (Campaign->UsesIsolatedCampaignStorage() && Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::Hunt)
        {
            FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorHuntSeed="), Seed);
            int32 WidthMeters = 0;
            if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorHuntComparison="), WidthMeters)
                && (WidthMeters == 18 || WidthMeters == 24)
                && !GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(*VerifiedCampaign, Seed, FGuid(),
                    EGirlSaviorGeneratedLaunchFault::None, Launch, OutError, false, false,
                    WidthMeters == 18 ? FName(TEXT("Hunt18")) : FName(TEXT("Hunt24"))))
            {
                ClearRun();
                return false;
            }
        }
#endif
        if ((!Launch.AssemblyRecord.IsValid() && !GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(
                Policy.AssemblyCatalog, *VerifiedCampaign, Seed, Launch, OutError))
            || !CanOpenMap(Launch.ExpeditionMap))
        {
            ClearRun();
            if (OutError.IsEmpty())
            {
                OutError = LOCTEXT("GeneratedMapUnavailable", "Карта собранного маршрута недоступна.");
            }
            return false;
        }
    }
    if ((bFixedTestExpedition || Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::Hunt
            || Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::ResourceGathering
            || Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::Reconnaissance || Launch.AssemblyRecord.IsValid())
        && !Launch.ValidateMission(OutError))
    {
        ClearRun();
        return false;
    }
    if (!Launch.AssemblyRecord.IsValid() && !bUseStandardGeneration)
    {
        UE_LOG(LogGirlSaviorExpeditionSession, Display, TEXT("Authored departure mission=%s run=%s map=%s teaching=%d"),
            *Launch.MissionId.ToString(), *Launch.RunId.ToString(), *Launch.ExpeditionMap.ToString(),
            Policy.Policy == ELaunchPolicy::AuthoredTeachingThenGenerated);
    }
    FixedTestCampaign = TestCampaign.Get();
    return DispatchLaunch(World, OutError);
}

bool UGirlSaviorExpeditionSessionSubsystem::RequestResume(UWorld& World, const UGirlSaviorCampDefinition& Camp,
    FGuid CampaignId, FGuid RunId, int64 Generation, FText& OutError)
{
    using namespace GirlSavior::ExpeditionTravel;
    if (Phase != EPhase::Idle || !OwnsWorld(World) || World.bIsTearingDown || GetGameInstance()->GetWorld() != &World
        || (!MatchesMap(World, Camp.CampMap) && !GirlSavior::MainMenu::IsMenuWorld(World)) || !IsValid(Camp.WeaponTable))
    {
        OutError = LOCTEXT("ResumeUnavailable", "Сейчас нельзя продолжить вылазку.");
        return false;
    }
    auto* Profile = GetWeaponProfile();
    if (!Profile || !Profile->EnsureLoaded(*Camp.WeaponTable, OutError))
    {
        return false;
    }
    const auto* Campaign = Profile->GetCampaignSave();
    const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
    const auto* Checkpoint = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
    if (!Checkpoint || GirlSavior::FixedTestExpedition::IsMission(Checkpoint->MissionId)
        || !CampaignId.IsValid() || Campaign->GetCampaignId() != CampaignId
        || !RunId.IsValid() || Checkpoint->RunId != RunId || Campaign->GetGeneration() != Generation
        || Campaign->HasUncertainWrite() || State->PendingExpeditionResultRunId.IsValid()
        || State->ResumeDestination != EGirlSaviorResumeDestination::Expedition
        || !Checkpoint->IsStructurallyValid() || !Checkpoint->Combat.bHasRuntimeState
        || Checkpoint->Experience.StartingExperience != State->Progression.BankedExperience)
    {
        OutError = LOCTEXT("ResumeCheckpointChanged", "Сохранённая контрольная точка недоступна или изменилась.");
        return false;
    }

    FGirlSaviorExpeditionLaunch Candidate;
    if (!Camp.ResolveExpedition(Checkpoint->MissionId, Candidate.MissionSpec, OutError)
        || !GirlSavior::ExpeditionAccess::ValidateExpeditionCampaignAccess(Candidate.MissionSpec, *State, OutError))
    {
        return false;
    }
    const auto* Definition = IsValid(Camp.ExpeditionCatalog)
        ? Camp.ExpeditionCatalog->FindUniqueExpedition(Checkpoint->MissionId, OutError) : nullptr;
    if (!Definition)
    {
        return false;
    }
    Candidate.RunId = RunId;
    Candidate.MissionId = Checkpoint->MissionId;
    Candidate.PersonalRequestId = Checkpoint->Launch.PersonalRequestId;
    Candidate.MissionDefinition = FSoftObjectPath(Definition);
    Candidate.CampMap = Camp.CampMap;
    Candidate.ExpeditionMap = Candidate.MissionSpec.DestinationMap;
    Candidate.WeaponTable = Camp.WeaponTable.Get();
    Candidate.bReplayForResources = Checkpoint->RunType == EGirlSaviorExpeditionResultRunType::ResourceReplay;
    Candidate.PermanentBuild.StartingExperience = Checkpoint->Experience.StartingExperience;
    Candidate.PermanentBuild.ExperienceRules = Checkpoint->Experience.Rules;
    Candidate.PermanentBuild.MaximumHealthMultiplier = Checkpoint->Launch.MaximumHealthMultiplier;
    const auto RejectContent = [&OutError]
    {
        OutError = LOCTEXT("ResumeContentUnavailable", "Содержимое сохранённой вылазки недоступно или изменилось.");
        return false;
    };
    const auto MissionType = UGirlSaviorExpeditionCatalog::GetExpeditionType(Candidate.MissionSpec.Mode);
    if (Checkpoint->TypeSnapshot.IsSet()
        && (!MissionType.IsSet() || Checkpoint->TypeSnapshot.Tuning.Type != *MissionType))
    {
        return RejectContent();
    }
    Candidate.TypeSnapshot = Checkpoint->TypeSnapshot;
    if ((Candidate.bReplayForResources && (!Candidate.MissionSpec.CanReplayForResources()
            || !State->UnlockedWeaponIds.Contains(Candidate.MissionSpec.RewardWeaponId)))
        || (Candidate.MissionSpec.Mode == EGirlSaviorExpeditionMode::Hunt
            && !Campaign->HasCommittedHeroineRescue(CampaignId, Candidate.MissionSpec.Hunt.RequiredRescuedHeroineId)))
    {
        return RejectContent();
    }
    if (!Checkpoint->Route.Assembly.Catalog.IsNull()
        && !GirlSavior::ExpeditionAssembly::TryPrepareGeneratedCheckpointLaunch(*Checkpoint, Candidate, OutError))
    {
        return false;
    }
    if (!MatchesCheckpointMission(Candidate, *Checkpoint) || !CanOpenMap(Candidate.ExpeditionMap))
    {
        return RejectContent();
    }
    const auto* Receipt = State->RescueObjectiveReceipts.FindByPredicate([RunId](const auto& Entry) { return Entry.RunId == RunId; });
    const bool bCompletedRescue = Candidate.MissionSpec.Mode == EGirlSaviorExpeditionMode::HeroineRescue
        && Checkpoint->Objective.bCompleted;
    if (bCompletedRescue != (Receipt != nullptr)
        || (Receipt && (!Checkpoint->MatchesRescueReceipt(*Receipt)
            || Receipt->Awards != Candidate.MissionSpec.RescueObjectiveAwards
            || !State->RescuedHeroineIds.Contains(Receipt->HeroineId)))
        || (Candidate.MissionSpec.Mode == EGirlSaviorExpeditionMode::HeroineRescue && !bCompletedRescue
            && State->RescuedHeroineIds.Contains(Candidate.MissionSpec.RescuedHeroineId)))
    {
        return RejectContent();
    }
    auto RestoredCheckpoint = MakeShared<FGirlSaviorExpeditionCheckpoint>(*Checkpoint);
    const auto IsUnlocked = [State](FName WeaponId) { return State->UnlockedWeaponIds.Contains(WeaponId); };
    const bool bHasUnownedCheckpointWeapons = Checkpoint->Hero.WeaponSlots.ContainsByPredicate([&IsUnlocked](const auto& Slot)
        { return !Slot.WeaponId.IsNone() && !IsUnlocked(Slot.WeaponId); });
    if (bHasUnownedCheckpointWeapons
        && !RestoredCheckpoint->Hero.TryKeepCheckpointWeapons([&IsUnlocked](int32, FName WeaponId) { return IsUnlocked(WeaponId); }))
    {
        return RejectContent();
    }
    if (!TryResolveCheckpointWeapons(*Profile, *Camp.WeaponTable, RestoredCheckpoint->Hero, Candidate, OutError))
    {
        return false;
    }
    TSet<FName> RescuedHeroineIds;
    if (!Campaign->GetRescuedHeroineIds(CampaignId, RescuedHeroineIds))
    {
        return RejectContent();
    }
    for (int32 Index = 0; Index < Checkpoint->SupportSlots.Num(); ++Index)
    {
        const auto& Saved = Checkpoint->SupportSlots[Index];
        if (Saved.HeroineId.IsNone())
        {
            continue;
        }
        const auto* Heroine = Camp.FindUniqueRosterHeroine(Saved.HeroineId);
        if (!Heroine || !TryAddSupportSlot(Candidate, *Heroine, Index, RescuedHeroineIds, OutError))
        {
            return RejectContent();
        }
        auto& Resolved = Candidate.SupportSlots.Last();
        Resolved.ActiveRank = Saved.ActiveRank;
        Resolved.PassiveRank = Saved.PassiveRank;
        if (Saved.ActiveAbilityId != Resolved.ActiveAbilityId || Saved.PassiveAbilityId != Resolved.PassiveAbilityId)
        {
            return RejectContent();
        }
    }
    if (!Candidate.ValidateAbilities(OutError) || !Candidate.ValidateMission(OutError))
    {
        return false;
    }

    // Older builds captured cheat grants. Recheck the original bank record during travel.
    if (bHasUnownedCheckpointWeapons)
    {
        ResumeSourceCheckpoint = MakeShared<FGirlSaviorExpeditionCheckpoint>(*Checkpoint);
    }
    Candidate.ResumeCheckpoint = MoveTemp(RestoredCheckpoint);
    Launch = MoveTemp(Candidate);
    LaunchCampaignId = CampaignId;
    ExpeditionGeneration = Generation;
    return DispatchLaunch(World, OutError);
}

bool UGirlSaviorExpeditionSessionSubsystem::DispatchLaunch(UWorld& World, FText& OutError)
{
    using namespace GirlSavior::ExpeditionTravel;
    Phase = EPhase::LaunchPending;
    OriginWorld = &World;
    UE_LOG(LogGirlSaviorExpeditionSession, Display, TEXT("Launch requested RunId=%s MissionId=%s AbilityIds=%s Map=%s PersonalRequest=%s"),
        *Launch.RunId.ToString(), *Launch.MissionId.ToString(), *AbilityList(Launch.AbilityIds),
        *Launch.ExpeditionMap.ToSoftObjectPath().GetLongPackageName(), *Launch.PersonalRequestId.ToString());

    const FString Options = FString::Printf(TEXT("%s=%s"), RunOption, *Launch.RunId.ToString(EGuidFormats::DigitsWithHyphens));
    if (!Dispatch(World, Launch.ExpeditionMap, Options))
    {
        UE_LOG(LogGirlSaviorExpeditionSession, Warning, TEXT("Launch dispatch did not leave origin RunId=%s Map=%s"),
            *Launch.RunId.ToString(), *MapPackage(World));
        ClearRun();
        OutError = LOCTEXT("LaunchDispatchFailed", "Не удалось открыть боевой маршрут. Попробуйте ещё раз.");
        return false;
    }
    return true;
}

// Only the expected destination may reserve a pending launch. A second claimant cannot replace it.
EGirlSaviorExpeditionClaim UGirlSaviorExpeditionSessionSubsystem::ClaimLaunch(UWorld& World, const FString& Options,
    FGirlSaviorExpeditionLaunch& OutLaunch, FText& OutError)
{
    using namespace GirlSavior::ExpeditionTravel;

    OutLaunch = {};
    const bool bHasOption = UGameplayStatics::HasOption(Options, RunOption);
    const bool bOwnedWorld = OwnsWorld(World);
    if (bOwnedWorld && ExpeditionWorld.Get() == &World)
    {
        OutError = LOCTEXT("DuplicateClaim", "Эта вылазка уже была открыта.");
        UE_LOG(LogGirlSaviorExpeditionSession, Warning, TEXT("Duplicate launch claim RunId=%s Map=%s"),
            *Launch.RunId.ToString(), *MapPackage(World));
        return EGirlSaviorExpeditionClaim::Duplicate;
    }

    const bool bTrustedDestination = bOwnedWorld && !bTravelFailed && Phase == EPhase::LaunchPending
        && !ExpeditionWorld.IsValid() && OriginWorld.Get() != &World && MatchesMap(World, Launch.ExpeditionMap);
    if (!bHasOption && !bTrustedDestination)
    {
        return EGirlSaviorExpeditionClaim::Standalone;
    }

    FGuid IncomingId;
    const bool bMatchingToken = bHasOption
        && FGuid::ParseExact(UGameplayStatics::ParseOption(Options, RunOption), EGuidFormats::DigitsWithHyphens, IncomingId)
        && IncomingId.IsValid() && IncomingId == Launch.RunId;
    FText ValidationError;
    if (!bTrustedDestination || !bMatchingToken || !Launch.ValidateMission(ValidationError)
        || !ValidateLaunchCampaignAccess(ValidationError) || !Launch.ValidateAbilities(ValidationError)
        || !Launch.ValidateWeapons(ValidationError))
    {
        OutError = LOCTEXT("RejectedClaim", "Не удалось подтвердить данные вылазки.");
        UE_LOG(LogGirlSaviorExpeditionSession, Warning,
            TEXT("Rejected launch claim RunId=%s Map=%s TrustedDestination=%d MatchingToken=%d Details=%s"),
            *Launch.RunId.ToString(), *MapPackage(World), bTrustedDestination, bMatchingToken, *ValidationError.ToString());
        if (bTrustedDestination)
        {
            ExpeditionWorld = &World;
            EnterRecovery(World, Launch.RunId, OutError);
        }
        return EGirlSaviorExpeditionClaim::Rejected;
    }

    ExpeditionWorld = &World;
    OutLaunch = Launch;
    UE_LOG(LogGirlSaviorExpeditionSession, Display, TEXT("Launch claimed RunId=%s MissionId=%s AbilityIds=%s Map=%s"),
        *Launch.RunId.ToString(), *Launch.MissionId.ToString(), *AbilityList(Launch.AbilityIds), *MapPackage(World));
    return EGirlSaviorExpeditionClaim::Claimed;
}

// The pair becomes the remembered selection only after the encounter has attached support.
bool UGirlSaviorExpeditionSessionSubsystem::CommitLaunch(UWorld& World, FGuid RunId, FText& OutError)
{
    int64 VerifiedGeneration = 0;
    if (Phase != EPhase::LaunchPending || ExpeditionWorld.Get() != &World || !OwnsWorld(World)
        || bTravelFailed || !RunId.IsValid() || Launch.RunId != RunId
        || (Launch.IsGeneratedLayout() && (!bGeneratedLayoutReady || !IsGeneratedLayoutPending(World, RunId)))
        || !Launch.ValidateMission(OutError) || !ValidateLaunchCampaignAccess(OutError, &VerifiedGeneration)
        || !Launch.ValidateAbilities(OutError)
        || !Launch.ValidateWeapons(OutError))
    {
        if (OutError.IsEmpty())
        {
            OutError = LOCTEXT("CommitRejected", "Не удалось завершить подготовку вылазки.");
        }
        return false;
    }

    if (!GirlSavior::FixedTestExpedition::IsMission(Launch.MissionId))
    {
        LastConfirmedAbilityIds = Launch.AbilityIds;
        LastSupportCampaignId = LaunchCampaignId;
    }
    ExpeditionGeneration = VerifiedGeneration;
    ResumeSourceCheckpoint.Reset();
    CancelLoadedWorldAcknowledgement();
    Phase = EPhase::InExpedition;
    OriginWorld.Reset();
    UE_LOG(LogGirlSaviorExpeditionSession, Display, TEXT("Launch committed RunId=%s Map=%s"),
        *RunId.ToString(), *GirlSavior::ExpeditionTravel::MapPackage(World));
    if (Launch.AssemblyRecord.IsValid())
    {
        GirlSavior::ExpeditionAssembly::ExportDevelopmentLayoutRecord(*Launch.AssemblyRecord);
    }
    return true;
}

bool UGirlSaviorExpeditionSessionSubsystem::IsGeneratedLayoutPending(const UWorld& World, FGuid RunId) const
{
    return Phase == EPhase::LaunchPending && !bTravelFailed && ExpeditionWorld.Get() == &World
        && OwnsWorld(World) && Launch.IsGeneratedLayout() && RunId.IsValid() && Launch.RunId == RunId
        && (AcknowledgementDeadlineSeconds == 0.0 || FPlatformTime::Seconds() < AcknowledgementDeadlineSeconds);
}

bool UGirlSaviorExpeditionSessionSubsystem::AcknowledgeGeneratedLayout(const UWorld& World, FGuid RunId,
    const AGirlSaviorExpeditionRoute* Route, FText* OutError)
{
    if (!IsGeneratedLayoutPending(World, RunId) || bGeneratedLayoutReady || !Route || Route->GetWorld() != &World
        || !Route->GeneratedRoomLayout)
    {
        return false;
    }
    auto RecordedLayout = MakeShared<FGirlSaviorExpeditionLayoutRecord>(*Launch.AssemblyRecord);
    FString Reason;
    if (!GirlSavior::ExpeditionAssembly::TryCaptureGeneratedLayoutSources(*Route, *Route->GeneratedRoomLayout, *RecordedLayout, Reason)
        || !IsGeneratedLayoutPending(World, RunId))
    {
        UE_LOG(LogGirlSaviorExpeditionSession, Warning, TEXT("Generated source acknowledgement failed run=%s: %s"),
            *RunId.ToString(), *Reason);
        if (OutError)
        {
            *OutError = LOCTEXT("AssemblySourceUnavailable", "Игровые объекты собранной вылазки недоступны.");
        }
        return false;
    }
    Launch.AssemblyRecord = MoveTemp(RecordedLayout);
    bGeneratedLayoutReady = true;
    return true;
}

bool UGirlSaviorExpeditionSessionSubsystem::ShouldHoldGeneratedInput(const UWorld& World) const
{
    return GirlSavior::ExpeditionAssembly::IsGeneratedExpeditionShell(World) && !IsExpeditionActive(World, Launch.RunId);
}

bool UGirlSaviorExpeditionSessionSubsystem::ShouldHoldExpeditionInput(const UWorld& World) const
{
    using namespace GirlSavior::ExpeditionTravel;
    const bool bPendingDestination = Phase == EPhase::LaunchPending && !bTravelFailed && OwnsWorld(World)
        && OriginWorld.Get() != &World && MatchesMap(World, Launch.ExpeditionMap);
    return bPendingDestination || ShouldHoldGeneratedInput(World);
}

const FGirlSaviorExpeditionLaunch* UGirlSaviorExpeditionSessionSubsystem::GetAdmittedLaunch(const UWorld& World, FGuid RunId) const
{
    const bool bActive = IsExpeditionActive(World, RunId);
    const bool bReadyClaim = Phase == EPhase::LaunchPending && ExpeditionWorld.Get() == &World
        && OwnsWorld(World) && !bTravelFailed && RunId.IsValid() && Launch.RunId == RunId
        && (!Launch.IsGeneratedLayout() || bGeneratedLayoutReady);
    return bActive || bReadyClaim ? &Launch : nullptr;
}

bool UGirlSaviorExpeditionSessionSubsystem::ValidateLaunchCampaignAccess(FText& OutError, int64* OutVerifiedGeneration) const
{
    const auto* Campaign = GetRunCampaignSave();
    const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
    if (!State || !LaunchCampaignId.IsValid() || Campaign->GetCampaignId() != LaunchCampaignId)
    {
        OutError = LOCTEXT("LaunchCampaignChanged", "Кампания изменилась во время перехода на вылазку.");
        return false;
    }
    const auto* Checkpoint = State->GetActiveExpeditionCheckpoint();
    const int64 VerifiedGeneration = Campaign->GetGeneration();
    const auto* ResumeSource = ResumeSourceCheckpoint ? ResumeSourceCheckpoint.Get() : Launch.ResumeCheckpoint.Get();
    const bool bRunStateChanged = ResumeSource
        ? !Checkpoint || VerifiedGeneration != ExpeditionGeneration || !Checkpoint->MatchesIntent(*ResumeSource)
        : Checkpoint != nullptr || State->ResumeDestination != EGirlSaviorResumeDestination::Camp
            || State->Progression.BankedExperience != Launch.PermanentBuild.StartingExperience;
    if (Campaign->HasUncertainWrite() || State->PendingExpeditionResultRunId.IsValid() || bRunStateChanged)
    {
        OutError = Launch.ResumeCheckpoint
            ? LOCTEXT("ResumeCheckpointChanged", "Сохранённая контрольная точка недоступна или изменилась.")
            : LOCTEXT("LaunchCampaignSaveChanged", "Сохранение кампании изменилось во время перехода на вылазку.");
        return false;
    }
    if (!GirlSavior::ExpeditionAccess::ValidateExpeditionCampaignAccess(Launch.MissionSpec, *State, OutError))
    {
        return false;
    }
    if (!GirlSavior::FixedTestExpedition::IsMission(Launch.MissionId)
        && Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::Hunt
        && !Campaign->HasCommittedHeroineRescue(LaunchCampaignId, Launch.MissionSpec.Hunt.RequiredRescuedHeroineId))
    {
        OutError = LOCTEXT("HuntCampaignUnavailable", "Подтверждённое спасение героини в этой кампании недоступно.");
        return false;
    }
    if (!Launch.PersonalRequestId.IsNone() && !GirlSavior::Story::CanSearchForLioraCopperRing(*State))
    {
        OutError = LOCTEXT("PersonalRequestChanged", "Выбранная просьба больше недоступна.");
        return false;
    }
    if (OutVerifiedGeneration)
    {
        *OutVerifiedGeneration = VerifiedGeneration;
    }
    return true;
}

bool UGirlSaviorExpeditionSessionSubsystem::IsExpeditionActive(const UWorld& World, FGuid RunId) const
{
    return Phase == EPhase::InExpedition && ExpeditionWorld.Get() == &World && OwnsWorld(World)
        && RunId.IsValid() && Launch.RunId == RunId;
}

bool UGirlSaviorExpeditionSessionSubsystem::TryDescribeActiveRescue(const UWorld& World, FGuid RunId,
    FGirlSaviorRescueObjectiveReceipt& OutExpected) const
{
    if (!IsExpeditionActive(World, RunId) || Launch.MissionSpec.Mode != EGirlSaviorExpeditionMode::HeroineRescue
        || !IsValid(Launch.WeaponTable))
    {
        return false;
    }
    OutExpected.RunId = RunId;
    OutExpected.MissionId = Launch.MissionId;
    OutExpected.HeroineId = Launch.MissionSpec.RescuedHeroineId;
    OutExpected.Awards = Launch.MissionSpec.RescueObjectiveAwards;
    return true;
}

bool UGirlSaviorExpeditionSessionSubsystem::ValidateCheckpointForLaunch(const UWorld& World,
    const FGirlSaviorExpeditionCheckpoint& Checkpoint, FText& OutError) const
{
    const auto* Admitted = GetAdmittedLaunch(World, Checkpoint.RunId);
    if (!Admitted || bTerminalWriteBlocksReturn || GetVerifiedExpeditionReceipt(World, Checkpoint.RunId)
        || !IsValid(Admitted->WeaponTable) || !Checkpoint.Combat.bHasRuntimeState
        || !GirlSavior::ExpeditionTravel::MatchesCheckpointMission(*Admitted, Checkpoint)
        || !GirlSavior::ExpeditionTravel::MatchesCheckpointSupport(*Admitted, Checkpoint)
        || (Checkpoint.Trigger == EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch && Admitted->ResumeCheckpoint)
        || (!IsExpeditionActive(World, Checkpoint.RunId)
            && Checkpoint.Trigger != EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch))
    {
        OutError = LOCTEXT("CheckpointLaunchMismatch", "Контрольная точка не совпадает с текущей вылазкой.");
        return false;
    }
    return true;
}

EGirlSaviorCampaignCommitResult UGirlSaviorExpeditionSessionSubsystem::TryCommitCheckpoint(UWorld& World,
    const FGirlSaviorExpeditionCheckpoint& Checkpoint, FText& OutError)
{
    using FResult = EGirlSaviorCampaignCommitResult;
    if (!ValidateCheckpointForLaunch(World, Checkpoint, OutError))
    {
        return FResult::Rejected;
    }
    auto* Campaign = GetRunCampaignSave();
    if (!Campaign)
    {
        OutError = LOCTEXT("CheckpointStoreUnavailable", "Сохранение контрольной точки временно недоступно.");
        return FResult::Uncertain;
    }
    const auto& Policy = Launch.MissionSpec.LaunchPolicy;
    const auto& ServedIntroductions = Checkpoint.Combat.Wave.ServedIntroductionRoomIds;
    // Keep lesson evidence eligible when the card's future departure policy is temporarily rolled back.
    const bool bCompletesAuthoredTeaching = Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::HeroineRescue
        && !Policy.TeachingRoomIds.IsEmpty() && !Launch.AssemblyRecord.IsValid()
        && !GirlSavior::FixedTestExpedition::IsMission(Launch.MissionId)
        && Checkpoint.Trigger != EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch
        && Algo::AllOf(Policy.TeachingRoomIds, [&ServedIntroductions](FName RoomId)
        {
            return ServedIntroductions.Contains(RoomId);
        });
    FGirlSaviorGeneratedDepartureGeometry Departure;
    if (Checkpoint.Trigger == EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch
        && Launch.bRememberGeneratedDeparture && Launch.IsGeneratedLayout())
    {
        Departure.MissionId = Launch.MissionId;
        Departure.RegionId = Launch.AssemblyCatalog->RegionId;
        Departure.RunId = Launch.RunId;
        if (!GirlSavior::ExpeditionAssembly::TryDescribeExpeditionRouteGeometry(
                Launch.AssemblyRecord->Layout, *Launch.AssemblyCatalog, Departure.Geometry))
        {
            OutError = LOCTEXT("DepartureGeometryUnavailable", "Не удалось записать геометрию маршрута вылазки.");
            return FResult::Rejected;
        }
    }
    const auto Result = Campaign->TryCommitExpeditionCheckpoint(*Launch.WeaponTable, LaunchCampaignId,
        ExpeditionGeneration, Checkpoint, OutError, bCompletesAuthoredTeaching, Departure.RunId.IsValid() ? &Departure : nullptr);
    if (Result == FResult::Applied || Result == FResult::AlreadyApplied)
    {
        ExpeditionGeneration = Campaign->GetGeneration();
    }
    return Result;
}

const FGirlSaviorExpeditionCheckpoint* UGirlSaviorExpeditionSessionSubsystem::GetVerifiedCheckpoint(const UWorld& World) const
{
    const auto* Campaign = GetRunCampaignSave();
    const auto* State = Campaign && Campaign->GetCampaignId() == LaunchCampaignId
        && GetAdmittedLaunch(World, Launch.RunId) ? Campaign->GetCommittedCampaignState() : nullptr;
    const auto* Checkpoint = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
    return Checkpoint && Checkpoint->RunId == Launch.RunId && Checkpoint->MissionId == Launch.MissionId ? Checkpoint : nullptr;
}

const FGirlSaviorRescueObjectiveReceipt* UGirlSaviorExpeditionSessionSubsystem::GetVerifiedRescueReceipt(
    const UWorld& World, FGuid RunId) const
{
    const auto* Checkpoint = GetVerifiedCheckpoint(World);
    if (!Checkpoint || Checkpoint->RunId != RunId || !Checkpoint->Objective.bCompleted
        || Launch.MissionSpec.Mode != EGirlSaviorExpeditionMode::HeroineRescue)
    {
        return nullptr;
    }
    const auto* Campaign = GetRunCampaignSave();
    const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
    const auto* Receipt = State ? State->RescueObjectiveReceipts.FindByPredicate([RunId](const auto& Entry)
        { return Entry.RunId == RunId; }) : nullptr;
    return Receipt && Checkpoint->MatchesRescueReceipt(*Receipt)
        && Receipt->Awards == Launch.MissionSpec.RescueObjectiveAwards ? Receipt : nullptr;
}

EGirlSaviorCampaignCommitResult UGirlSaviorExpeditionSessionSubsystem::TryCommitHeroineRescue(UWorld& World, FGuid RunId,
    FName HeroineId, FGirlSaviorRescueObjectiveReceipt& OutReceipt, FText& OutError)
{
    using FResult = EGirlSaviorCampaignCommitResult;
    OutReceipt = {};
    FGirlSaviorRescueObjectiveReceipt Expected;
    if (bTerminalWriteBlocksReturn || GetVerifiedExpeditionReceipt(World, RunId) || !TryDescribeActiveRescue(World, RunId, Expected)
        || HeroineId.IsNone() || HeroineId != Expected.HeroineId)
    {
        OutError = LOCTEXT("InvalidRescueSave", "Не удалось подтвердить спасение героини.");
        return FResult::Rejected;
    }
    if (!Launch.MissionSpec.ValidateRescueObjectiveAwards(OutError))
    {
        return FResult::Rejected;
    }
    auto* Campaign = GetRunCampaignSave();
    if (!Campaign)
    {
        OutError = LOCTEXT("RescueStoreUnavailable", "Сохранение спасения временно недоступно.");
        return FResult::Uncertain;
    }
    return Campaign->TryCommitRescueObjective(*Launch.WeaponTable, LaunchCampaignId, Expected, OutReceipt, OutError);
}

EGirlSaviorCampaignCommitResult UGirlSaviorExpeditionSessionSubsystem::TryCommitHeroineRescue(UWorld& World, FGuid RunId,
    FName HeroineId, const FGirlSaviorExpeditionCheckpoint& Checkpoint, FGirlSaviorRescueObjectiveReceipt& OutReceipt,
    FText& OutError)
{
    using FResult = EGirlSaviorCampaignCommitResult;
    OutReceipt = {};
    FGirlSaviorRescueObjectiveReceipt Expected;
    if (!TryDescribeActiveRescue(World, RunId, Expected) || HeroineId.IsNone() || HeroineId != Expected.HeroineId
        || !Checkpoint.MatchesRescueReceipt(Expected))
    {
        OutError = LOCTEXT("InvalidRescueSave", "Не удалось подтвердить спасение героини.");
        return FResult::Rejected;
    }
    if (!ValidateCheckpointForLaunch(World, Checkpoint, OutError) || !Launch.MissionSpec.ValidateRescueObjectiveAwards(OutError))
    {
        return FResult::Rejected;
    }
    auto* Campaign = GetRunCampaignSave();
    if (!Campaign)
    {
        OutError = LOCTEXT("RescueStoreUnavailable", "Сохранение спасения временно недоступно.");
        return FResult::Uncertain;
    }
    const auto Result = Campaign->TryCommitRescueObjective(*Launch.WeaponTable, LaunchCampaignId,
        ExpeditionGeneration, Expected, Checkpoint, OutReceipt, OutError);
    if (Result == FResult::Applied || Result == FResult::AlreadyApplied)
    {
        ExpeditionGeneration = Campaign->GetGeneration();
    }
    return Result;
}

EGirlSaviorCampaignCommitResult UGirlSaviorExpeditionSessionSubsystem::TryResolveRescueForSettlement(UWorld& World,
    FGuid RunId, FGirlSaviorRescueObjectiveReceipt& OutReceipt, FText& OutError)
{
    using FResult = EGirlSaviorCampaignCommitResult;
    OutReceipt = {};
    FGirlSaviorRescueObjectiveReceipt Expected;
    if (!TryDescribeActiveRescue(World, RunId, Expected))
    {
        OutError = LOCTEXT("InvalidRescueSettlement", "Не удалось подтвердить вылазку спасения.");
        return FResult::Rejected;
    }
    bTerminalWriteBlocksReturn = true;
    auto* Campaign = GetRunCampaignSave();
    if (!Campaign)
    {
        OutError = LOCTEXT("RescueReadbackUnavailable", "Пока не удалось проверить сохранение эвакуации.");
        return FResult::Uncertain;
    }
    const auto Result = Campaign->TryResolveRescueObjective(LaunchCampaignId, Expected, OutReceipt, OutError);
    if (Result == FResult::Applied || Result == FResult::AlreadyApplied)
    {
        ExpeditionGeneration = Campaign->GetGeneration();
    }
    return Result;
}

EGirlSaviorCampaignCommitResult UGirlSaviorExpeditionSessionSubsystem::TryCommitExpeditionResult(
    UWorld& World, const FGirlSaviorExpeditionSettlementRequest& Request, FText& OutError)
{
    using FResult = EGirlSaviorCampaignCommitResult;
    const bool bWeaponFind = Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::WeaponSearch
        && !Launch.bReplayForResources;
    const bool bHunt = Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::Hunt;
    const bool bGathering = Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::ResourceGathering;
    const bool bReconnaissance = Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::Reconnaissance;
    const auto ExpectedRunType = GirlSavior::ExpeditionTravel::GetRunType(Launch);
    if (!IsExpeditionActive(World, Request.RunId) || Request.MissionId != Launch.MissionId
        || Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::LegacyCombat
        || !Request.Experience.bHasExperience || Request.Experience.StartingExperience != Launch.PermanentBuild.StartingExperience
        || Request.Experience.Rules != Launch.PermanentBuild.ExperienceRules
        || (bHunt && Request.Objective.ObjectiveId != Launch.MissionSpec.Hunt.TargetInstanceId)
        || (bGathering && (Request.Objective.Kind != EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches
            || Request.Objective.ObjectiveId != Launch.MissionSpec.ResourceGathering.ObjectiveId
            || Request.Objective.TargetCount != 2))
        || (bReconnaissance && (Request.Objective.Kind != EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks
            || Request.Objective.ObjectiveId != Launch.MissionSpec.Reconnaissance.ObjectiveId
            || Request.Objective.TargetCount != 2))
        || (ExpectedRunType == EGirlSaviorExpeditionResultRunType::HeroineRescue
            && Request.Objective.ObjectiveId != Launch.MissionSpec.RescuedHeroineId)
        || Request.RunType != ExpectedRunType || !IsValid(Launch.WeaponTable)
        || Request.BagRows.ContainsByPredicate([this, bWeaponFind, bReconnaissance, bGathering](const FGirlSaviorExpeditionSettlementBagRow& Row)
        {
            if (!Row.MaterialId.IsNone())
            {
                return false;
            }
            if (bGathering && Launch.PersonalRequestId == GirlSavior::ExpeditionRequests::LioraCopperRingId)
            {
                return Row.Find != GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(Launch.RunId);
            }
            if (bReconnaissance)
            {
                return Row.Find != Launch.MissionSpec.Reconnaissance.MakeRegionMapFind(Launch.RunId);
            }
            return !bWeaponFind || Row.Find.FindKind != EGirlSaviorRunFindKind::Weapon
                || Row.Find.DefinitionId != Launch.MissionSpec.RewardWeaponId;
        }))
    {
        OutError = LOCTEXT("InvalidFullSettlement", "Не удалось подтвердить итог вылазки.");
        return FResult::Rejected;
    }
    auto* Campaign = GetRunCampaignSave();
    if (!Campaign)
    {
        OutError = LOCTEXT("SettlementStoreUnavailable", "Сохранение кампании недоступно.");
        bTerminalWriteBlocksReturn = true;
        return FResult::Uncertain;
    }
    if (GetVerifiedCheckpoint(World) && Campaign->GetGeneration() != ExpeditionGeneration)
    {
        OutError = LOCTEXT("SettlementCheckpointChanged", "Сохранённая контрольная точка изменилась.");
        return FResult::Rejected;
    }
    TSet<FName> KnownResourceIds;
    if (Launch.MissionSpec.CombatLootProfile && Launch.MissionSpec.CombatLootProfile->MaterialTable)
    {
        for (const FName Id : Launch.MissionSpec.CombatLootProfile->MaterialTable->GetRowNames())
        {
            KnownResourceIds.Add(Id);
        }
    }
    const FResult Result = Campaign->TryCommitExpeditionResult(*Launch.WeaponTable, LaunchCampaignId,
        Request, KnownResourceIds, OutError);
    const bool bCommitted = Result == FResult::Applied || Result == FResult::AlreadyApplied;
    const bool bUncertain = Result == FResult::Uncertain || (!bCommitted && Campaign->HasUncertainWrite());
    bTerminalWriteBlocksReturn = bUncertain || (!bCommitted
        && (Request.Ending == EGirlSaviorExpeditionEnding::Defeated || Result == FResult::Rejected));
    return bUncertain ? FResult::Uncertain : Result;
}

const FGirlSaviorExpeditionReceipt* UGirlSaviorExpeditionSessionSubsystem::GetVerifiedExpeditionReceipt(
    const UWorld& World, FGuid RunId) const
{
    const auto* Campaign = GetRunCampaignSave();
    const auto* Receipt = Campaign && Campaign->GetCampaignId() == LaunchCampaignId && IsExpeditionActive(World, RunId)
        ? Campaign->GetPendingExpeditionResult() : nullptr;
    return Receipt && Receipt->bHasFullReport && Receipt->RunId == RunId && Receipt->MissionId == Launch.MissionId
        ? Receipt : nullptr;
}

// Recovery is available only to a world that received this session's trusted launch.
bool UGirlSaviorExpeditionSessionSubsystem::EnterRecovery(UWorld& World, FGuid RunId, const FText& Error)
{
    if (bTerminalWriteBlocksReturn || !OwnsWorld(World) || ExpeditionWorld.Get() != &World
        || !RunId.IsValid() || Launch.RunId != RunId
        || (Phase != EPhase::LaunchPending && Phase != EPhase::InExpedition && Phase != EPhase::Recovery))
    {
        return false;
    }

    CancelLoadedWorldAcknowledgement();
    Phase = EPhase::Recovery;
    OriginWorld.Reset();
    UE_LOG(LogGirlSaviorExpeditionSession, Warning, TEXT("Expedition recovery RunId=%s Map=%s Details=%s"),
        *RunId.ToString(), *GirlSavior::ExpeditionTravel::MapPackage(World), *Error.ToString());
    return true;
}

// The encounter owns outcome admission. The session separately checks who owns the active run.
bool UGirlSaviorExpeditionSessionSubsystem::CanReturn(const UWorld& World) const
{
    return !bTerminalWriteBlocksReturn && (Phase == EPhase::InExpedition || Phase == EPhase::Recovery)
        && (Phase == EPhase::Recovery || Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::LegacyCombat
            || GetVerifiedExpeditionReceipt(World, Launch.RunId))
        && ExpeditionWorld.Get() == &World && OwnsWorld(World);
}

// Schedule an absolute return so the Camp world cannot inherit the expedition URL's token.
bool UGirlSaviorExpeditionSessionSubsystem::RequestReturn(UWorld& World, FText& OutError)
{
    if (!CanReturn(World))
    {
        OutError = LOCTEXT("CampUnavailable", "Карта лагеря недоступна. Попробуйте ещё раз.");
        return false;
    }
    return DispatchReturn(World, OutError);
}

bool UGirlSaviorExpeditionSessionSubsystem::RequestLeaveToCamp(UWorld& World, FText& OutError)
{
    const auto* Campaign = GetRunCampaignSave();
    if (!IsExpeditionActive(World, Launch.RunId) || bTerminalWriteBlocksReturn || !GetVerifiedCheckpoint(World)
        || !Campaign || Campaign->GetGeneration() != ExpeditionGeneration || Campaign->HasUncertainWrite())
    {
        OutError = LOCTEXT("CheckpointLeaveUnavailable", "Сначала дождитесь подтверждения контрольной точки.");
        return false;
    }
    return DispatchReturn(World, OutError);
}

bool UGirlSaviorExpeditionSessionSubsystem::VerifyCheckpointBeforeLeaving(const UWorld& World, FText& OutError)
{
    if (!GetAdmittedLaunch(World, Launch.RunId))
    {
        return false;
    }
    auto* Campaign = GetRunCampaignSave();
    return Campaign && (!Campaign->HasUncertainWrite() || Campaign->VerifyPendingWrite(OutError))
        && GetVerifiedCheckpoint(World);
}

bool UGirlSaviorExpeditionSessionSubsystem::DispatchReturn(UWorld& World, FText& OutError)
{
    using namespace GirlSavior::ExpeditionTravel;
    if (!CanOpenMap(Launch.CampMap))
    {
        OutError = LOCTEXT("CampUnavailable", "Карта лагеря недоступна. Попробуйте ещё раз.");
        return false;
    }
    PhaseBeforeReturn = Phase;
    Phase = EPhase::ReturnPending;
    OriginWorld = &World;
    UE_LOG(LogGirlSaviorExpeditionSession, Display, TEXT("Return requested RunId=%s Map=%s"),
        *Launch.RunId.ToString(), *Launch.CampMap.ToSoftObjectPath().GetLongPackageName());
    if (!Dispatch(World, Launch.CampMap, FString()))
    {
        UE_LOG(LogGirlSaviorExpeditionSession, Warning, TEXT("Return dispatch did not leave origin RunId=%s Map=%s"),
            *Launch.RunId.ToString(), *MapPackage(World));
        RestorePhaseAfterFailedReturn();
        OutError = LOCTEXT("ReturnDispatchFailed", "Не удалось открыть лагерь. Попробуйте ещё раз.");
        return false;
    }
    return true;
}

// A correctly possessed Camp pawn retires the run. Its remembered pair remains in the game instance.
void UGirlSaviorExpeditionSessionSubsystem::NotifyCampReady(UWorld& World)
{
    using namespace GirlSavior::ExpeditionTravel;

    if (Phase == EPhase::ReturnPending && !bTravelFailed && OwnsWorld(World)
        && OriginWorld.Get() != &World && MatchesMap(World, Launch.CampMap))
    {
        const auto* Result = FixedTestCampaign ? FixedTestCampaign->GetPendingExpeditionResult() : nullptr;
        if (Result && Result->bHasFullReport && Result->RunId == Launch.RunId && Result->MissionId == Launch.MissionId)
        {
            FixedTestResultCampaign = FixedTestCampaign;
            FixedTestResultWorld = &World;
        }
        UE_LOG(LogGirlSaviorExpeditionSession, Display, TEXT("Camp ready RunId=%s Map=%s"),
            *Launch.RunId.ToString(), *MapPackage(World));
        ClearRun();
    }
}

UGirlSaviorCampaignSaveSubsystem* UGirlSaviorExpeditionSessionSubsystem::GetFixedTestResultCampaign(const UWorld& World) const
{
    return FixedTestResultWorld.Get() == &World && OwnsWorld(World) ? FixedTestResultCampaign.Get() : nullptr;
}

void UGirlSaviorExpeditionSessionSubsystem::ReleaseAcknowledgedFixedTestResult(const UWorld& World)
{
    if (const auto* Campaign = GetFixedTestResultCampaign(World); Campaign && !Campaign->GetPendingExpeditionResult())
    {
        FixedTestResultCampaign = nullptr;
        FixedTestResultWorld.Reset();
    }
}

// Only the claiming world can identify the active run.
FGuid UGirlSaviorExpeditionSessionSubsystem::GetActiveRunId(const UWorld& World) const
{
    return ExpeditionWorld.Get() == &World && OwnsWorld(World) ? Launch.RunId : FGuid();
}

// Prevent the Camp panel from dispatching a second launch while its request is active.
bool UGirlSaviorExpeditionSessionSubsystem::IsLaunchPendingFrom(const UWorld& World) const
{
    return Phase == EPhase::LaunchPending && OriginWorld.Get() == &World && OwnsWorld(World);
}

// Keep the outcome action disabled until the route world has completed the return request.
bool UGirlSaviorExpeditionSessionSubsystem::IsReturnPendingFrom(const UWorld& World) const
{
    return Phase == EPhase::ReturnPending && OriginWorld.Get() == &World && OwnsWorld(World);
}

// A scoped test may replace a single dispatch. Normal travel always uses the saved soft world reference.
bool UGirlSaviorExpeditionSessionSubsystem::Dispatch(UWorld& World, const TSoftObjectPtr<UWorld>& Map, const FString& Options)
{
#if WITH_EDITOR
    if (NextDispatchForTest)
    {
        FDispatchForTest Test = MoveTemp(NextDispatchForTest);
        NextDispatchForTest = {};
        return Test(World, Map, Options);
    }
#endif
    if (!GEngine || !GEngine->GetWorldContextFromWorld(&World))
    {
        return false;
    }
    UGameplayStatics::OpenLevelBySoftObjectPtr(&World, Map, true, Options);
    return true;
}

// Discard travel ownership and references without changing the last committed pair.
void UGirlSaviorExpeditionSessionSubsystem::ClearRun()
{
    CancelLoadedWorldAcknowledgement();
    bReturningFromMissingReceiver = false;
    if (TravelFailureTicker.IsValid())
    {
        FTSTicker::RemoveTicker(TravelFailureTicker);
        TravelFailureTicker.Reset();
    }
    Phase = EPhase::Idle;
    PhaseBeforeReturn = EPhase::Idle;
    Launch = {};
    FixedTestCampaign = nullptr;
    ResumeSourceCheckpoint.Reset();
    LaunchCampaignId = {};
    ExpeditionGeneration = 0;
    OriginWorld.Reset();
    ExpeditionWorld.Reset();
    bTravelFailed = false;
    bTerminalWriteBlocksReturn = false;
    bGeneratedLayoutReady = false;
}

void UGirlSaviorExpeditionSessionSubsystem::RestorePhaseAfterFailedReturn()
{
    CancelLoadedWorldAcknowledgement();
    Phase = PhaseBeforeReturn;
    PhaseBeforeReturn = EPhase::Idle;
    OriginWorld.Reset();
    bTravelFailed = false;
}

// Let the engine settle on either the original world or a fallback before touching its UI.
bool UGirlSaviorExpeditionSessionSubsystem::TrackMainMenuTravel(UWorld& Origin, FSimpleDelegate OnFailure)
{
    if (!OwnsWorld(Origin) || MenuTravelOrigin.IsValid())
    {
        return false;
    }
    MenuTravelOrigin = &Origin;
    MenuTravelFailed = MoveTemp(OnFailure);
    return true;
}

void UGirlSaviorExpeditionSessionSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Error)
{
    if (World && MenuTravelOrigin.Get() == World)
    {
        const auto FailedOrigin = MenuTravelOrigin;
        MenuTravelOrigin.Reset();
        auto OnFailure = MoveTemp(MenuTravelFailed);
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
            [this, FailedOrigin, OnFailure = MoveTemp(OnFailure)](float) mutable
            {
                if (const auto* Origin = FailedOrigin.Get(); Origin && GetGameInstance()->GetWorld() == Origin && !Origin->bIsTearingDown)
                {
                    OnFailure.ExecuteIfBound();
                }
                return false;
            }));
        return;
    }
    if (!World || !OwnsWorld(*World) || OriginWorld.Get() != World || bTravelFailed
        || (Phase != EPhase::LaunchPending && Phase != EPhase::ReturnPending))
    {
        return;
    }

    bTravelFailed = true;
    CancelLoadedWorldAcknowledgement();
    UE_LOG(LogGirlSaviorExpeditionSession, Warning, TEXT("Engine travel failure RunId=%s Map=%s Type=%s Details=%s"),
        *Launch.RunId.ToString(), *GirlSavior::ExpeditionTravel::MapPackage(*World),
        ETravelFailure::ToString(Failure), *Error);
    TravelFailureTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
        [this, FailedOriginWorld = OriginWorld, FailedRunId = Launch.RunId, FailedPhase = Phase,
            bWaitForWorldTick = true](float) mutable
        {
            // The Core ticker can first run later in the same engine frame as the failure.
            if (bWaitForWorldTick)
            {
                bWaitForWorldTick = false;
                return true;
            }
            TravelFailureTicker.Reset();
            ResolveTravelFailure(FailedOriginWorld, FailedRunId, FailedPhase);
            return false;
        }));
}

void UGirlSaviorExpeditionSessionSubsystem::ResolveTravelFailure(TWeakObjectPtr<UWorld> FailedOriginWorld,
    FGuid FailedRunId, EPhase FailedPhase)
{
    if (!bTravelFailed || Launch.RunId != FailedRunId || Phase != FailedPhase || OriginWorld != FailedOriginWorld)
    {
        return;
    }
    UWorld* World = FailedOriginWorld.Get();
    const FWorldContext* Context = GetGameInstance()->GetWorldContext();
    if (!World || !Context || Context->World() != World || World->bIsTearingDown)
    {
        ClearRun();
        return;
    }

    const bool bFailedLaunch = FailedPhase == EPhase::LaunchPending;
    if (bFailedLaunch || bReturningFromMissingReceiver)
    {
        ClearRun();
    }
    else
    {
        RestorePhaseAfterFailedReturn();
    }
    const FText Message = bFailedLaunch
        ? LOCTEXT("EngineLaunchFailed", "Не удалось открыть боевой маршрут. Попробуйте ещё раз.")
        : LOCTEXT("EngineReturnFailed", "Не удалось открыть лагерь. Попробуйте ещё раз.");
    OnTravelRequestFailed.Broadcast(*World, Message);
}

void UGirlSaviorExpeditionSessionSubsystem::CancelLoadedWorldAcknowledgement()
{
    if (AcknowledgementTicker.IsValid())
    {
        FTSTicker::RemoveTicker(AcknowledgementTicker);
        AcknowledgementTicker.Reset();
    }
    AwaitingAcknowledgementWorld.Reset();
    AcknowledgementDeadlineSeconds = 0.0;
}

void UGirlSaviorExpeditionSessionSubsystem::AwaitLoadedWorldAcknowledgement(UWorld& World)
{
    if (AwaitingAcknowledgementWorld.Get() == &World)
    {
        return;
    }
    CancelLoadedWorldAcknowledgement();
    AwaitingAcknowledgementWorld = &World;
    AcknowledgementDeadlineSeconds = FPlatformTime::Seconds() + GirlSavior::ExpeditionTravel::LoadedWorldAcknowledgementSeconds;
    // The core ticker continues while gameplay time is paused.
    AcknowledgementTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
        [this, ExpectedWorld = AwaitingAcknowledgementWorld, RunId = Launch.RunId, ExpectedPhase = Phase](float)
        {
            if (AwaitingAcknowledgementWorld == ExpectedWorld && Launch.RunId == RunId && Phase == ExpectedPhase)
            {
                AcknowledgementTicker.Reset();
                ExpireLoadedWorldAcknowledgement(ExpectedWorld, RunId, ExpectedPhase);
            }
            return false;
        }), GirlSavior::ExpeditionTravel::LoadedWorldAcknowledgementSeconds);
}

void UGirlSaviorExpeditionSessionSubsystem::ExpireLoadedWorldAcknowledgement(
    TWeakObjectPtr<UWorld> ExpectedWorld, FGuid ExpectedRunId, EPhase ExpectedPhase)
{
    if (ExpectedWorld != AwaitingAcknowledgementWorld || Launch.RunId != ExpectedRunId || Phase != ExpectedPhase || bTravelFailed)
    {
        return;
    }
    CancelLoadedWorldAcknowledgement();
    UWorld* World = ExpectedWorld.Get();
    const FWorldContext* Context = GetGameInstance()->GetWorldContext();
    if (!World || World->bIsTearingDown || !OwnsWorld(*World) || (Context && Context->World() != World))
    {
        ClearRun();
        return;
    }
    if (Phase == EPhase::ReturnPending)
    {
        UE_LOG(LogGirlSaviorExpeditionSession, Warning,
            TEXT("Camp did not acknowledge return RunId=%s Map=%s. Retiring travel; campaign result remains available."),
            *ExpectedRunId.ToString(), *GirlSavior::ExpeditionTravel::MapPackage(*World));
        ClearRun();
        return;
    }
    ExpeditionWorld = World;
    FText Error;
    bReturningFromMissingReceiver = true;
    if (!EnterRecovery(*World, ExpectedRunId, LOCTEXT("MissingReceiver", "Карта не подтвердила запуск вылазки. Возврат в лагерь."))
        || !RequestReturn(*World, Error))
    {
        UE_LOG(LogGirlSaviorExpeditionSession, Warning, TEXT("Could not return from unacknowledged launch RunId=%s Details=%s"),
            *ExpectedRunId.ToString(), *Error.ToString());
        ClearRun();
    }
}

void UGirlSaviorExpeditionSessionSubsystem::HandlePostLoadMap(UWorld* World)
{
    using namespace GirlSavior::ExpeditionTravel;

    if (World && OwnsWorld(*World) && FixedTestResultWorld.Get() != World)
    {
        FixedTestResultCampaign = nullptr;
        FixedTestResultWorld.Reset();
    }
    if (World && OwnsWorld(*World) && MenuTravelOrigin.Get() != World)
    {
        MenuTravelOrigin.Reset();
        MenuTravelFailed.Unbind();
    }
    if (!World || !OwnsWorld(*World) || Phase == EPhase::Idle || OriginWorld.Get() == World)
    {
        return;
    }

    if (!bTravelFailed && ((Phase == EPhase::LaunchPending && MatchesMap(*World, Launch.ExpeditionMap))
        || (Phase == EPhase::ReturnPending && MatchesMap(*World, Launch.CampMap))))
    {
        AwaitLoadedWorldAcknowledgement(*World);
        return;
    }
    if (ExpeditionWorld.Get() == World)
    {
        return;
    }

    UE_LOG(LogGirlSaviorExpeditionSession, Warning, TEXT("Cleared stale expedition state RunId=%s Map=%s"),
        *Launch.RunId.ToString(), *MapPackage(*World));
    ClearRun();
}

#undef LOCTEXT_NAMESPACE
