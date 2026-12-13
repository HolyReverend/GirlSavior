FTableRecipe MakeStandardRecipe(const FRuntimeCardRegistration& Card, int32 CoreRoomCount, bool bTrySmallerPassage)
{
    FTableRecipe Recipe;
    auto& Profile = Recipe.Profile;
    Profile.ProfileId = GetRuntimeProfileId(Card);
    Profile.Revision = CompactRevision;
    Profile.Mode = Card.Mode;
    Profile.Milestones = GetCardMilestones(Card);
    const bool bGathering = Card.Mode == EMode::ResourceGathering;
    const bool bWeapon = Card.Mode == EMode::WeaponSearch;
    const auto Room = [&Card](const TCHAR* Name) { return AppendName(Card.RoomPrefix, Name); };
    const auto Add = [&Recipe, &Room](auto& Section, const TCHAR* Name, FName Role, FName Variant = NAME_None,
        FName Objective = NAME_None, FName Source = NAME_None) -> FSlotRecipe&
    {
        return AddSlot(Recipe, Section, Room(Name), Role, Variant, Objective, false, Source);
    };
    const auto AddConnector = [&Recipe, &Add](auto& Section, int32 Number, bool bSmall)
    {
        const FString Name = FString::Printf(TEXT("Transition.%02d"), Number);
        Add(Section, *Name, bSmall ? FName(TEXT("SmallTransition")) : QuietPassageRole,
            bSmall ? FName(TEXT("RoomFormation36.SmallTransition")) : QuietPassageVariant).Slot.bSkipEntryCheckpoint = true;
        Section.Last().SourceId = AppendName(*Recipe.Slots.Last().Slot.SlotId.ToString(), TEXT(".SkipEntryCheckpoint"));
    };

    const auto& RoomCounts = GetCompactCardRoomCounts(CoreRoomCount);
    Profile.PrimaryPathRoomCount = RoomCounts.PathRooms;
    const int32 ConnectorCount = Profile.PrimaryPathRoomCount - CoreRoomCount;
    if (bGathering)
    {
        const int32 LegCount = RoomCounts.GatheringCoreLegRooms;
        const bool bAddLegPassages = RoomCounts.GatheringMapRooms > Profile.PrimaryPathRoomCount + LegCount;
        const int32 CommonConnectorCount = ConnectorCount - static_cast<int32>(bAddLegPassages);
        const int32 CorePrefixCount = CoreRoomCount - LegCount - 3;
        const FName Early = Profile.Milestones.EarlyExitSourceId;
        const FName Shared = Profile.Milestones.ObjectiveSourceId;
        Profile.AlternatePathRoomCount = Profile.PrimaryPathRoomCount;
        Profile.Size.CompatibleRoomCounts = {RoomCounts.GatheringMapRooms};

        Add(Profile.Prefix, TEXT("Entry"), TEXT("Start"));
        Add(Profile.Prefix, TEXT("Approach"), TEXT("Approach")).Slot.bFiniteEncounter = true;
        auto& ApproachPassage = Add(Profile.Prefix, TEXT("ApproachPassage"), TEXT("ApproachPassage")).Slot;
        ApproachPassage.bFiniteEncounter = FName(Card.Region) == TEXT("Abyss.Start");
        for (int32 Index = 1; Index <= CommonConnectorCount; ++Index)
        {
            AddConnector(Profile.Prefix, Index,
                Index <= CommonConnectorCount - 2 || (Index == CommonConnectorCount - 1 && bTrySmallerPassage));
        }
        if (CorePrefixCount >= 6)
        {
            Add(Profile.Prefix, TEXT("EarlyApproach"), TEXT("EarlyApproach"));
        }
        if (CorePrefixCount == 7)
        {
            Add(Profile.Prefix, TEXT("EarlyPassage"), TEXT("EarlyPassage"));
        }
        Add(Profile.Prefix, TEXT("EarlyHub"), TEXT("EarlyExit"), EarlyReturnVariant, Early, Early);
        Add(Profile.Prefix, TEXT("Fork"), TEXT("Fork"));
        for (int32 Index = 1; Index <= LegCount; ++Index)
        {
            const FString Quiet = FString::Printf(TEXT("Quiet%d"), Index);
            Add(Profile.QuietLeg, *Quiet, FName(*Quiet));
            if (Index == 1 && bAddLegPassages)
            {
                AddConnector(Profile.QuietLeg, ConnectorCount + 1, true);
                AddConnector(Profile.RiskLeg, ConnectorCount + 2, true);
            }
            const FString Risk = FString::Printf(TEXT("Risk%d"), Index);
            auto& Slot = Add(Profile.RiskLeg, *Risk, TEXT("Risk")).Slot;
            Slot.bRiskBranch = true;
            Slot.bLateStage = Index == LegCount;
            Slot.bFiniteEncounter = true;
            Slot.bReinforcedEncounter = true;
        }
        Add(Profile.Suffix, TEXT("Merge"), TEXT("Merge"));
        Add(Profile.Suffix, TEXT("SharedCache"), TEXT("ResourceCache"), NAME_None, Shared, Shared);
        Add(Profile.Suffix, TEXT("Final"), TEXT("FinalExit"), FinalReturnVariant);

        FString PrefixDirections = FString::ChrN(Profile.Prefix.Num() - 1, TEXT('E'));
        for (int32 Index = CommonConnectorCount + 2; Index < PrefixDirections.Len(); ++Index)
        {
            PrefixDirections[Index] = TEXT('N');
        }
        // Both approaches use the same leg length and reunite on the north-east corner.
        AddReserveSection(Recipe, Profile.Prefix, *PrefixDirections);
        AddReserveSection(Recipe, Profile.QuietLeg, !bAddLegPassages ? TEXT("NE") : LegCount == 1 ? TEXT("NEE") : TEXT("NEEE"),
            Profile.Prefix.Last().RoomId, Profile.Suffix[0].RoomId);
        AddReserveSection(Recipe, Profile.RiskLeg, !bAddLegPassages ? TEXT("EN") : LegCount == 1 ? TEXT("EEN") : TEXT("EEEN"),
            Profile.Prefix.Last().RoomId, Profile.Suffix[0].RoomId);
        AddReserveSection(Recipe, Profile.Suffix, TEXT("EE"));
        return Recipe;
    }

    Profile.Size.CompatibleRoomCounts = {Profile.PrimaryPathRoomCount};
    Add(Profile.Prefix, TEXT("Start"), TEXT("Start"));
    Add(Profile.Prefix, bWeapon ? TEXT("Intro") : TEXT("HuntApproach"),
        bWeapon ? TEXT("WeaponIntroduction") : TEXT("HuntApproach")).Slot.bFiniteEncounter = !bWeapon;
    AddConnector(Profile.Prefix, 1, false);
    Add(Profile.Prefix, TEXT("EarlyExit"), TEXT("EarlyExit"), EarlyReturnVariant);

    const int32 PassageCount = CoreRoomCount - 6;
    for (int32 Index = 1; Index <= PassageCount; ++Index)
    {
        const FString Name = FString::Printf(TEXT("Passage%d"), Index);
        auto& Slot = Add(Profile.Prefix, *Name, TEXT("Passage")).Slot;
        Slot.bFiniteEncounter = !(bWeapon && Index == 2);
        Slot.bReinforcedEncounter = !bWeapon && Index == PassageCount;
        if (Index < ConnectorCount)
        {
            AddConnector(Profile.Prefix, Index + 1, Index > 1 || bTrySmallerPassage);
        }
    }
    for (int32 Index = PassageCount + 2; Index <= ConnectorCount; ++Index)
    {
        AddConnector(Profile.Prefix, Index, true);
    }
    if (bWeapon)
    {
        const FName RequiredEncounterId(*Room(TEXT("RequiredEncounter")).ToString().Replace(TEXT(".Generated."), TEXT(".")));
        Add(Profile.Suffix, TEXT("RequiredEncounter"), TEXT("RequiredEncounter"), NAME_None, RequiredEncounterId, RequiredEncounterId);
        Add(Profile.Suffix, TEXT("WeaponFind"), TEXT("WeaponFind"), NAME_None, FName(Card.Objective));
    }
    else
    {
        Add(Profile.Suffix, TEXT("QuietApproach"), TEXT("QuietApproach"));
        Add(Profile.Suffix, TEXT("HuntTarget"), TEXT("HuntTarget"), NAME_None, FName(Card.Objective), FName(Card.Objective));
    }
    Add(Profile.Suffix, TEXT("FinalExit"), TEXT("FinalExit"), FinalReturnVariant);
    FString PrefixDirections = FString::ChrN(Profile.Prefix.Num() - 1, TEXT('E'));
    for (int32 Index = 4; Index < PrefixDirections.Len(); ++Index)
    {
        PrefixDirections[Index] = TEXT('N');
    }
    AddReserveSection(Recipe, Profile.Prefix, *PrefixDirections);
    AddReserveSection(Recipe, Profile.Suffix, TEXT("NNN"), Profile.Prefix.Last().RoomId);
    return Recipe;
}
