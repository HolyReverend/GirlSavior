#include "Expeditions/GirlSaviorExpeditionCatalog.h"

#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Support/GirlSaviorSupportValidation.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionCatalog"

using GirlSavior::SupportValidation::Fail;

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
    return Errors.IsEmpty() ? EDataValidationResult::Valid : EDataValidationResult::Invalid;
}
#endif

#undef LOCTEXT_NAMESPACE
