#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"

#include "Encounters/GirlSaviorWaveSettings.h"
#include "Expeditions/Puzzles/RunawayKeyLayout.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzleDefinition.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDefinition.h"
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

bool FGirlSaviorExpeditionPuzzleAnchors::IsValidFor(EGirlSaviorExpeditionPuzzleRole Role) const
{
    const auto IsValidAnchor = [](const FTransform& Anchor)
    {
        return Anchor.IsValid() && Anchor.GetScale3D().GetMin() > 0.0;
    };
    if (!IsValidAnchor(PrimaryAction) || !IsValidAnchor(SecondaryAction) || !IsValidAnchor(Cache)
        || PrimaryAction.GetLocation().Equals(SecondaryAction.GetLocation())
        || PrimaryAction.GetLocation().Equals(Cache.GetLocation()) || SecondaryAction.GetLocation().Equals(Cache.GetLocation()))
    {
        return false;
    }
    if (Role == EGirlSaviorExpeditionPuzzleRole::Blocking)
    {
        return !bKeepWorldOrientation && Plates.IsEmpty();
    }
    return Role == EGirlSaviorExpeditionPuzzleRole::Side && IsValidAnchor(Display)
        && Plates.Num() == UGirlSaviorMusicalPlatesDefinition::SymbolCount
        && !Plates.ContainsByPredicate([&IsValidAnchor](const FTransform& Anchor) { return !IsValidAnchor(Anchor); });
}

bool FGirlSaviorExpeditionAssemblyVariant::HasValidPuzzleDefinition() const
{
    const UDataAsset* Definition = PuzzleDefinition.LoadSynchronous();
    FText Reason;
    if (PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Blocking)
    {
        const auto* Door = Cast<UGirlSaviorExpeditionPuzzleDefinition>(Definition);
        using namespace GirlSavior::RunawayKey;
        if (Tier != 1 || !IsValid(Door) || !Door->IsValidDefinition(Reason) || Door->bRunawayKey != (FamilyId == GirlSavior::RunawayKey::FamilyId))
        {
            return false;
        }
        return !Door->bRunawayKey || (TemplateIds.Num() == 1 && TemplateIds.Contains(TEXT("Rescue.Room.MediumStraight"))
            && AllowedYawQuarterTurns.Num() == 1 && AllowedYawQuarterTurns.Contains(0)
            && PuzzleAnchors.PrimaryAction.GetLocation().Equals(Lock + ActionHeight)
            && PuzzleAnchors.SecondaryAction.GetLocation().Equals(Plinth + ActionHeight)
            && PuzzleAnchors.Cache.GetLocation().Equals(Cache));
    }
    if (PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Side)
    {
        const auto* Plates = Cast<UGirlSaviorMusicalPlatesDefinition>(Definition);
        return IsValid(Plates) && Plates->Tier == Tier && Plates->IsValidDefinition(Reason);
    }
    return PuzzleDefinition.IsNull();
}

TArray<FString> UGirlSaviorExpeditionAssemblyCatalog::GetAssemblyMetadataErrors() const
{
    TArray<FString> Errors;
    if (MissionId.IsNone() || ObjectiveId.IsNone() || RegionId.IsNone() || Revision < 1
        || !IsValid(Standard) || !Standard->IsConfigurationValid()
        || !bUseFiniteEncounters || !TableSettings.IsValid() || Templates.IsEmpty() || Variants.IsEmpty()
        || (Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch && !ReplaySettings.IsValid()))
    {
        Errors.Add(TEXT("A Table catalog requires valid mission, objective, region, revision, connection standard, generation settings, templates and variants."));
        return Errors;
    }

    if (Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch
        ? RequiredWeaponEncounterIds.Num() != 1 || RequiredWeaponEncounterIds[0].IsNone()
        : !RequiredWeaponEncounterIds.IsEmpty())
    {
        Errors.Add(TEXT("Only a weapon location must bind exactly one required encounter."));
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
        const bool bPuzzle = Variant.PuzzleRole != EGirlSaviorExpeditionPuzzleRole::None;
        if (Variant.VariantId.IsNone() || Variant.FamilyId.IsNone() || VariantIds.Contains(Variant.VariantId)
            || Variant.TemplateIds.IsEmpty() || Variant.Tier < 1 || Variant.Tier > 3 || Variant.UsableApproaches < 0
            || Variant.MinimumUsableApproaches < 0 || Variant.RoomCapacity < 0 || Variant.ApproachCapacity < 0
            || Variant.ClosedGateApproaches < 0 || Variant.ClosedGateApproaches > Variant.UsableApproaches
            || Variant.TemplateIds.ContainsByPredicate([&TemplateIds](FName Id) { return !TemplateIds.Contains(Id); })
            || Variant.AllowedYawQuarterTurns.ContainsByPredicate([](int32 Turn) { return Turn < 0 || Turn > 3; })
            || (Variant.bFiniteEncounter && (!bUseFiniteEncounters
                || Variant.Type != EGirlSaviorExpeditionRoomContentType::Ordinary
                || Variant.WaveProfile.IsNull() || !Variant.ActiveRescueWaveProfile.IsNull()
                || Variant.RoomCapacity < 1 || Variant.ApproachCapacity < 1 || Variant.UsableApproaches < 1
                || Variant.bMissionTarget || Variant.bBoss))
            || (Variant.Type == EGirlSaviorExpeditionRoomContentType::Puzzle) != bPuzzle
            || (bPuzzle && (Variant.PuzzleDefinition.IsNull() || Variant.PuzzleId.IsNone() || Variant.PuzzleCacheId.IsNone()
                || Variant.WaveMode != EGirlSaviorExpeditionWaveMode::Authored || !Variant.WaveProfile.IsNull()
                || !Variant.ActiveRescueWaveProfile.IsNull() || !Variant.PursuingThreatIds.IsEmpty()
                || Variant.bHeavy || Variant.bMissionTarget || Variant.bBoss || Variant.bContainsExtraElite || Variant.bContainsTrap
                || !Variant.PuzzleAnchors.IsValidFor(Variant.PuzzleRole)))
            || (!bPuzzle && (!Variant.PuzzleDefinition.IsNull() || !Variant.PuzzleId.IsNone() || !Variant.PuzzleCacheId.IsNone())))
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
        if (!Variant.HasValidPuzzleDefinition())
        {
            Errors.Add(FString::Printf(TEXT("Variant %s has an incompatible or unavailable puzzle definition."), *Variant.VariantId.ToString()));
        }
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
