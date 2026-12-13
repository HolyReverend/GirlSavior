struct FSearch
{
    const TArray<FSlotCandidates>& Slots;
    const FGirlSaviorExpeditionLaunchBudget& Budget;
    FRandomStream Random;
    FGirlSaviorExpeditionAssemblyDiagnostics& Diagnostics;
    TFunctionRef<bool(const TMap<FName, const FCandidate*>&)> ShouldStopAtPlacement;
    TMap<FName, const FCandidate*> Assigned = {};
    int32 Examined = 0;

    bool FindLayout()
    {
        if (Assigned.Num() == Slots.Num())
        {
            return Algo::AllOf(Slots, [this](const auto& Focus)
            {
                return IsAdmittedWithFinalNeighbors(Focus, *Assigned.FindChecked(Focus.Slot->SlotId), Assigned);
            }) && ShouldStopAtPlacement(Assigned);
        }

        const FSlotCandidates* Best = nullptr;
        TArray<const FCandidate*> Available;
        for (const auto& Focus : Slots)
        {
            if (Assigned.Contains(Focus.Slot->SlotId))
            {
                continue;
            }
            TArray<const FCandidate*> Compatible;
            for (const auto& Candidate : Focus.Candidates)
            {
                if (FitsAssigned(Focus, Candidate, Assigned))
                {
                    Compatible.Add(&Candidate);
                }
            }
            if (!Best || (Focus.bReservesPuzzle && !Best->bReservesPuzzle)
                || (Focus.bReservesPuzzle == Best->bReservesPuzzle && Compatible.Num() < Available.Num()))
            {
                Best = &Focus;
                Available = MoveTemp(Compatible);
            }
        }

        FGirlSaviorExpeditionRoomSlot Eligibility = Best->Eligibility;
        TSet<FName> UsedTemplates;
        for (const auto& Entry : Assigned)
        {
            AddContent(*Entry.Value, Eligibility, UsedTemplates);
        }
        FRandomStream TransitionRandom(0);
        FRandomStream& RoomRandom = IsSmallTransitionRole(Best->Slot->RoleId) ? TransitionRandom : Random;
        while (!Available.IsEmpty() && Examined < MaxPlacementsPerAttempt)
        {
            TArray<FGirlSaviorExpeditionRoomVariant> Options;
            Options.Reserve(Available.Num());
            for (const auto* Candidate : Available)
            {
                Options.Add(Candidate->Content);
            }
            const auto Choice = SelectExpeditionRoom(Budget, Options, Eligibility, UsedTemplates, RoomRandom);
            if (!Choice.IsSet())
            {
                break;
            }
            TArray<int32, TInlineAllocator<4>> Poses;
            for (int32 Index = 0; Index < Available.Num(); ++Index)
            {
                const FCandidate& Candidate = *Available[Index];
                if (Candidate.Room.TemplateId == Choice->TemplateId && Candidate.Room.VariantId == Choice->VariantId)
                {
                    Poses.Add(Index);
                }
            }
            const int32 Index = Poses[RoomRandom.RandHelper(Poses.Num())];
            Assigned.Add(Best->Slot->SlotId, Available[Index]);
            Available.RemoveAt(Index);
            ++Examined;
            ++Diagnostics.ExaminedPlacements;
            if (FindLayout())
            {
                return true;
            }
            Assigned.Remove(Best->Slot->SlotId);
            ++Diagnostics.Backtracks;
        }
        if (Diagnostics.SlotId.IsNone())
        {
            Diagnostics.SlotId = Best->Slot->SlotId;
        }
        return false;
    }
};
