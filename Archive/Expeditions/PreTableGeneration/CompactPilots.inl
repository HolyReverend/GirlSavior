void AddReserveSection(FTableRecipe& Recipe, TConstArrayView<FGirlSaviorRuntimeExpeditionSlotRule> Section,
    const TCHAR* Directions, FName Previous = NAME_None, FName Next = NAME_None)
{
    const auto AddDirection = [&](FName From, FName To, TCHAR Heading)
    {
        FIntPoint Direction;
        switch (Heading)
        {
        case TEXT('E'): Direction = FIntPoint(1, 0); break;
        case TEXT('N'): Direction = FIntPoint(0, 1); break;
        case TEXT('W'): Direction = FIntPoint(-1, 0); break;
        default: Direction = FIntPoint(0, -1); break;
        }
        Recipe.ReserveDirections.FindOrAdd(From).Add(To, Direction);
    };
    for (const auto& Rule : Section)
    {
        if (!Previous.IsNone())
        {
            AddDirection(Previous, Rule.RoomId, *Directions++);
        }
        Previous = Rule.RoomId;
    }
    if (!Next.IsNone())
    {
        AddDirection(Previous, Next, *Directions++);
    }
    check(*Directions == 0);
}

enum class ECompactPocket : uint8 { None, Quiet, Puzzle };

FTableRecipe MakeLioraRecipe(int32 RequestedPathLength, ECompactPocket PocketKind, bool bTrySmallerPassage)
{
    FTableRecipe Recipe;
    auto& Profile = Recipe.Profile;
    const bool bBlocking = RequestedPathLength == 12;
    const bool bPocket = PocketKind != ECompactPocket::None;
    const bool bPuzzlePocket = PocketKind == ECompactPocket::Puzzle;
    Profile.ProfileId = LioraProfileId;
    Profile.Revision = CompactRevision;
    Profile.Mode = EMode::HeroineRescue;
    Profile.PrimaryPathRoomCount = bBlocking ? 18 : 17;
    Profile.AlternatePathRoomCount = Profile.PrimaryPathRoomCount;
    Profile.Size.CompatibleRoomCounts = { Profile.PrimaryPathRoomCount + 3 + int32(bPocket) };
    Profile.Milestones = GetLioraMilestones();
    const auto AddLiora = [&Recipe](auto& Section, FName SlotId, const TCHAR* Role, const TCHAR* Variant,
        FName ObjectiveId = NAME_None, bool bSkip = false) -> FSlotRecipe&
    {
        return AddSlot(Recipe, Section, SlotId, FName(Role), AppendName(TEXT("Rescue.Liora.Variant."), Variant), ObjectiveId, bSkip);
    };
    const auto AddTransition = [&Recipe, &AddLiora, bTrySmallerPassage](auto& Section, int32 Index, bool bSkip = true)
    {
        const FName RoomId(*FString::Printf(TEXT("SmallRooms34.Transition.%02d"), Index));
        // Keep a full-size quiet neighbor for the early-return hearth.
        if (Index == 3 || (Index == 2 && !bTrySmallerPassage))
        {
            AddSlot(Recipe, Section, RoomId, QuietPassageRole, QuietPassageVariant, NAME_None, bSkip);
        }
        else
        {
            AddLiora(Section, RoomId, TEXT("SmallTransition"), TEXT("SmallTransition"), NAME_None, bSkip);
        }
    };
    AddLiora(Profile.Prefix, TEXT("Supply.Entry"), TEXT("Start"), TEXT("Start"));
    auto& TeachPursuer = AddLiora(Profile.Prefix, TEXT("Rescue.Liora.IntroPursuer"), TEXT("TeachPursuer"), TEXT("TeachPursuer"));
    TeachPursuer.VariantIds.Add(TEXT("RouteVariety33.Liora.Variant.TeachPursuerCorner"));
    TeachPursuer.Slot.TeachingThreatId = TEXT("Pursuer");
    AddTransition(Profile.Prefix, 1);
    AddLiora(Profile.Prefix, TEXT("Rescue.Liora.IntroShooter"), TEXT("TeachShooter"), TEXT("TeachShooter"))
        .Slot.TeachingThreatId = TEXT("Shooter");
    AddTransition(Profile.Prefix, 2);
    AddLiora(Profile.Prefix, TEXT("Rescue.Liora.IntroCharger"), TEXT("TeachCharger"), TEXT("TeachCharger"))
        .Slot.TeachingThreatId = TEXT("Charger");
    AddTransition(Profile.Prefix, 3);
    AddSlot(Recipe, Profile.Prefix, TEXT("Rescue.Liora.EarlyExit"), TEXT("EarlyExit"), EarlyReturnVariant);
    AddTransition(Profile.Prefix, 4);
    AddLiora(Profile.Prefix, TEXT("Rescue.Liora.Fork"), TEXT("Fork"), bBlocking ? TEXT("Fork") : TEXT("WaveFreeFork"));
    if (!bBlocking)
    {
        Recipe.Slots.Last().TemplateIds = { TEXT("Rescue.Room.MediumJunction") };
    }

    const auto AddLeg = [&Recipe, &AddTransition](auto& Section, const TCHAR* Leg, int32 Transition, bool bRisk)
    {
        const FString Id = FString(TEXT("Rescue.Liora.")) + Leg;
        auto& Shooter = AddSlot(Recipe, Section, AppendName(*Id, TEXT("Shooter")), TEXT("RepeatShooter"),
            TEXT("Finite37.Rescue.Liora.Variant.RepeatShooter")).Slot;
        Shooter.bFiniteEncounter = true;
        Shooter.bRiskBranch = bRisk;
        AddTransition(Section, Transition);
        auto& Charger = AddSlot(Recipe, Section, AppendName(*Id, TEXT("Charger")), TEXT("RepeatCharger"),
            TEXT("Finite37.Rescue.Liora.Variant.RepeatCharger")).Slot;
        Charger.bFiniteEncounter = true;
        Charger.bRiskBranch = bRisk;
        Charger.bReinforcedEncounter = bRisk;
    };
    AddLeg(Profile.QuietLeg, TEXT("Quiet"), 6, false);
    AddLeg(Profile.RiskLeg, TEXT("Risk"), 7, true);
    if (bBlocking)
    {
        auto& Blocker = AddSlot(Recipe, Profile.Suffix, LioraBlocker, TEXT("Variable"),
            TEXT("RouteVariety33.Liora.Variant.CapriciousDoorWest"));
        Blocker.VariantIds.Add(TEXT("RouteVariety33.Liora.Variant.CapriciousDoorEast"));
        Blocker.Slot.bAllowsBlockingPuzzle = true;
        Blocker.Slot.bRequiresBlockingPuzzle = true;
        Blocker.Slot.bLateStage = true;
        Blocker.Slot.PuzzleGateConnectionId = LioraPuzzleGate;
        Profile.PuzzleGateRoomSourceId = LioraBlocker;
        Profile.PuzzleGateId = LioraPuzzleGate;
    }
    AddLiora(Profile.Suffix, TEXT("Rescue.Liora.Approach"), TEXT("QuietApproach"),
        bBlocking ? TEXT("QuietApproach") : TEXT("WaveFreeQuietApproach"), NAME_None, true);
    if (!bBlocking)
    {
        Recipe.Slots.Last().TemplateIds = { TEXT("Rescue.Room.MediumJunction") };
    }
    AddTransition(Profile.Suffix, 5, false);
    AddLiora(Profile.Suffix, TEXT("Supply.Storage"), TEXT("RescueArena"), TEXT("RescueArena"), TEXT("Liora"));
    AddSlot(Recipe, Profile.Suffix, TEXT("Supply.Cache"), TEXT("FinalExit"), FinalReturnVariant);

    if (bPocket)
    {
        TArray<FGirlSaviorRuntimeExpeditionSlotRule> Pocket;
        auto& Row = AddSlot(Recipe, Pocket, LioraPocket, TEXT("Pocket"), bPuzzlePocket
            ? TEXT("Rescue.Liora.Variant.MusicalPlatesI") : TEXT("Rescue.Liora.Variant.PocketQuiet"));
        if (bPuzzlePocket)
        {
            Row.VariantIds.Add(TEXT("Rescue.Liora.Variant.MusicalPlatesIII"));
        }
        Row.TemplateIds = {TEXT("Rescue.Room.MediumEnd")};
        Row.Slot.bAllowsSidePuzzle = true;
        Profile.Pocket = Pocket[0];
        Profile.PocketHostSourceId = Profile.QuietLeg[0].SourceId;
        AddReserveSection(Recipe, Pocket, bPuzzlePocket ? TEXT("E") : TEXT("W"), Profile.QuietLeg[0].RoomId);
    }

    AddReserveSection(Recipe, Profile.Prefix, TEXT("EEENNEENN"));
    AddReserveSection(Recipe, Profile.QuietLeg, bBlocking ? TEXT("NEEE") : bPuzzlePocket ? TEXT("ENNW") : TEXT("WNNE"),
        Profile.Prefix.Last().RoomId, Profile.Suffix[0].RoomId);
    AddReserveSection(Recipe, Profile.RiskLeg, bBlocking ? TEXT("EEEN") : bPuzzlePocket ? TEXT("WNNE") : TEXT("ENNW"),
        Profile.Prefix.Last().RoomId, Profile.Suffix[0].RoomId);
    AddReserveSection(Recipe, Profile.Suffix, bBlocking ? TEXT("EEEE") : TEXT("NNN"));
    return Recipe;
}

FTableRecipe MakeReconRecipe(int32 RequestedPathLength, bool bTrySmallerPassage)
{
    FTableRecipe Recipe;
    auto& Profile = Recipe.Profile;
    Profile.ProfileId = ReconProfileId;
    Profile.Revision = CompactRevision;
    Profile.Mode = EMode::Reconnaissance;
    Profile.PrimaryPathRoomCount = GetCompactCardRoomCounts(RequestedPathLength).PathRooms;
    Profile.Size.CompatibleRoomCounts = {Profile.PrimaryPathRoomCount};
    Profile.Milestones = GetReconMilestones();
    const FName First = Profile.Milestones.OrderedMilestoneSourceIds[0];
    const FName Second = Profile.Milestones.ObjectiveSourceId;
    TArray<FString> Core = {TEXT("Start"), TEXT("Approach"), TEXT("EarlyExit"), TEXT("First"), TEXT("Traverse")};
    for (int32 Index = 1; Index <= RequestedPathLength - 7; ++Index)
    {
        Core.Add(FString::Printf(TEXT("Passage%d"), Index));
    }
    Core.Append({TEXT("Second"), TEXT("FinalExit")});
    const int32 ConnectorCount = Profile.PrimaryPathRoomCount - RequestedPathLength;
    for (int32 Index = 0; Index < Core.Num(); ++Index)
    {
        const FString& Name = Core[Index];
        auto& Section = Index < Core.Num() - 2 ? Profile.Prefix : Profile.Suffix;
        const FName ObjectiveId = Name == TEXT("First") ? First : Name == TEXT("Second") ? Second : NAME_None;
        const bool bPassage = Name.StartsWith(TEXT("Passage"));
        auto& Slot = AddSlot(Recipe, Section, AppendName(ReconPrefix, *Name),
            ObjectiveId.IsNone() ? (bPassage ? FName(TEXT("Passage")) : FName(*Name)) : FName(TEXT("ReconLandmark")),
            Name == TEXT("EarlyExit") ? EarlyReturnVariant : Name == TEXT("FinalExit") ? FinalReturnVariant : NAME_None,
            ObjectiveId, false, ObjectiveId).Slot;
        Slot.bFiniteEncounter = Name == TEXT("Approach") || Name == TEXT("Traverse") || bPassage;
        Slot.bReinforcedEncounter = (RequestedPathLength == 9 && Name == TEXT("Traverse"))
            || (bPassage && Index >= RequestedPathLength - 4 && Index <= RequestedPathLength - 3)
            || (RequestedPathLength <= 11 && bPassage && Index == RequestedPathLength - 5);
        if (Index >= 2 && Index < 2 + ConnectorCount)
        {
            const FName TransitionId(*FString::Printf(TEXT("RoomFormation36.%sJoin.%s.%s"),
                ReconPrefix, *Name, *Core[Index + 1]));
            const bool bSmall = Index < ConnectorCount || (Index == ConnectorCount && bTrySmallerPassage);
            AddSlot(Recipe, Section, TransitionId, bSmall ? FName(TEXT("SmallTransition")) : QuietPassageRole,
                bSmall ? FName(TEXT("RoomFormation36.SmallTransition")) : QuietPassageVariant, NAME_None, Name != TEXT("Traverse"));
        }
    }
    FString PrefixDirections = FString::ChrN(Profile.Prefix.Num() - 1, TEXT('E'));
    if (RequestedPathLength >= 11)
    {
        const int32 TurnAt = Profile.Prefix.IndexOfByPredicate([](const auto& Rule) { return Rule.RoleId == QuietPassageRole; });
        if (TurnAt != INDEX_NONE)
        {
            for (int32 Index = TurnAt; Index < PrefixDirections.Len(); ++Index)
            {
                PrefixDirections[Index] = TEXT('N');
            }
        }
    }
    AddReserveSection(Recipe, Profile.Prefix, *PrefixDirections);
    AddReserveSection(Recipe, Profile.Suffix, RequestedPathLength >= 11 ? TEXT("NN") : TEXT("EE"), Profile.Prefix.Last().RoomId);
    return Recipe;
}
