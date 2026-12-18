#include "Expeditions/GirlSaviorExpeditionCatalog.h"

#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorFixedTestExpedition.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeCatalog.h"
#include "Support/GirlSaviorSupportValidation.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#endif

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionCatalog"

using GirlSavior::SupportValidation::Fail;

FName UGirlSaviorExpeditionCatalog::GetStartingRegionId()
{
    static const FName StartingRegionId(TEXT("Abyss.Start"));
    return StartingRegionId;
}

bool UGirlSaviorExpeditionCatalog::ValidateRegions(FText& OutError) const
{
    using GirlSavior::ExpeditionUpgrades::IsStableUpgradeId;
    TMap<FName, const FGirlSaviorExpeditionRegionDefinition*> RegionsById;
    for (const FGirlSaviorExpeditionRegionDefinition& Region : Regions)
    {
        if (!IsStableUpgradeId(Region.RegionId) || RegionsById.Contains(Region.RegionId) || Region.DisplayName.IsEmptyOrWhitespace())
        {
            return Fail(*this, TEXT("Regions"), FText::Format(
                LOCTEXT("InvalidRegion", "Region {0} must have a unique stable ID and a display name."),
                FText::FromName(Region.RegionId)), OutError);
        }
        RegionsById.Add(Region.RegionId, &Region);
    }
    if (!Regions.IsEmpty() && !RegionsById.Contains(GetStartingRegionId()))
    {
        return Fail(*this, TEXT("Regions"), LOCTEXT("MissingStartingRegion", "Include the starting region in the catalog."), OutError);
    }

    for (const FGirlSaviorExpeditionRegionDefinition& Region : Regions)
    {
        TSet<FName> NeighborIds;
        for (const FName NeighborId : Region.NeighborRegionIds)
        {
            const auto* Neighbor = RegionsById.FindRef(NeighborId);
            if (!Neighbor || NeighborId == Region.RegionId || NeighborIds.Contains(NeighborId)
                || !Neighbor->NeighborRegionIds.Contains(Region.RegionId))
            {
                return Fail(*this, TEXT("Regions.NeighborRegionIds"), FText::Format(
                    LOCTEXT("InvalidNeighbor", "Region {0} needs a distinct, reciprocal neighbor for {1}."),
                    FText::FromName(Region.RegionId), FText::FromName(NeighborId)), OutError);
            }
            NeighborIds.Add(NeighborId);
        }
    }
    OutError = FText::GetEmpty();
    return true;
}

bool UGirlSaviorExpeditionCatalog::ValidateMissionRegions(const UGirlSaviorExpeditionDefinition& Mission, FText& OutError) const
{
    if (!ValidateRegions(OutError))
    {
        return false;
    }
    const FName StartingRegionId = GetStartingRegionId();
    const FName SourceRegionId = Mission.RegionId.IsNone() ? StartingRegionId : Mission.RegionId;
    const auto* SourceRegion = Regions.FindByPredicate([SourceRegionId](const FGirlSaviorExpeditionRegionDefinition& Region)
    {
        return Region.RegionId == SourceRegionId;
    });
    if (!SourceRegion && !(Regions.IsEmpty() && SourceRegionId == StartingRegionId))
    {
        return Fail(Mission, TEXT("RegionId"), LOCTEXT("UnknownSourceRegion", "The source region must exist in the catalog."), OutError);
    }
    if (Mission.Mode == EGirlSaviorExpeditionMode::Reconnaissance && !Mission.Reconnaissance.TargetRegionId.IsNone())
    {
        const FName TargetRegionId = Mission.Reconnaissance.TargetRegionId;
        if (!SourceRegion || TargetRegionId == StartingRegionId || !SourceRegion->NeighborRegionIds.Contains(TargetRegionId))
        {
            return Fail(Mission, TEXT("Reconnaissance.TargetRegionId"),
                LOCTEXT("InvalidTargetRegion", "Choose a neighboring region other than the starting region."), OutError);
        }
        if (GirlSavior::FixedTestExpedition::IsMission(Mission.MissionId))
        {
            OutError = FText::GetEmpty();
            return true;
        }
        for (const UGirlSaviorExpeditionDefinition* Other : Expeditions)
        {
            if (!IsValid(Other) || Other == &Mission || Other->Mode != EGirlSaviorExpeditionMode::Reconnaissance)
            {
                continue;
            }
            const FName OtherSourceRegionId = Other->RegionId.IsNone() ? StartingRegionId : Other->RegionId;
            if (OtherSourceRegionId == SourceRegionId && Other->Reconnaissance.TargetRegionId == TargetRegionId)
            {
                return Fail(Mission, TEXT("Reconnaissance.TargetRegionId"),
                    LOCTEXT("DuplicateReconRoute", "Assign one Reconnaissance mission for this source and target pair."), OutError);
            }
            if (Other->Reconnaissance.ObjectiveId == Mission.Reconnaissance.ObjectiveId)
            {
                return Fail(Mission, TEXT("Reconnaissance.ObjectiveId"),
                    LOCTEXT("DuplicateReconObjective", "Use a different objective ID for each Reconnaissance mission."), OutError);
            }
            if (Other->Reconnaissance.MapFindInstanceId == Mission.Reconnaissance.MapFindInstanceId)
            {
                return Fail(Mission, TEXT("Reconnaissance.MapFindInstanceId"),
                    LOCTEXT("DuplicateReconMap", "Use a different map find ID for each Reconnaissance mission."), OutError);
            }
        }
    }
    return true;
}

void UGirlSaviorExpeditionCatalog::InspectMissionIds(TArray<FName>& OutListedMissionIds, TArray<FText>& OutErrors) const
{
    OutListedMissionIds.Reset();
    OutErrors.Reset();
    if (Expeditions.IsEmpty())
    {
        Fail(*this, TEXT("Expeditions"), LOCTEXT("EmptyCatalog", "Assign at least one expedition."), OutErrors.AddDefaulted_GetRef());
        return;
    }

    TMap<FName, int32> CountByMissionId;
    for (const UGirlSaviorExpeditionDefinition* Expedition : Expeditions)
    {
        if (IsValid(Expedition))
        {
            ++CountByMissionId.FindOrAdd(Expedition->MissionId);
        }
    }
    for (int32 Index = 0; Index < Expeditions.Num(); ++Index)
    {
        const UGirlSaviorExpeditionDefinition* Expedition = Expeditions[Index];
        if (!IsValid(Expedition))
        {
            Fail(*this, FString::Printf(TEXT("Expeditions[%d]"), Index),
                LOCTEXT("MissingDefinition", "Assign an expedition definition."), OutErrors.AddDefaulted_GetRef());
            continue;
        }
        const FName MissionId = Expedition->MissionId;
        if (MissionId.IsNone())
        {
            Fail(*Expedition, TEXT("MissionId"), LOCTEXT("MissingId", "Assign a stable mission ID."),
                OutErrors.AddDefaulted_GetRef());
        }
        else if (CountByMissionId.FindRef(MissionId) > 1)
        {
            Fail(*Expedition, TEXT("MissionId"), FText::Format(LOCTEXT("DuplicateId", "The catalog lists mission ID {0} more than once."),
                FText::FromName(MissionId)), OutErrors.AddDefaulted_GetRef());
        }
        else
        {
            OutListedMissionIds.Add(MissionId);
        }
    }
}

const UGirlSaviorExpeditionDefinition* UGirlSaviorExpeditionCatalog::FindUniqueExpedition(FName MissionId, FText& OutError) const
{
    if (GirlSavior::FixedTestExpedition::IsMission(MissionId))
    {
#if !UE_BUILD_SHIPPING
        const auto* Definition = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
            TEXT("/Game/DeveloperExpeditions/DA_Expedition_FixedTest.DA_Expedition_FixedTest"),
            nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (Definition && Definition->MissionId == MissionId)
        {
            OutError = FText::GetEmpty();
            return Definition;
        }
#endif
        Fail(*this, TEXT("Expeditions"), LOCTEXT("FixedTestUnavailable", "Тестовая вылазка недоступна."), OutError);
        return nullptr;
    }

    const UGirlSaviorExpeditionDefinition* Match = nullptr;
    if (!MissionId.IsNone())
    {
        for (const UGirlSaviorExpeditionDefinition* Expedition : Expeditions)
        {
            if (IsValid(Expedition) && Expedition->MissionId == MissionId)
            {
                if (Match)
                {
                    Fail(*this, TEXT("Expeditions"), FText::Format(LOCTEXT("AmbiguousId", "Mission ID {0} has multiple entries."),
                        FText::FromName(MissionId)), OutError);
                    return nullptr;
                }
                Match = Expedition;
            }
        }
    }
    if (!Match)
    {
        Fail(*this, TEXT("Expeditions"), FText::Format(LOCTEXT("UnlistedId", "Mission ID {0} is unavailable."),
            FText::FromName(MissionId)), OutError);
        return nullptr;
    }
    OutError = FText::GetEmpty();
    return Match;
}

TOptional<EGirlSaviorExpeditionSelectionProfile> UGirlSaviorExpeditionCatalog::GetExpeditionType(EGirlSaviorExpeditionMode Mode)
{
    using EMode = EGirlSaviorExpeditionMode;
    using EType = EGirlSaviorExpeditionSelectionProfile;
    switch (Mode)
    {
    case EMode::ResourceGathering: return EType::ResourceGathering;
    case EMode::Reconnaissance: return EType::Reconnaissance;
    case EMode::Hunt: return EType::Hunt;
    case EMode::WeaponSearch: return EType::WeaponSearch;
    case EMode::HeroineRescue: return EType::Rescue;
    case EMode::LegacyCombat:
    case EMode::CombatClear: return {};
    }
    return {};
}

bool UGirlSaviorExpeditionCatalog::ValidateTypeProfiles(FText& OutError) const
{
    // Transient catalog fixtures only author the definitions required for the case.
    if (TypeProfiles.IsEmpty() && !IsAsset())
    {
        return true;
    }
    TSet<EGirlSaviorExpeditionSelectionProfile> Types;
    for (const UGirlSaviorExpeditionTypeProfile* TypeProfile : TypeProfiles)
    {
        if (!IsValid(TypeProfile) || !TypeProfile->Settings.IsValid() || Types.Contains(TypeProfile->Settings.Tuning.Type))
        {
            return Fail(*this, TEXT("TypeProfiles"), LOCTEXT("InvalidTypeProfile",
                "Один из профилей типов вылазок заполнен неверно или повторяется."), OutError);
        }
        Types.Add(TypeProfile->Settings.Tuning.Type);
    }
    if (Types.Num() != 5)
    {
        return Fail(*this, TEXT("TypeProfiles"), LOCTEXT("MissingTypeProfiles",
            "Назначьте профили всех пяти типов вылазок."), OutError);
    }
    return true;
}

bool UGirlSaviorExpeditionCatalog::TryResolveDepartureType(EGirlSaviorExpeditionMode Mode,
    FGirlSaviorExpeditionTypeSnapshot& OutSnapshot, FText& OutError) const
{
    OutSnapshot = {};
    const auto Type = GetExpeditionType(Mode);
    if (!Type.IsSet() || (TypeProfiles.IsEmpty() && !IsAsset()))
    {
        return true;
    }
    if (!ValidateTypeProfiles(OutError))
    {
        return false;
    }
    const auto* Found = TypeProfiles.FindByPredicate([Type](const auto& Value) { return Value->Settings.Tuning.Type == *Type; });
    if (!Found)
    {
        return Fail(*this, TEXT("TypeProfiles"), LOCTEXT("MissingDepartureProfile",
            "Профиль выбранного типа вылазки недоступен."), OutError);
    }
    OutSnapshot = (*Found)->Settings;
    return true;
}

#if WITH_EDITOR
EDataValidationResult UGirlSaviorExpeditionCatalog::IsDataValid(FDataValidationContext& Context) const
{
    TArray<FName> ListedMissionIds;
    TArray<FText> Errors;
    InspectMissionIds(ListedMissionIds, Errors);
    for (const FText& Error : Errors)
    {
        Context.AddError(Error);
    }
    FText RegionError;
    if (!ValidateRegions(RegionError))
    {
        Context.AddError(RegionError);
        return EDataValidationResult::Invalid;
    }
    bool bValid = Errors.IsEmpty();
    if (!RouteSize.IsValid())
    {
        Context.AddError(LOCTEXT("InvalidRouteSize", "Проверьте начальный размер, общий предел и отношение длин вылазок."));
        bValid = false;
    }
    if (!ValidateTypeProfiles(RegionError))
    {
        Context.AddError(RegionError);
        bValid = false;
    }
    for (const UGirlSaviorExpeditionDefinition* Expedition : Expeditions)
    {
        if (!IsValid(Expedition))
        {
            continue;
        }
        if (Expedition->LaunchPolicy.Policy != EGirlSaviorExpeditionLaunchPolicy::Authored)
        {
            const auto* Modules = Expedition->LaunchPolicy.Generation.Get();
            const auto Mode = Expedition->Mode;
            // A single-level range resolves the largest compatible size.
            if (!Modules || !Modules->TableSettings.ResolveRoomCount(RouteSize, Mode, false, 1, 1)
                || (Mode == EGirlSaviorExpeditionMode::WeaponSearch && !Modules->ReplaySettings.ResolveRoomCount(RouteSize, Mode, true, 1, 1)))
            {
                Context.AddError(FText::Format(LOCTEXT("NoRouteSize", "Нет допустимого размера карты для {0}."),
                    FText::FromName(Expedition->MissionId)));
                bValid = false;
            }
        }
        if (!ValidateMissionRegions(*Expedition, RegionError))
        {
            Context.AddError(RegionError);
            bValid = false;
        }
        else if (Expedition->Mode == EGirlSaviorExpeditionMode::Reconnaissance
            && Expedition->IsDataValid(Context) == EDataValidationResult::Invalid)
        {
            bValid = false;
        }
    }
    return bValid ? EDataValidationResult::Valid : EDataValidationResult::Invalid;
}
#endif

#undef LOCTEXT_NAMESPACE
