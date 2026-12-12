#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyGraph.h"

#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionStandard.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
const FName StartRole(TEXT("Start"));
const FName EarlyExitRole(TEXT("EarlyExit"));
const FName FinalExitRole(TEXT("FinalExit"));
const FName TeachPursuerRole(TEXT("TeachPursuer"));
const FName TeachShooterRole(TEXT("TeachShooter"));
const FName TeachChargerRole(TEXT("TeachCharger"));
const FName RepeatShooterRole(TEXT("RepeatShooter"));
const FName RepeatChargerRole(TEXT("RepeatCharger"));
const FName QuietApproachRole(TEXT("QuietApproach"));
const FName RescueArenaRole(TEXT("RescueArena"));
const FName WeaponFindRole(TEXT("WeaponFind"));
const FName WeaponIntroductionRole(TEXT("WeaponIntroduction"));
const FName RequiredEncounterRole(TEXT("RequiredEncounter"));
const FName HuntTargetRole(TEXT("HuntTarget"));
const FName ReconLandmarkRole(TEXT("ReconLandmark"));
const FName ResourceCacheRole(TEXT("ResourceCache"));
const FName SmallTransitionRole(TEXT("SmallTransition"));

bool UsesWeaponEncounterGate(const FGirlSaviorExpeditionAssemblyShape& Shape, EGirlSaviorExpeditionSelectionProfile Profile)
{
    return Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch
        && Shape.Slots.ContainsByPredicate([](const auto& Slot) { return Slot.RoleId == WeaponIntroductionRole; });
}

FIntPoint MakeUndirectedEdge(int32 FirstSlotIndex, int32 SecondSlotIndex)
{
    return FIntPoint(FMath::Min(FirstSlotIndex, SecondSlotIndex), FMath::Max(FirstSlotIndex, SecondSlotIndex));
}

bool ResolvePathSlotIndices(const TArray<FName>& Path, const TMap<FName, int32>& SlotIndicesById,
    int32 PocketSlotIndex, TArray<int32>& OutPath, FName& OutInvalidSlotId)
{
    for (const FName SlotId : Path)
    {
        const int32* SlotIndex = SlotIndicesById.Find(SlotId);
        if (!SlotIndex || *SlotIndex == PocketSlotIndex || OutPath.Contains(*SlotIndex))
        {
            OutInvalidSlotId = SlotId;
            return false;
        }
        OutPath.Add(*SlotIndex);
    }
    return true;
}

void AddPathEdges(const TArray<int32>& Path, TSet<FIntPoint>& OutEdges)
{
    for (int32 PathIndex = 1; PathIndex < Path.Num(); ++PathIndex)
    {
        OutEdges.Add(MakeUndirectedEdge(Path[PathIndex - 1], Path[PathIndex]));
    }
}

bool ConnectsSlots(const FGirlSaviorExpeditionAssemblyLink& Link, FName First, FName Second)
{
    return (Link.FirstSlotId == First && Link.SecondSlotId == Second)
        || (Link.FirstSlotId == Second && Link.SecondSlotId == First);
}

bool MatchesExpandedPath(const TArray<FName>& CorePath, const TArray<FName>& PhysicalPath,
    const FGirlSaviorExpeditionAssemblyShape& Core, const TMap<FName, FName>& Insertions)
{
    TArray<FName> Expected;
    for (int32 Index = 0; Index < CorePath.Num(); ++Index)
    {
        if (Index > 0)
        {
            const auto* Seam = Core.Links.FindByPredicate([&](const auto& Link)
            {
                return ConnectsSlots(Link, CorePath[Index - 1], CorePath[Index]);
            });
            if (!Seam)
            {
                return false;
            }
            if (const FName* Insertion = Insertions.Find(Seam->ConnectionId))
            {
                Expected.Add(*Insertion);
            }
        }
        Expected.Add(CorePath[Index]);
    }
    return Expected == PhysicalPath;
}

bool IsSmallTransitionVariant(const FGirlSaviorExpeditionAssemblySlot& Slot,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog)
{
    const auto* Variant = Catalog.Variants.FindByPredicate([&](const auto& Entry)
    {
        return Entry.VariantId == Slot.RequiredVariantId;
    });
    if (!Variant || Slot.RequiredVariantId.IsNone() || !IsValid(Catalog.Standard)
        || Slot.MaximumFootprint.X * int64(Catalog.Standard->GridStepCm) != 1200
        || Slot.MaximumFootprint.Y * int64(Catalog.Standard->GridStepCm) != 1200
        || Variant->Type != EGirlSaviorExpeditionRoomContentType::Quiet || Variant->Tier != 1
        || Variant->AllowedSlotRoles.Num() != 1 || Variant->AllowedSlotRoles[0] != SmallTransitionRole
        || Variant->WaveMode != EGirlSaviorExpeditionWaveMode::Authored
        || !Variant->WaveProfile.IsNull() || !Variant->ActiveRescueWaveProfile.IsNull()
        || Variant->PuzzleRole != EGirlSaviorExpeditionPuzzleRole::None || Variant->bContainsTrap
        || Variant->bContainsExtraElite || Variant->bHeavy || Variant->bMissionTarget || Variant->bBoss
        || Variant->bLimitsIncomingPursuit || !Variant->PursuingThreatIds.IsEmpty()
        || Variant->UsableApproaches != 0 || !Variant->RequiredUnlockIds.IsEmpty() || !Variant->RequiredKnownThreatIds.IsEmpty())
    {
        return false;
    }
    for (FName TemplateId : Variant->TemplateIds)
    {
        const auto* Template = Catalog.Templates.FindByPredicate([TemplateId](const auto& Entry)
        {
            return Entry.TemplateId == TemplateId;
        });
        if (!Template || Template->FootprintInGridSteps != Slot.MaximumFootprint || Template->Openings.Num() != 2)
        {
            return false;
        }
    }
    return !Variant->TemplateIds.IsEmpty();
}

bool IsSmallCheckpointApproach(const FGirlSaviorExpeditionAssemblySlot& Slot)
{
    const FName Role = Slot.RoleId;
    return Role == EarlyExitRole || (Slot.ObjectiveId.IsNone()
        && (Role == QuietApproachRole || Role == TEXT("Fork") || Role == TEXT("Merge")
            || Role == TEXT("Passage") || Role == TEXT("Travel") || Role == TEXT("Traverse")));
}
}

bool IsSmallTransitionRole(FName RoleId)
{
    return RoleId == SmallTransitionRole;
}

bool HasValidExpandedRoomCounts(const FGirlSaviorExpeditionAssemblyShape& Shape, bool bHasPocket)
{
    if (Shape.CoreShapeId.IsNone())
    {
        return true;
    }
    const int32 PocketCount = int32(bHasPocket);
    const int32 PocketApproachCount = int32(bHasPocket && !Shape.PocketApproachSlotId.IsNone());
    const int32 ActiveSlotCount = Shape.Slots.Num() - (!bHasPocket && !Shape.PocketSlotId.IsNone()
        ? 1 + int32(!Shape.PocketApproachSlotId.IsNone()) : 0);
    const int32 CoreBranchCount = Shape.AlternatePath.IsEmpty() ? 0 : (Shape.PathLength <= 10 ? 1 : 2);
    const int64 CoreTotal = int64(Shape.PathLength) + CoreBranchCount + PocketCount;
    const int32 PhysicalPathLength = Shape.GetPhysicalPathLength();
    const int32 ActualBranchCount = Shape.AlternatePath.IsEmpty() ? 0 : ActiveSlotCount - PhysicalPathLength - PocketCount;
    if (ActiveSlotCount > FGirlSaviorExpeditionCheckpointRoute::MaxRoomCount
        || (!Shape.AlternatePath.IsEmpty() && (Shape.AlternatePath.Num() != PhysicalPathLength || ActualBranchCount < CoreBranchCount)))
    {
        return false;
    }
    if (Shape.SmallRoomExpansion == EGirlSaviorExpeditionSmallRoomExpansion::TwoTransitionPilot)
    {
        return PhysicalPathLength == int64(Shape.PathLength) + 2 && ActiveSlotCount == CoreTotal + 2
            && PocketApproachCount == 0;
    }
    return Shape.SmallRoomExpansion == EGirlSaviorExpeditionSmallRoomExpansion::Full
        && PhysicalPathLength == (3 * int64(Shape.PathLength) + 1) / 2 && ActiveSlotCount == (3 * CoreTotal + 1) / 2
        && (Shape.AlternatePath.IsEmpty() ? ActiveSlotCount - PhysicalPathLength == PocketCount + PocketApproachCount
                                         : PocketApproachCount == 0);
}

bool ValidateExpandedAssemblyGraph(const FGirlSaviorExpeditionAssemblyShape& Shape,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, FName& OutInvalidSlotId, FString& OutReason)
{
    OutInvalidSlotId = NAME_None;
    OutReason.Reset();
    const auto Fail = [&](FName SlotId, const TCHAR* Reason)
    {
        OutInvalidSlotId = SlotId;
        OutReason = Reason;
        return false;
    };
    const auto* Core = Catalog.Shapes.FindByPredicate([&](const auto& Entry) { return Entry.ShapeId == Shape.CoreShapeId; });
    const bool bUsesLegacyRescueAnchor = Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::Rescue
        && Shape.SmallTransitionCheckpointSlotId.IsNone();
    if (Shape.ShapeId.IsNone() || !Core || !Core->CoreShapeId.IsNone() || Shape.PathLength != Core->PathLength
        || Shape.PocketSlotId != Core->PocketSlotId || Shape.OptionalSupplyRoomId != Core->OptionalSupplyRoomId
        || Shape.AlternatePath.IsEmpty() != Core->AlternatePath.IsEmpty()
        || !HasValidExpandedRoomCounts(Shape, !Shape.PocketSlotId.IsNone())
        || (!bUsesLegacyRescueAnchor && Shape.SmallTransitionCheckpointSlotId.IsNone())
        || (!Shape.PocketApproachSlotId.IsNone() && (!Shape.AlternatePath.IsEmpty() || Shape.PocketSlotId.IsNone())))
    {
        return Fail(NAME_None, TEXT("Expanded route needs a matching core shape, pocket and physical room counts."));
    }
    TMap<FName, const FGirlSaviorExpeditionAssemblySlot*> Slots;
    for (const auto& Slot : Shape.Slots)
    {
        if (Slot.SlotId.IsNone() || Slots.Contains(Slot.SlotId))
        {
            return Fail(Slot.SlotId, TEXT("Expanded route contains a missing or duplicate slot ID."));
        }
        Slots.Add(Slot.SlotId, &Slot);
    }
    const FGirlSaviorExpeditionAssemblySlot* QuietApproach = nullptr;
    const FGirlSaviorExpeditionAssemblySlot* RescueArena = nullptr;
    for (const auto& CoreSlot : Core->Slots)
    {
        const auto* Slot = Slots.FindRef(CoreSlot.SlotId);
        if (!Slot)
        {
            return Fail(CoreSlot.SlotId, TEXT("Expanded route omitted a core slot."));
        }
        auto Projected = *Slot;
        Projected.GridCenter = CoreSlot.GridCenter;
        if (bUsesLegacyRescueAnchor)
        {
            if (Slot->RoleId == QuietApproachRole && Slot->bSkipEntryCheckpoint)
            {
                QuietApproach = Slot;
                Projected.bSkipEntryCheckpoint = CoreSlot.bSkipEntryCheckpoint;
            }
            if (Slot->RoleId == RescueArenaRole)
            {
                RescueArena = Slot;
            }
        }
        if (!FGirlSaviorExpeditionAssemblySlot::StaticStruct()->CompareScriptStruct(&Projected, &CoreSlot, 0))
        {
            return Fail(Slot->SlotId, TEXT("Expanded route changed core room roles, content rules or entry policy."));
        }
    }
    TSet<FName> LinkIds;
    for (const auto& Link : Shape.Links)
    {
        if (Link.ConnectionId.IsNone() || LinkIds.Contains(Link.ConnectionId) || Link.FirstSlotId == Link.SecondSlotId
            || !Slots.Contains(Link.FirstSlotId) || !Slots.Contains(Link.SecondSlotId))
        {
            return Fail(Link.ConnectionId, TEXT("Expanded route contains an invalid or duplicate seam."));
        }
        LinkIds.Add(Link.ConnectionId);
    }
    TSet<FName> UsedLinks;
    TSet<FName> UsedInsertions;
    TMap<FName, FName> InsertionsByCoreLink;
    FName FoundPocketApproach;
    bool bHasSelectedCheckpoint = false;
    for (const auto& CoreLink : Core->Links)
    {
        const auto* First = Shape.Links.FindByPredicate([&](const auto& Link) { return Link.ConnectionId == CoreLink.ConnectionId; });
        if (!First || UsedLinks.Contains(First->ConnectionId) || First->InsertKind != CoreLink.InsertKind
            || First->GetGatePurpose() != CoreLink.GetGatePurpose())
        {
            return Fail(CoreLink.ConnectionId, TEXT("Expanded route changed or omitted a core seam."));
        }
        UsedLinks.Add(First->ConnectionId);
        if (ConnectsSlots(*First, CoreLink.FirstSlotId, CoreLink.SecondSlotId))
        {
            continue;
        }
        const FName InsertionId = First->SecondSlotId;
        const auto* Insertion = Slots.FindRef(InsertionId);
        const auto* Tail = Shape.Links.FindByPredicate([&](const auto& Link)
        {
            return ConnectsSlots(Link, InsertionId, CoreLink.SecondSlotId);
        });
        const bool bReservedPuzzleGate = Core->Slots.ContainsByPredicate([&](const auto& Slot)
        {
            return Slot.PuzzleGateConnectionId == CoreLink.ConnectionId;
        });
        if (First->FirstSlotId != CoreLink.FirstSlotId || CoreLink.InsertKind != EGirlSaviorRoomInsert::Arch
            || bReservedPuzzleGate || !Insertion || UsedInsertions.Contains(InsertionId)
            || Core->Slots.ContainsByPredicate([&](const auto& Row) { return Row.SlotId == InsertionId; })
            || !Tail || UsedLinks.Contains(Tail->ConnectionId) || Tail->InsertKind != EGirlSaviorRoomInsert::Arch
            || Tail->GetGatePurpose() != EGirlSaviorExpeditionGatePurpose::None)
        {
            return Fail(CoreLink.ConnectionId, TEXT("Only an open core seam can be subdivided by one small connector."));
        }
        const bool bIsSelectedCheckpoint = bUsesLegacyRescueAnchor
            ? QuietApproach && RescueArena && ConnectsSlots(CoreLink, QuietApproach->SlotId, RescueArena->SlotId)
            : InsertionId == Shape.SmallTransitionCheckpointSlotId;
        if (bIsSelectedCheckpoint && (!Shape.PrimaryPath.Contains(InsertionId)
            || (!Shape.AlternatePath.IsEmpty() && !Shape.AlternatePath.Contains(InsertionId))
            || (!bUsesLegacyRescueAnchor && (!IsSmallCheckpointApproach(*Slots.FindChecked(CoreLink.FirstSlotId))
                || !IsSmallCheckpointApproach(*Slots.FindChecked(CoreLink.SecondSlotId))))))
        {
            return Fail(InsertionId, TEXT("The selected small checkpoint needs a compatible approach on the shared route."));
        }
        FGirlSaviorExpeditionAssemblySlot ExpectedInsertion;
        ExpectedInsertion.SlotId = InsertionId;
        ExpectedInsertion.RoleId = SmallTransitionRole;
        ExpectedInsertion.GridCenter = Insertion->GridCenter;
        ExpectedInsertion.MaximumFootprint = Insertion->MaximumFootprint;
        ExpectedInsertion.RequiredVariantId = Insertion->RequiredVariantId;
        ExpectedInsertion.bSkipEntryCheckpoint = !bIsSelectedCheckpoint;
        if (!FGirlSaviorExpeditionAssemblySlot::StaticStruct()->CompareScriptStruct(Insertion, &ExpectedInsertion, 0)
            || !IsSmallTransitionVariant(*Insertion, Catalog))
        {
            return Fail(InsertionId, TEXT("A small transition has incompatible content or entry policy."));
        }
        if (!Core->PocketSlotId.IsNone() && (CoreLink.FirstSlotId == Core->PocketSlotId || CoreLink.SecondSlotId == Core->PocketSlotId))
        {
            FoundPocketApproach = InsertionId;
        }
        bHasSelectedCheckpoint |= bIsSelectedCheckpoint;
        UsedLinks.Add(Tail->ConnectionId);
        UsedInsertions.Add(InsertionId);
        InsertionsByCoreLink.Add(CoreLink.ConnectionId, InsertionId);
    }
    if (!bHasSelectedCheckpoint || UsedLinks.Num() != Shape.Links.Num()
        || Core->Slots.Num() + UsedInsertions.Num() != Shape.Slots.Num()
        || Shape.PocketApproachSlotId != FoundPocketApproach
        || !MatchesExpandedPath(Core->PrimaryPath, Shape.PrimaryPath, *Core, InsertionsByCoreLink)
        || !MatchesExpandedPath(Core->AlternatePath, Shape.AlternatePath, *Core, InsertionsByCoreLink))
    {
        return Fail(NAME_None, TEXT("Expanded paths, side chain and checkpoint must match the admitted core seams."));
    }
    return true;
}

bool ValidateAssemblyGraph(const FGirlSaviorExpeditionAssemblyShape& Shape, EGirlSaviorExpeditionSelectionProfile Profile,
    FName ObjectiveId, FName& OutInvalidSlotId, FString& OutReason, TConstArrayView<FName> RequiredWeaponEncounters)
{
    OutInvalidSlotId = NAME_None;
    OutReason.Reset();
    const auto Fail = [&](FName SlotId, const TCHAR* Reason)
    {
        OutInvalidSlotId = SlotId;
        OutReason = Reason;
        return false;
    };

    const bool bHasAlternate = !Shape.AlternatePath.IsEmpty();
    const bool bHasPocket = !Shape.PocketSlotId.IsNone();
    const bool bLinearWeapon = UsesWeaponEncounterGate(Shape, Profile);
    if (bLinearWeapon && (bHasAlternate || bHasPocket || RequiredWeaponEncounters.Num() != 1
        || Shape.Slots.ContainsByPredicate([](const auto& Slot)
        {
            return Slot.bAllowsSidePuzzle || Slot.bAllowsBlockingPuzzle || Slot.bRequiresBlockingPuzzle
                || !Slot.PuzzleGateConnectionId.IsNone();
        })))
    {
        return Fail(NAME_None, TEXT("A linear weapon search needs one required encounter and no pocket or puzzle."));
    }
    const int32 PathLength = Shape.PathLength;
    if (Shape.ShapeId.IsNone() || PathLength < 9 || PathLength > 12 || Shape.PrimaryPath.Num() != PathLength
        || (bHasAlternate && Shape.AlternatePath.Num() != PathLength))
    {
        return Fail(NAME_None, TEXT("The shape needs an ID and every path must match its advertised length of 9 to 12 rooms."));
    }

    TMap<FName, int32> SlotIndicesById;
    for (int32 SlotIndex = 0; SlotIndex < Shape.Slots.Num(); ++SlotIndex)
    {
        const FGirlSaviorExpeditionAssemblySlot& Slot = Shape.Slots[SlotIndex];
        if (Slot.SlotId.IsNone() || Slot.RoleId.IsNone() || SlotIndicesById.Contains(Slot.SlotId))
        {
            return Fail(Slot.SlotId, TEXT("Each slot needs a unique ID and a role."));
        }
        SlotIndicesById.Add(Slot.SlotId, SlotIndex);
    }
    const int32* AuthoredPocketIndex = SlotIndicesById.Find(Shape.PocketSlotId);
    if (bHasPocket && !AuthoredPocketIndex)
    {
        return Fail(Shape.PocketSlotId, TEXT("The declared pocket has no slot."));
    }
    const int32 PocketSlotIndex = AuthoredPocketIndex ? *AuthoredPocketIndex : INDEX_NONE;

    TArray<int32> PrimaryPath;
    TArray<int32> AlternatePath;
    if (!ResolvePathSlotIndices(Shape.PrimaryPath, SlotIndicesById, PocketSlotIndex, PrimaryPath, OutInvalidSlotId)
        || !ResolvePathSlotIndices(Shape.AlternatePath, SlotIndicesById, PocketSlotIndex, AlternatePath, OutInvalidSlotId))
    {
        OutReason = TEXT("A full path contains a missing or repeated room, or passes through the optional pocket.");
        return false;
    }

    int32 FirstBranchPathIndex = INDEX_NONE;
    int32 MergePathIndex = INDEX_NONE;
    if (bHasAlternate)
    {
        FirstBranchPathIndex = 0;
        while (FirstBranchPathIndex < PathLength && PrimaryPath[FirstBranchPathIndex] == AlternatePath[FirstBranchPathIndex])
        {
            ++FirstBranchPathIndex;
        }
        // Step 14A allows one alternate room at lengths 9–10 and two at lengths 11–12.
        const int32 BranchRoomCount = PathLength <= 10 ? 1 : 2;
        MergePathIndex = FirstBranchPathIndex + BranchRoomCount;
        if (FirstBranchPathIndex == 0 || MergePathIndex >= PathLength)
        {
            return Fail(NAME_None, TEXT("Both branches need a common fork and merge around the required number of branch rooms."));
        }
        for (int32 PathIndex = FirstBranchPathIndex; PathIndex < PathLength; ++PathIndex)
        {
            const int32 AlternateSlotIndex = AlternatePath[PathIndex];
            const bool bInsideBranch = PathIndex < MergePathIndex;
            if ((bInsideBranch && PrimaryPath.Contains(AlternateSlotIndex))
                || (!bInsideBranch && PrimaryPath[PathIndex] != AlternateSlotIndex))
            {
                return Fail(Shape.Slots[AlternateSlotIndex].SlotId,
                    TEXT("The alternate must differ only across one contiguous branch of the required length."));
            }
        }
    }

    TSet<FIntPoint> UnmatchedPathEdges;
    AddPathEdges(PrimaryPath, UnmatchedPathEdges);
    AddPathEdges(AlternatePath, UnmatchedPathEdges);
    TSet<FName> ConnectionIds;
    FIntPoint GateEdge(INDEX_NONE, INDEX_NONE);
    int32 PocketHostSlotIndex = INDEX_NONE;
    for (const FGirlSaviorExpeditionAssemblyLink& Link : Shape.Links)
    {
        const int32* FirstSlotIndex = SlotIndicesById.Find(Link.FirstSlotId);
        const int32* SecondSlotIndex = SlotIndicesById.Find(Link.SecondSlotId);
        if (Link.ConnectionId.IsNone() || ConnectionIds.Contains(Link.ConnectionId))
        {
            return Fail(Link.FirstSlotId, TEXT("Each connection needs a unique ID."));
        }
        if (!FirstSlotIndex || !SecondSlotIndex || *FirstSlotIndex == *SecondSlotIndex)
        {
            return Fail(FirstSlotIndex ? Link.SecondSlotId : Link.FirstSlotId, TEXT("A connection needs two distinct existing slots."));
        }
        const auto GatePurpose = Link.GetGatePurpose();
        if ((Link.InsertKind == EGirlSaviorRoomInsert::Arch && GatePurpose != EGirlSaviorExpeditionGatePurpose::None)
            || (Link.InsertKind == EGirlSaviorRoomInsert::Gate && GatePurpose != EGirlSaviorExpeditionGatePurpose::Objective))
        {
            return Fail(Link.FirstSlotId, TEXT("Catalog links declare objective gates or ordinary arches. Puzzle gates resolve from a slot."));
        }
        ConnectionIds.Add(Link.ConnectionId);

        if (*FirstSlotIndex == PocketSlotIndex || *SecondSlotIndex == PocketSlotIndex)
        {
            if (PocketHostSlotIndex != INDEX_NONE || Link.InsertKind != EGirlSaviorRoomInsert::Arch)
            {
                return Fail(Shape.PocketSlotId, TEXT("The optional pocket must attach through exactly one open passage."));
            }
            PocketHostSlotIndex = *FirstSlotIndex == PocketSlotIndex ? *SecondSlotIndex : *FirstSlotIndex;
            continue;
        }

        const FIntPoint Edge = MakeUndirectedEdge(*FirstSlotIndex, *SecondSlotIndex);
        if (UnmatchedPathEdges.Remove(Edge) == 0)
        {
            return Fail(Link.FirstSlotId, TEXT("A connection duplicates a path edge or creates an undeclared edge."));
        }
        if (Link.InsertKind == EGirlSaviorRoomInsert::Gate && GateEdge.X == INDEX_NONE)
        {
            GateEdge = Edge;
        }
        else if (Link.InsertKind != EGirlSaviorRoomInsert::Arch)
        {
            return Fail(Link.FirstSlotId, TEXT("Only the single objective gate may close a path connection."));
        }
    }
    if (!UnmatchedPathEdges.IsEmpty())
    {
        return Fail(Shape.Slots[UnmatchedPathEdges.CreateConstIterator()->X].SlotId, TEXT("An authored path is missing a connection."));
    }
    if (bHasPocket && PocketHostSlotIndex == INDEX_NONE)
    {
        return Fail(Shape.PocketSlotId, TEXT("The optional pocket is disconnected."));
    }

    const auto FindGateEntry = [&](const TArray<int32>& Path) -> int32
    {
        for (int32 PathIndex = 1; PathIndex < Path.Num(); ++PathIndex)
        {
            if (MakeUndirectedEdge(Path[PathIndex - 1], Path[PathIndex]) == GateEdge)
            {
                return PathIndex;
            }
        }
        return INDEX_NONE;
    };

    // The exact union of two simple paths and a leaf leaves no shortcuts. When the
    // same gate closes both paths, the entry component remains connected by arches.
    const int32 GateEntryPathIndex = FindGateEntry(PrimaryPath);
    if (GateEntryPathIndex == INDEX_NONE || (bHasAlternate && FindGateEntry(AlternatePath) != GateEntryPathIndex))
    {
        return Fail(NAME_None, TEXT("Both full paths must use the same objective gate on a shared edge."));
    }

    int32 EarlyExitPathIndex = INDEX_NONE;
    TSet<FName> ObjectiveIds;
    for (int32 SlotIndex = 0; SlotIndex < Shape.Slots.Num(); ++SlotIndex)
    {
        const FGirlSaviorExpeditionAssemblySlot& Slot = Shape.Slots[SlotIndex];
        const int32 PrimaryPathIndex = PrimaryPath.Find(SlotIndex);
        const int32 AlternatePathIndex = AlternatePath.Find(SlotIndex);
        const bool bOnSharedPath = PrimaryPathIndex != INDEX_NONE && (!bHasAlternate || AlternatePathIndex == PrimaryPathIndex);
        if (bLinearWeapon && ((Slot.RoleId == WeaponFindRole && PrimaryPathIndex != GateEntryPathIndex)
            || (Slot.RoleId == WeaponIntroductionRole && PrimaryPathIndex != 1)))
        {
            return Fail(Slot.SlotId, TEXT("The weapon introduction must follow the start, and the find must follow the gate."));
        }
        if (PrimaryPathIndex == INDEX_NONE && AlternatePathIndex == INDEX_NONE && SlotIndex != PocketSlotIndex)
        {
            return Fail(Slot.SlotId, TEXT("A slot lies outside both paths and the declared pocket."));
        }
        if ((Slot.RoleId == StartRole && PrimaryPathIndex != 0)
            || (Slot.RoleId == FinalExitRole && PrimaryPathIndex != PathLength - 1))
        {
            return Fail(Slot.SlotId, TEXT("The start and final exit roles are reserved for the path endpoints."));
        }
        if (Slot.RoleId == EarlyExitRole)
        {
            if (!bOnSharedPath || EarlyExitPathIndex != INDEX_NONE || PrimaryPathIndex >= GateEntryPathIndex
                || (bHasAlternate && PrimaryPathIndex >= FirstBranchPathIndex))
            {
                return Fail(Slot.SlotId, TEXT("The single early exit must be shared, before the branch and the objective gate."));
            }
            EarlyExitPathIndex = PrimaryPathIndex;
        }
        if (!Slot.ObjectiveId.IsNone())
        {
            const bool bLinearWeaponFind = bLinearWeapon && Slot.RoleId == WeaponFindRole
                && PrimaryPathIndex == GateEntryPathIndex;
            if (!bOnSharedPath || (PrimaryPathIndex >= GateEntryPathIndex && !bLinearWeaponFind) || PrimaryPathIndex == 0
                || ObjectiveIds.Contains(Slot.ObjectiveId))
            {
                return Fail(Slot.SlotId, TEXT("Each distinct objective must be on both paths after the start and before the gate."));
            }
            ObjectiveIds.Add(Slot.ObjectiveId);
        }
        if (Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch && Slot.RoleId == RequiredEncounterRole
            && (!bOnSharedPath || PrimaryPathIndex >= GateEntryPathIndex))
        {
            return Fail(Slot.SlotId, TEXT("Each required weapon encounter must be shared and reachable with the gate closed."));
        }
    }

    const auto PrimarySlotAt = [&](int32 PathIndex) -> const FGirlSaviorExpeditionAssemblySlot&
    {
        return Shape.Slots[PrimaryPath[PathIndex]];
    };
    if (PrimarySlotAt(0).RoleId != StartRole || PrimarySlotAt(PathLength - 1).RoleId != FinalExitRole
        || EarlyExitPathIndex == INDEX_NONE)
    {
        return Fail(NAME_None, TEXT("Each path must begin at Start, pass EarlyExit, and end at FinalExit."));
    }

    TArray<int32> ObjectivePathIndices;
    const int32 ObjectiveScanEnd = GateEntryPathIndex + int32(bLinearWeapon);
    for (int32 PathIndex = 1; PathIndex < ObjectiveScanEnd; ++PathIndex)
    {
        const FGirlSaviorExpeditionAssemblySlot& Slot = PrimarySlotAt(PathIndex);
        if (!Slot.ObjectiveId.IsNone()
            && !(Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch && Slot.RoleId == RequiredEncounterRole))
        {
            ObjectivePathIndices.Add(PathIndex);
        }
    }

    TSet<FName> PuzzleGateConnections;
    int32 ReservedBlockingPuzzleCount = 0;
    for (const auto& Slot : Shape.Slots)
    {
        if (Slot.bAllowsSidePuzzle && Slot.SlotId != Shape.PocketSlotId)
        {
            return Fail(Slot.SlotId, TEXT("A side puzzle needs an optional leaf with an open return to its host."));
        }
        if (!Slot.bAllowsBlockingPuzzle && !Slot.bRequiresBlockingPuzzle && Slot.PuzzleGateConnectionId.IsNone())
        {
            continue;
        }
        const int32 ApproachIndex = Shape.PrimaryPath.IndexOfByKey(Slot.SlotId);
        const auto* Link = Shape.Links.FindByPredicate([&Slot](const auto& Connection)
        {
            return Connection.ConnectionId == Slot.PuzzleGateConnectionId;
        });
        if (!Slot.bAllowsBlockingPuzzle || Slot.PuzzleGateConnectionId.IsNone() || !Link
            || Link->InsertKind != EGirlSaviorRoomInsert::Arch
            || ApproachIndex <= EarlyExitPathIndex || ApproachIndex + 1 >= GateEntryPathIndex
            || (bHasAlternate && ApproachIndex < MergePathIndex)
            || ObjectivePathIndices.IsEmpty() || ApproachIndex >= ObjectivePathIndices[0]
            || PuzzleGateConnections.Contains(Slot.PuzzleGateConnectionId))
        {
            return Fail(Slot.SlotId, TEXT("A blocking puzzle needs a unique conditional edge on the shared approach between retreat and the objective."));
        }
        const FName NextSlotId = Shape.PrimaryPath[ApproachIndex + 1];
        // The exact path union and leaf check above make this common suffix a cut.
        // Closing the next edge still leaves both branches and the early exit on the solution side.
        if (!((Link->FirstSlotId == Slot.SlotId && Link->SecondSlotId == NextSlotId)
            || (Link->SecondSlotId == Slot.SlotId && Link->FirstSlotId == NextSlotId)))
        {
            return Fail(Slot.SlotId, TEXT("The puzzle gate must close the forward edge immediately after its solution room."));
        }
        PuzzleGateConnections.Add(Slot.PuzzleGateConnectionId);
        ReservedBlockingPuzzleCount += int32(Slot.bRequiresBlockingPuzzle);
        if (ReservedBlockingPuzzleCount > 1)
        {
            return Fail(Slot.SlotId, TEXT("The route-wide puzzle limit allows only one mandatory blocker."));
        }
    }

    if (Profile == EGirlSaviorExpeditionSelectionProfile::Reconnaissance
        || Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering)
    {
        if (ObjectivePathIndices.Num() != 2)
        {
            return Fail(NAME_None, TEXT("This mission profile requires two distinct objective IDs in path order."));
        }
        const auto& FirstObjective = PrimarySlotAt(ObjectivePathIndices[0]);
        const auto& SecondObjective = PrimarySlotAt(ObjectivePathIndices[1]);
        if (Profile == EGirlSaviorExpeditionSelectionProfile::Reconnaissance)
        {
            if (FirstObjective.RoleId != ReconLandmarkRole || SecondObjective.RoleId != ReconLandmarkRole)
            {
                return Fail(FirstObjective.RoleId != ReconLandmarkRole ? FirstObjective.SlotId : SecondObjective.SlotId,
                    TEXT("Reconnaissance requires two marked reconnaissance landmarks."));
            }
        }
        else if (FirstObjective.RoleId != EarlyExitRole || SecondObjective.RoleId != ResourceCacheRole)
        {
            return Fail(FirstObjective.RoleId != EarlyExitRole ? FirstObjective.SlotId : SecondObjective.SlotId,
                TEXT("Resource gathering requires the early-exit cache followed by a marked resource cache."));
        }
        return true;
    }

    FName ObjectiveRole;
    switch (Profile)
    {
    case EGirlSaviorExpeditionSelectionProfile::Rescue: ObjectiveRole = RescueArenaRole; break;
    case EGirlSaviorExpeditionSelectionProfile::WeaponSearch: ObjectiveRole = WeaponFindRole; break;
    case EGirlSaviorExpeditionSelectionProfile::Hunt: ObjectiveRole = HuntTargetRole; break;
    default: return Fail(NAME_None, TEXT("Unsupported mission profile."));
    }
    if (ObjectivePathIndices.Num() != 1)
    {
        return Fail(NAME_None, TEXT("This mission profile requires one marked target objective."));
    }
    const int32 ObjectivePathIndex = ObjectivePathIndices[0];
    const auto& Objective = PrimarySlotAt(ObjectivePathIndex);
    if (Objective.RoleId != ObjectiveRole || Objective.ObjectiveId != ObjectiveId || ObjectivePathIndex <= EarlyExitPathIndex)
    {
        return Fail(Objective.SlotId, TEXT("The required objective role and exact request target must occur after the early exit."));
    }
    if (Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch)
    {
        if (bLinearWeapon && (PrimarySlotAt(1).RoleId != WeaponIntroductionRole || EarlyExitPathIndex <= 1
            || ObjectivePathIndex != GateEntryPathIndex || GateEntryPathIndex <= EarlyExitPathIndex + 1
            || PrimarySlotAt(GateEntryPathIndex - 1).RoleId != RequiredEncounterRole))
        {
            return Fail(Objective.SlotId, TEXT("The linear weapon gate must lead from the clear room directly to the find."));
        }
        int32 EncounterIndex = 0;
        for (int32 PathIndex = 1; PathIndex < GateEntryPathIndex; ++PathIndex)
        {
            const auto& Slot = PrimarySlotAt(PathIndex);
            if (Slot.RoleId == RequiredEncounterRole)
            {
                if (PathIndex >= ObjectivePathIndex || !RequiredWeaponEncounters.IsValidIndex(EncounterIndex)
                    || Slot.ObjectiveId.IsNone() || Slot.ObjectiveId != RequiredWeaponEncounters[EncounterIndex++])
                {
                    return Fail(Slot.SlotId, TEXT("Required weapon encounters must appear in card order before the find."));
                }
            }
        }
        if (EncounterIndex != RequiredWeaponEncounters.Num())
        {
            return Fail(NAME_None, TEXT("The route omitted a required weapon encounter."));
        }
    }
    if (Profile != EGirlSaviorExpeditionSelectionProfile::Rescue)
    {
        return true;
    }

    if (!bHasAlternate || PathLength < 11 || EarlyExitPathIndex != 4 || FirstBranchPathIndex <= EarlyExitPathIndex + 1
        || ObjectivePathIndex <= MergePathIndex || PrimarySlotAt(ObjectivePathIndex - 1).RoleId != QuietApproachRole)
    {
        return Fail(Objective.SlotId,
            TEXT("Rescue needs the teaching prefix, an early hub before the fork and a shared quiet approach directly before the arena."));
    }
    const FName TeachingRoles[] = {TeachPursuerRole, TeachShooterRole, TeachChargerRole};
    int32 TeachingPathIndex = 1;
    for (const FName TeachingRole : TeachingRoles)
    {
        const auto& Lesson = PrimarySlotAt(TeachingPathIndex++);
        if (Lesson.RoleId != TeachingRole)
        {
            return Fail(Lesson.SlotId, TEXT("Rescue must introduce Pursuer, Shooter and Charger in order before the early exit."));
        }
    }
    for (const TArray<int32>* Path : {&PrimaryPath, &AlternatePath})
    {
        const auto& Shooter = Shape.Slots[(*Path)[FirstBranchPathIndex]];
        const auto& Charger = Shape.Slots[(*Path)[FirstBranchPathIndex + 1]];
        if (Shooter.RoleId != RepeatShooterRole || Charger.RoleId != RepeatChargerRole)
        {
            return Fail(Shooter.RoleId != RepeatShooterRole ? Shooter.SlotId : Charger.SlotId,
                TEXT("Each rescue branch must reinforce Shooter first and Charger second."));
        }
    }
    if (bHasPocket && PrimaryPath.Find(PocketHostSlotIndex) >= ObjectivePathIndex)
    {
        return Fail(Shape.PocketSlotId, TEXT("The rescue pocket must attach before the rescue arena."));
    }
    return true;
}

bool HasGatheringRouteBindings(const FGirlSaviorExpeditionAssemblyShape& Shape, FName EarlyCacheId, FName SharedCacheId)
{
    if (Shape.PrimaryPath.Num() < 3 || Shape.PrimaryPath.Num() != Shape.AlternatePath.Num()
        || !Shape.PocketSlotId.IsNone() || Shape.Slots.ContainsByPredicate([](const auto& Slot)
        {
            return Slot.bAllowsBlockingPuzzle || Slot.bRequiresBlockingPuzzle || Slot.bAllowsSidePuzzle;
        }))
    {
        return false;
    }

    const auto* Early = Shape.Slots.FindByPredicate([](const auto& Slot) { return Slot.RoleId == EarlyExitRole; });
    const auto* Shared = Shape.Slots.FindByPredicate([](const auto& Slot) { return Slot.RoleId == ResourceCacheRole; });
    const auto* Gate = Shape.Links.FindByPredicate([](const auto& Link)
    {
        return Link.GetGatePurpose() == EGirlSaviorExpeditionGatePurpose::Objective;
    });
    const auto& Primary = Shape.PrimaryPath;
    const auto& Alternate = Shape.AlternatePath;
    if (!Early || !Shared || !Gate || Early->ObjectiveId != EarlyCacheId || Shared->ObjectiveId != SharedCacheId
        || Shared->SlotId != Primary[Primary.Num() - 2]
        || !((Gate->FirstSlotId == Shared->SlotId && Gate->SecondSlotId == Primary.Last())
            || (Gate->SecondSlotId == Shared->SlotId && Gate->FirstSlotId == Primary.Last())))
    {
        return false;
    }

    int32 FirstBranch = 0;
    while (FirstBranch < Primary.Num() && Primary[FirstBranch] == Alternate[FirstBranch])
    {
        ++FirstBranch;
    }
    int32 Merge = FirstBranch;
    while (Merge < Primary.Num() && Primary[Merge] != Alternate[Merge])
    {
        ++Merge;
    }
    const int32 EarlyExitIndex = Primary.IndexOfByKey(Early->SlotId);
    if (FirstBranch <= 1 || Merge >= Primary.Num() - 2
        || EarlyExitIndex == INDEX_NONE || EarlyExitIndex >= FirstBranch - 1)
    {
        return false;
    }
    int32 QuietBaseRooms = 0;
    int32 RiskBaseRooms = 0;
    for (int32 Index = FirstBranch; Index < Merge; ++Index)
    {
        const auto* Quiet = Shape.Slots.FindByPredicate([&Primary, Index](const auto& Slot)
            { return Slot.SlotId == Primary[Index]; });
        const auto* Risk = Shape.Slots.FindByPredicate([&Alternate, Index](const auto& Slot)
            { return Slot.SlotId == Alternate[Index]; });
        if (!Quiet || !Risk || Quiet->bRiskBranch || (!IsSmallTransitionRole(Risk->RoleId) && !Risk->bRiskBranch))
        {
            return false;
        }
        QuietBaseRooms += int32(!IsSmallTransitionRole(Quiet->RoleId));
        RiskBaseRooms += int32(!IsSmallTransitionRole(Risk->RoleId));
    }
    const int32 ExpectedBaseBranchRooms = Shape.PathLength <= 10 ? 1 : 2;
    return QuietBaseRooms == ExpectedBaseBranchRooms && RiskBaseRooms == ExpectedBaseBranchRooms;
}

bool CanOpenAssemblyFinalGate(const FGirlSaviorExpeditionAssemblyShape& Shape, EGirlSaviorExpeditionSelectionProfile Profile,
    FName ObjectiveId, const TSet<FName>& CompletedObjectiveIds, TConstArrayView<FName> RequiredWeaponEncounters)
{
    FName InvalidSlot;
    FString Reason;
    if (!ValidateAssemblyGraph(Shape, Profile, ObjectiveId, InvalidSlot, Reason, RequiredWeaponEncounters))
    {
        return false;
    }
    const bool bWeaponEncounterGate = UsesWeaponEncounterGate(Shape, Profile);
    return !Shape.Slots.ContainsByPredicate([&CompletedObjectiveIds, bWeaponEncounterGate](const auto& Slot)
    {
        return !Slot.ObjectiveId.IsNone() && (!bWeaponEncounterGate || Slot.RoleId != WeaponFindRole)
            && !CompletedObjectiveIds.Contains(Slot.ObjectiveId);
    });
}
}
