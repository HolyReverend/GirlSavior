#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"

#include "Encounters/GirlSaviorWaveSettings.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyGraph.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Misc/PackageName.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

namespace
{
bool HasUniformMetadata(const FGirlSaviorExpeditionAssemblyTemplate& Entry,
    const AGirlSaviorExpeditionRoomModule& Defaults)
{
    if (Entry.TemplateId != Defaults.TemplateId || Entry.FootprintInGridSteps != Defaults.FootprintInGridSteps
        || Entry.AllowedYawQuarterTurns != Defaults.AllowedYawQuarterTurns || Entry.Openings.Num() != Defaults.Openings.Num()
        || Entry.AllowedActiveOpeningSets.Num() != Defaults.AllowedActiveOpeningSets.Num())
    {
        return false;
    }
    for (int32 Index = 0; Index < Entry.Openings.Num(); ++Index)
    {
        const auto& Opening = Entry.Openings[Index];
        const auto& Actual = Defaults.Openings[Index];
        if (Opening.OpeningId != Actual.OpeningId || Opening.Side != Actual.Side || Opening.FormatId != Actual.FormatId
            || Opening.AllowedInserts != Actual.AllowedInserts || Opening.bAllowsEntry != Actual.bAllowsEntry
            || Opening.bAllowsExit != Actual.bAllowsExit || !Opening.EntryTransformLocal.Equals(Actual.EntryTransformLocal))
        {
            return false;
        }
    }
    for (int32 Index = 0; Index < Entry.AllowedActiveOpeningSets.Num(); ++Index)
    {
        if (Entry.AllowedActiveOpeningSets[Index].OpeningIds != Defaults.AllowedActiveOpeningSets[Index].OpeningIds)
        {
            return false;
        }
    }
    return true;
}
}

TArray<FString> UGirlSaviorExpeditionAssemblyCatalog::GetAssemblyMetadataErrors() const
{
    TArray<FString> Errors;
    if (MissionId.IsNone() || ObjectiveId.IsNone() || RegionId.IsNone() || Revision < 1
        || !IsValid(Standard) || !Standard->IsConfigurationValid()
        || Shapes.IsEmpty() || Templates.IsEmpty() || Variants.IsEmpty())
    {
        Errors.Add(TEXT("Catalog requires mission, objective, region, revision, connection standard, shapes, templates and variants."));
        return Errors;
    }

    TSet<FName> ShapeIds;
    for (const auto& Shape : Shapes)
    {
        FName SlotId;
        FString Reason;
        if (ShapeIds.Contains(Shape.ShapeId)
            || !GirlSavior::ExpeditionAssembly::ValidateAssemblyGraph(Shape, Profile, ObjectiveId, SlotId, Reason,
                RequiredWeaponEncounterIds))
        {
            Errors.Add(FString::Printf(TEXT("Shape %s (%s): %s"), *Shape.ShapeId.ToString(), *SlotId.ToString(),
                Reason.IsEmpty() ? TEXT("Duplicate shape ID.") : *Reason));
        }
        ShapeIds.Add(Shape.ShapeId);
    }

    TSet<FName> TemplateIds;
    for (const auto& Entry : Templates)
    {
        if (Entry.TemplateId.IsNone() || TemplateIds.Contains(Entry.TemplateId) || Entry.RegionId.IsNone()
            || Entry.AllowedYawQuarterTurns.IsEmpty()
            || Entry.AllowedYawQuarterTurns.ContainsByPredicate([](int32 Turn) { return Turn < 0 || Turn > 3; })
            || Entry.Openings.IsEmpty() || Entry.AllowedActiveOpeningSets.IsEmpty())
        {
            Errors.Add(FString::Printf(TEXT("Invalid or duplicate template %s."), *Entry.TemplateId.ToString()));
        }
        TemplateIds.Add(Entry.TemplateId);
        TSet<FName> OpeningIds;
        TSet<EGirlSaviorRoomSide> OpeningSides;
        for (const auto& Opening : Entry.Openings)
        {
            FGirlSaviorRoomOpeningGeometry Geometry;
            if (Opening.OpeningId.IsNone() || OpeningIds.Contains(Opening.OpeningId) || OpeningSides.Contains(Opening.Side)
                || Opening.AllowedInserts.IsEmpty()
                || !GirlSavior::RoomConnection::TryResolveOpeningGeometry(Entry.FootprintInGridSteps, FIntPoint::ZeroValue,
                    0, Opening, *Standard, Geometry)
                || (Opening.bAllowsEntry && !GirlSavior::RoomConnection::IsEntryMarkerValid(Opening, Entry.FootprintInGridSteps, *Standard)))
            {
                Errors.Add(FString::Printf(TEXT("Invalid opening %s/%s."), *Entry.TemplateId.ToString(), *Opening.OpeningId.ToString()));
            }
            OpeningIds.Add(Opening.OpeningId);
            OpeningSides.Add(Opening.Side);
        }
        for (const auto& Set : Entry.AllowedActiveOpeningSets)
        {
            if (TSet<FName>(Set.OpeningIds).Num() != Set.OpeningIds.Num()
                || Set.OpeningIds.ContainsByPredicate([&OpeningIds](FName OpeningId) { return !OpeningIds.Contains(OpeningId); }))
            {
                Errors.Add(FString::Printf(TEXT("Invalid opening set in template %s."), *Entry.TemplateId.ToString()));
            }
        }
    }

    TSet<FName> VariantIds;
    for (const auto& Variant : Variants)
    {
        if (Variant.VariantId.IsNone() || Variant.FamilyId.IsNone() || VariantIds.Contains(Variant.VariantId)
            || Variant.TemplateIds.IsEmpty() || Variant.Tier < 1 || Variant.Tier > 3 || Variant.UsableApproaches < 0
            || Variant.MinimumUsableApproaches < 0 || Variant.RoomCapacity < 0 || Variant.ApproachCapacity < 0
            || Variant.ClosedGateApproaches < 0 || Variant.ClosedGateApproaches > Variant.UsableApproaches
            || Variant.TemplateIds.ContainsByPredicate([&TemplateIds](FName Id) { return !TemplateIds.Contains(Id); })
            || Variant.AllowedYawQuarterTurns.ContainsByPredicate([](int32 Turn) { return Turn < 0 || Turn > 3; }))
        {
            Errors.Add(FString::Printf(TEXT("Invalid or duplicate variant %s."), *Variant.VariantId.ToString()));
        }
        VariantIds.Add(Variant.VariantId);
    }
    return Errors;
}

TArray<FString> UGirlSaviorExpeditionAssemblyCatalog::GetAssemblyValidationErrors() const
{
    TArray<FString> Errors = GetAssemblyMetadataErrors();
    if (DestinationMap.IsNull() || !FPackageName::DoesPackageExist(DestinationMap.ToSoftObjectPath().GetLongPackageName()))
    {
        Errors.Add(TEXT("Generated destination map is unavailable."));
    }
    if (!FallbackDefinition.IsNull())
    {
        const auto* Fallback = FallbackDefinition.LoadSynchronous();
        if (!Fallback || Fallback->MissionId != MissionId || Fallback->DestinationMap.IsNull()
            || Fallback->DestinationMap == DestinationMap
            || !FPackageName::DoesPackageExist(Fallback->DestinationMap.ToSoftObjectPath().GetLongPackageName())
            || (Profile == EGirlSaviorExpeditionSelectionProfile::Rescue
                && (Fallback->Mode != EGirlSaviorExpeditionMode::HeroineRescue || Fallback->RescuedHeroineId != ObjectiveId)))
        {
            Errors.Add(TEXT("Fallback must be an available authored definition for the same mission and objective."));
        }
    }
    for (const auto& Entry : Templates)
    {
        const auto* Class = Entry.ModuleClass.LoadSynchronous();
        const auto* Defaults = Class ? Class->GetDefaultObject<AGirlSaviorExpeditionRoomModule>() : nullptr;
        if (!Defaults || !HasUniformMetadata(Entry, *Defaults))
        {
            Errors.Add(FString::Printf(TEXT("Template %s does not match the saved module class %s."),
                *Entry.TemplateId.ToString(), *Entry.ModuleClass.ToString()));
        }
    }
    for (const auto& Variant : Variants)
    {
        if (Variant.WaveProfile.IsNull() && (Variant.WaveMode != EGirlSaviorExpeditionWaveMode::Authored
            || Variant.Type == EGirlSaviorExpeditionRoomContentType::Ordinary))
        {
            Errors.Add(FString::Printf(TEXT("Wave-enabled variant %s needs an authored wave profile."), *Variant.VariantId.ToString()));
        }
        for (const auto* Reference : { &Variant.WaveProfile, &Variant.ActiveRescueWaveProfile })
        {
            const auto* ProfileAsset = Reference->LoadSynchronous();
            if (!Reference->IsNull() && (!ProfileAsset || !ProfileAsset->IsConfigurationValid()))
            {
                Errors.Add(FString::Printf(TEXT("Variant %s has an invalid or unavailable wave profile."), *Variant.VariantId.ToString()));
            }
        }
    }
    return Errors;
}

#if WITH_EDITOR
EDataValidationResult UGirlSaviorExpeditionAssemblyCatalog::IsDataValid(FDataValidationContext& Context) const
{
    const auto Errors = GetAssemblyValidationErrors();
    for (const FString& Error : Errors)
    {
        Context.AddError(FText::FromString(Error));
    }
    return CombineDataValidationResults(Super::IsDataValid(Context), Errors.IsEmpty()
        ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
