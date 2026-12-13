bool HasVerifiedGatheringFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionLaunch& Launch,
    FString& OutReason)
{
    const auto& Selected = Launch.MissionSpec;
    const auto* Definition = Catalog.FallbackDefinition.LoadSynchronous();
    FText Error;
    if (!Definition || (!Launch.MissionDefinition.IsNull() && FSoftObjectPath(Definition) != Launch.MissionDefinition)
        || !Definition->ValidateDefinition(Error))
    {
        OutReason = TEXT("The Gathering fallback must use the selected authored definition.");
        return false;
    }
    const auto Authored = Definition->MakeSpec();
    if (Authored.Mode != Selected.Mode || Authored.RouteTopology != Selected.RouteTopology
        || Authored.MissionId != Selected.MissionId || Authored.RegionId != Selected.RegionId
        || Authored.DestinationMap != Selected.DestinationMap || Authored.CombatLootProfile != Selected.CombatLootProfile
        || Authored.ResourceGathering.ObjectiveId != Selected.ResourceGathering.ObjectiveId
        || Authored.ResourceGathering.EarlyTargetCacheId != Selected.ResourceGathering.EarlyTargetCacheId
        || Authored.ResourceGathering.SharedTargetCacheId != Selected.ResourceGathering.SharedTargetCacheId
        || Authored.ResourceGathering.ObjectiveAwards != Selected.ResourceGathering.ObjectiveAwards)
    {
        OutReason = TEXT("The Gathering fallback does not match the card, region, objective or rewards.");
        return false;
    }
    const auto* World = Definition->DestinationMap.LoadSynchronous();
    if (!World || !World->PersistentLevel)
    {
        OutReason = TEXT("The authored Gathering map is unavailable.");
        return false;
    }
    const AGirlSaviorCombatEncounter* Encounter = nullptr;
    const AGirlSaviorExpeditionRoute* Route = nullptr;
    for (const AActor* Actor : World->PersistentLevel->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorCombatEncounter>(Actor))
        {
            if (Encounter)
            {
                OutReason = TEXT("The authored Gathering fallback has multiple encounters.");
                return false;
            }
            Encounter = Candidate;
        }
        if (const auto* Candidate = Cast<AGirlSaviorExpeditionRoute>(Actor); Candidate && Candidate->MissionId == Selected.MissionId)
        {
            if (Route)
            {
                OutReason = TEXT("The authored Gathering fallback has multiple matching routes.");
                return false;
            }
            Route = Candidate;
        }
    }
    using EKind = EGirlSaviorExpeditionInteractionKind;
    if (!Route || !Encounter || Encounter->ExpeditionRoute != Route
        || !Route->EarlyExtraction || Route->EarlyExtraction->InteractionKind != EKind::EarlyExtraction
        || !Route->FinalExtraction || Route->FinalExtraction->InteractionKind != EKind::FinalExtraction)
    {
        OutReason = TEXT("The Gathering fallback is missing its encounter, matching route or exits.");
        return false;
    }
    for (const AActor* Actor : World->PersistentLevel->Actors)
    {
        UpdateColdTransform(Actor);
    }
    FGirlSaviorResolvedFixedResourceGatheringRoute Resolved;
    if (!TryResolveFixedResourceGatheringRoute(Authored, *Route, *Encounter, Resolved, Error)
        || !Route->ValidateGatheringPayload(Authored, *Encounter, Resolved, Error))
    {
        OutReason = Error.ToString();
        return false;
    }
    for (const auto* Cache : {Resolved.EarlyCache, Resolved.SharedCache, Resolved.FinalCache})
    {
        TArray<FGirlSaviorMaterialAward> Awards;
        if (!Cache->CacheDefinition->TryValidateAwards(*Authored.CombatLootProfile->MaterialTable, Awards, Error))
        {
            OutReason = Error.ToString();
            return false;
        }
    }
    return true;
}

bool TryUseGatheringFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionLaunch& Launch,
    int32 Seed, int32 Attempts, const FString& GenerationError, bool bAllowFallback, FText& OutError)
{
    FString FallbackError;
    const bool bFallbackReady = bAllowFallback && HasVerifiedGatheringFallback(Catalog, Launch, FallbackError);
    UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
        TEXT("Gathering assembly run=%s mission=%s seed=%d attempts=%d fallback=%d reason=%s fallbackError=%s"),
        *Launch.RunId.ToString(), *Launch.MissionId.ToString(), Seed, Attempts, bFallbackReady, *GenerationError, *FallbackError);
    OutError = bFallbackReady ? FText::GetEmpty()
        : LOCTEXT("AssemblyUnavailable", "Не удалось собрать маршрут вылазки. Попробуйте ещё раз со Стола.");
    return bFallbackReady;
}

bool HasVerifiedWeaponFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionLaunch& Launch)
{
    const auto& Selected = Launch.MissionSpec;
    const auto* Weapon = FindWeaponRegistration(Selected);
    const auto* Definition = Catalog.FallbackDefinition.LoadSynchronous();
    FText Error;
    if (!Weapon || !Definition || FSoftObjectPath(Definition) != Launch.MissionDefinition
        || !Definition->ValidateDefinition(Error))
    {
        return false;
    }
    const auto Authored = Definition->MakeSpec();
    if (FindWeaponRegistration(Authored) != Weapon || Authored.DestinationMap != Selected.DestinationMap
        || Authored.DestinationMap.ToSoftObjectPath().GetLongPackageName() != Weapon->FixedMapPackage
        || Authored.CombatLootProfile != Selected.CombatLootProfile || !IsValid(Authored.CombatLootProfile)
        || !IsValid(Authored.CombatLootProfile->MaterialTable))
    {
        return false;
    }
    const auto* World = Definition->DestinationMap.LoadSynchronous();
    if (!World || !World->PersistentLevel)
    {
        return false;
    }
    const AGirlSaviorCombatEncounter* Encounter = nullptr;
    for (const AActor* Actor : World->PersistentLevel->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorCombatEncounter>(Actor))
        {
            if (Encounter)
            {
                return false;
            }
            Encounter = Candidate;
        }
    }
    const auto* Route = Encounter ? Encounter->ExpeditionRoute.Get() : nullptr;
    if (!Route || Route->GetLevel() != World->PersistentLevel || Route->MissionId != Selected.MissionId
        || Encounter->bWavesEnabled || !IsValid(Encounter->SafeArea)
        || Authored.Rooms.Num() != 3 || Encounter->Rooms.Num() != Authored.Rooms.Num())
    {
        return false;
    }
    using EKind = EGirlSaviorExpeditionInteractionKind;
    const auto ValidPoint = [World](const AGirlSaviorExpeditionInteractionPoint* Point, EKind Kind)
    {
        return IsValid(Point) && Point->GetLevel() == World->PersistentLevel && Point->InteractionKind == Kind
            && IsValid(Point->InteractionVolume) && Point->InteractionVolume->IsQueryCollisionEnabled()
            && Point->InteractionVolume->GetScaledBoxExtent().GetMin() > 0.0;
    };
    if (!ValidPoint(Route->WeaponPickup, EKind::WeaponPickup) || Route->WeaponPickup->SourceId != Weapon->PickupSourceId
        || !ValidPoint(Route->EarlyExtraction, EKind::EarlyExtraction)
        || !ValidPoint(Route->FinalExtraction, EKind::FinalExtraction))
    {
        return false;
    }
    for (const AActor* Actor : World->PersistentLevel->Actors)
    {
        UpdateColdTransform(Actor);
    }
    for (const auto* Point : {Route->EarlyExtraction.Get(), Route->FinalExtraction.Get(), Route->WeaponPickup.Get()})
    {
        if (!Point->InteractionVolume->IsRegistered())
        {
            Point->InteractionVolume->UpdateComponentToWorld();
        }
    }
    TArray<AGirlSaviorCombatRoom*> Rooms;
    for (const auto& Step : Authored.Rooms)
    {
        const auto* const Room = Encounter->Rooms.FindByPredicate([&Step](const auto& Candidate)
        {
            return IsValid(Candidate) && Candidate->RoomId == Step.RoomId;
        });
        if (!Room || !(*Room)->Volume || (*Room)->GetLevel() != World->PersistentLevel)
        {
            return false;
        }
        Rooms.Add(Room->Get());
    }
    const AGirlSaviorCombatDoor* ClearGate = nullptr;
    for (int32 Index = 0; Index < Rooms.Num() - 1; ++Index)
    {
        const auto* From = Rooms[Index];
        const auto* To = Rooms[Index + 1];
        const auto* Forward = From->Neighbors.FindByPredicate([To](const auto& Link) { return Link.Room == To; });
        const auto* Back = To->Neighbors.FindByPredicate([From](const auto& Link) { return Link.Room == From; });
        const auto* Door = Forward ? Forward->Door.Get() : nullptr;
        const bool bClosed = Authored.Rooms[Index].Rule == EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies;
        if (!Forward || !Back || Back->Door.Get() != Door || bClosed != (Index == 1)
            || From->Neighbors.Num() != Index + 1 || (Door && Door->GetLevel() != World->PersistentLevel)
            || (bClosed ? (!Door || Door->bStartsOpen || !IsValid(Door->Bounds)) : (Door && !Door->bStartsOpen)))
        {
            return false;
        }
        if (bClosed)
        {
            ClearGate = Door;
        }
    }
    const auto* RewardRoom = Rooms.Last();
    if (!ClearGate || !GirlSavior::ExpeditionValidation::IsWeaponExitOnOpenApproach(Rooms, 1, *ClearGate,
            Route->EarlyExtraction->InteractionVolume->GetComponentLocation())
        || RewardRoom->Neighbors.Num() != 1
        || !RewardRoom->ContainsPoint(Route->WeaponPickup->GetActorLocation())
        || !RewardRoom->ContainsPoint(Route->FinalExtraction->GetActorLocation()))
    {
        return false;
    }

    using ERole = EGirlSaviorEnemyRole;
    const bool bShotgun = Weapon->WeaponId == TEXT("Shotgun");
    TArray<ERole> ExpectedClear = bShotgun ? TArray<ERole>{ERole::Pursuer, ERole::Pursuer, ERole::Shooter}
        : TArray<ERole>{ERole::Pursuer, ERole::Shooter, ERole::Charger};
    int32 IntroCount = 0;
    TSet<const AGirlSaviorEnemyCharacter*> SeenEnemies;
    for (const AGirlSaviorEnemyCharacter* Enemy : Encounter->PlacedEnemies)
    {
        if (!IsValid(Enemy) || Enemy->GetLevel() != World->PersistentLevel || SeenEnemies.Contains(Enemy)
            || !IsValid(Enemy->Definition) || !Enemy->Definition->IsValidForSpawn()
            || !IsValid(Enemy->FixtureRoomBounds) || !Enemy->IsInFixtureRoom(Enemy->GetActorLocation()))
        {
            return false;
        }
        SeenEnemies.Add(Enemy);
        const auto Role = Enemy->Definition->Role;
        const bool bIntro = Rooms[0]->ContainsPoint(Enemy->GetActorLocation());
        const bool bClear = Rooms[1]->ContainsPoint(Enemy->GetActorLocation());
        if (bIntro == bClear || RewardRoom->ContainsPoint(Enemy->GetActorLocation()))
        {
            return false;
        }
        if (bIntro)
        {
            if (Role != (bShotgun ? ERole::Pursuer : ERole::Shooter) || ++IntroCount != 1)
            {
                return false;
            }
        }
        else
        {
            const int32 RoleIndex = ExpectedClear.IndexOfByKey(Role);
            if (RoleIndex == INDEX_NONE)
            {
                return false;
            }
            ExpectedClear.RemoveAtSwap(RoleIndex);
        }
    }
    int32 FinalCacheCount = 0;
    for (const auto& Cache : Route->LootCaches)
    {
        TArray<FGirlSaviorMaterialAward> Awards;
        if (!ValidPoint(Cache, EKind::LootCache) || !Cache->CacheDefinition
            || !Cache->CacheDefinition->TryValidateAwards(*Authored.CombatLootProfile->MaterialTable, Awards, Error))
        {
            return false;
        }
        if (Cache->CacheId == Weapon->FinalCacheId)
        {
            if (!Cache->bRequiresObjective || Cache->RequiredRoomId != RewardRoom->RoomId
                || !RewardRoom->ContainsPoint(Cache->GetActorLocation()))
            {
                return false;
            }
            ++FinalCacheCount;
        }
    }
    return IntroCount == 1 && ExpectedClear.IsEmpty() && FinalCacheCount == 1;
}

bool TryUseWeaponFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionLaunch& Launch,
    int32 Seed, const FString& GenerationError, bool bAllowFallback, FText& OutError)
{
    const bool bFallbackReady = bAllowFallback && HasVerifiedWeaponFallback(Catalog, Launch);
    UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
        TEXT("Weapon assembly run=%s mission=%s seed=%d fallback=%d reason=%s"),
        *Launch.RunId.ToString(), *Launch.MissionId.ToString(), Seed, bFallbackReady, *GenerationError);
    OutError = bFallbackReady ? FText::GetEmpty()
        : LOCTEXT("WeaponAssemblyUnavailable", "Не удалось собрать маршрут или открыть исходную карту поиска оружия.");
    return bFallbackReady;
}

bool HasVerifiedHuntFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionLaunch& Launch)
{
    const auto* Definition = Catalog.FallbackDefinition.LoadSynchronous();
    FText Error;
    if (!IsSupportedHuntSpec(Launch.MissionSpec) || !Definition || FSoftObjectPath(Definition) != Launch.MissionDefinition
        || !Definition->ValidateDefinition(Error) || Definition->DestinationMap != Launch.MissionSpec.DestinationMap
        || Definition->DestinationMap.ToSoftObjectPath().GetLongPackageName() != HuntFixedPackage)
    {
        return false;
    }

    const auto Authored = Definition->MakeSpec();
    const auto* World = Definition->DestinationMap.LoadSynchronous();
    if (!IsSupportedHuntSpec(Authored) || !World || !World->PersistentLevel)
    {
        return false;
    }
    const ULevel* Level = World->PersistentLevel;
    const AGirlSaviorCombatEncounter* Encounter = nullptr;
    for (const AActor* Actor : Level->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorCombatEncounter>(Actor))
        {
            if (Encounter)
            {
                return false;
            }
            Encounter = Candidate;
        }
        UpdateColdTransform(Actor);
    }
    const auto* Route = Encounter ? Encounter->ExpeditionRoute.Get() : nullptr;
    const auto* Target = Route ? Route->MarkedHuntTarget.Get() : nullptr;
    if (!Route || Route->GetLevel() != Level || Route->MissionId != HuntMissionId
        || !IsValid(Route->UpgradeCatalog) || Route->Campfire || Route->RescuePortal || Route->WeaponPickup
        || !Target || !IsValid(Target->Definition) || Target->GetLevel() != Level
        || Target->Definition->Role != Authored.Hunt.TargetRole || !Target->ActorHasTag(HuntTargetId)
        || !IsValid(Encounter->SafeArea) || Encounter->bWavesEnabled
        || Encounter->Rooms.Num() != Authored.Rooms.Num() || Route->LootCaches.Num() != 2)
    {
        return false;
    }

    const int32 ArenaIndex = Authored.Rooms.IndexOfByPredicate([](const auto& Step)
    {
        return Step.Rule == EGirlSaviorExpeditionRoomRule::DefeatMarkedElite;
    });
    if (ArenaIndex <= 0 || ArenaIndex != Authored.Rooms.Num() - 2)
    {
        return false;
    }
    TArray<AGirlSaviorCombatRoom*> Rooms;
    for (const auto& Step : Authored.Rooms)
    {
        const auto* Room = Encounter->Rooms.FindByPredicate([&Step](const auto& Candidate)
        {
            return IsValid(Candidate) && Candidate->RoomId == Step.RoomId;
        });
        if (!Room || !IsValid((*Room)->Volume) || (*Room)->GetLevel() != Level)
        {
            return false;
        }
        Rooms.Add(Room->Get());
    }
    const auto* ArenaBounds = Target->GetStonebreakerArenaAtAuthoredHome();
    const auto* ArenaVolume = Rooms[ArenaIndex]->Volume.Get();
    if (!ArenaBounds || !Rooms[ArenaIndex]->ContainsPoint(Target->GetActorLocation())
        || !ArenaBounds->GetComponentLocation().Equals(ArenaVolume->GetComponentLocation(), 1.0)
        || !ArenaBounds->GetComponentQuat().Equals(ArenaVolume->GetComponentQuat())
        || !ArenaBounds->GetScaledBoxExtent().Equals(ArenaVolume->GetScaledBoxExtent(), 1.0))
    {
        return false;
    }
    TSet<const AGirlSaviorEnemyCharacter*> PlacedEnemies;
    TSet<EGirlSaviorEnemyRole> PlacedRoles;
    for (const auto& Enemy : Encounter->PlacedEnemies)
    {
        if (!IsValid(Enemy) || Enemy->GetLevel() != Level || PlacedEnemies.Contains(Enemy.Get())
            || !IsValid(Enemy->Definition) || !IsValid(Enemy->FixtureRoomBounds)
            || Enemy->FixtureRoomBounds->GetLevel() != Level || !Enemy->IsInFixtureRoom(Enemy->GetActorLocation())
            || (Enemy.Get() == Target) != Enemy->ActorHasTag(HuntTargetId)
            || (Enemy.Get() != Target && Enemy->Definition->Role == EGirlSaviorEnemyRole::Stonebreaker)
            || !Authored.EnemyRoles.Contains(Enemy->Definition->Role))
        {
            return false;
        }
        const int32 RoomIndex = Rooms.IndexOfByPredicate([&Enemy](const auto* Room)
        {
            return Room->ContainsPoint(Enemy->GetActorLocation());
        });
        if (RoomIndex == INDEX_NONE || RoomIndex == Rooms.Num() - 1)
        {
            return false;
        }
        PlacedEnemies.Add(Enemy.Get());
        PlacedRoles.Add(Enemy->Definition->Role);
    }

    const AGirlSaviorCombatDoor* Gate = nullptr;
    for (int32 Index = 0; Index < Rooms.Num(); ++Index)
    {
        const auto* Current = Rooms[Index];
        if (Current->Neighbors.Num() != int32(Index > 0) + int32(Index + 1 < Rooms.Num()))
        {
            return false;
        }
        if (Index + 1 == Rooms.Num())
        {
            break;
        }
        const auto* Next = Rooms[Index + 1];
        const auto* Forward = Current->Neighbors.FindByPredicate([Next](const auto& Link) { return Link.Room == Next; });
        const auto* Back = Next->Neighbors.FindByPredicate([Current](const auto& Link) { return Link.Room == Current; });
        if (!Forward || !Back || Forward->Door != Back->Door || (Index != ArenaIndex && Forward->Door))
        {
            return false;
        }
        if (Index == ArenaIndex)
        {
            Gate = Forward->Door.Get();
        }
    }
    if (!PlacedEnemies.Contains(Target) || PlacedRoles.Num() != Authored.EnemyRoles.Num()
        || !Gate || Gate->GetLevel() != Level || Gate->bStartsOpen || !IsValid(Gate->Bounds)
        || Gate->Bounds->GetScaledBoxExtent().GetMin() <= 0.0
        || Gate->Bounds->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
    {
        return false;
    }
    // The loaded package has no BeginPlay state. Test the saved closed-door volume directly.
    const auto CrossesClosedGate = [&Gate](const FVector& Start, const FVector& End)
    {
        const auto& Transform = Gate->Bounds->GetComponentTransform();
        const FVector LocalStart = Transform.InverseTransformPositionNoScale(Start);
        const FVector LocalEnd = Transform.InverseTransformPositionNoScale(End);
        const FVector Extent = Gate->Bounds->GetScaledBoxExtent();
        const FBox Box(-Extent, Extent);
        return Box.IsInsideOrOn(LocalStart) || Box.IsInsideOrOn(LocalEnd)
            || FMath::LineBoxIntersection(Box, LocalStart, LocalEnd, LocalEnd - LocalStart);
    };
    if (!CrossesClosedGate(ArenaVolume->GetComponentLocation(), Rooms.Last()->Volume->GetComponentLocation()))
    {
        return false;
    }
    for (int32 Index = 0; Index < ArenaIndex; ++Index)
    {
        if (CrossesClosedGate(Rooms[Index]->Volume->GetComponentLocation(), Rooms[Index + 1]->Volume->GetComponentLocation()))
        {
            return false;
        }
    }
    using EKind = EGirlSaviorExpeditionInteractionKind;
    const auto IsValidPoint = [Level](const AGirlSaviorExpeditionInteractionPoint* Point, EKind Kind)
    {
        if (!IsValid(Point) || Point->GetLevel() != Level || Point->InteractionKind != Kind
            || !IsValid(Point->InteractionVolume) || !Point->InteractionVolume->IsQueryCollisionEnabled())
        {
            return false;
        }
        if (!Point->InteractionVolume->IsRegistered())
        {
            Point->InteractionVolume->UpdateComponentToWorld();
        }
        return Point->InteractionVolume->GetScaledBoxExtent().GetMin() > 0.0;
    };
    if (!IsValidPoint(Route->EarlyExtraction, EKind::EarlyExtraction)
        || !IsValidPoint(Route->FinalExtraction, EKind::FinalExtraction)
        || !Rooms.Last()->ContainsPoint(Route->FinalExtraction->InteractionVolume->GetComponentLocation()))
    {
        return false;
    }
    const auto* EarlyRoom = Rooms.FindByPredicate([Route](const auto* Room)
    {
        return Room->ContainsPoint(Route->EarlyExtraction->InteractionVolume->GetComponentLocation());
    });
    if (!EarlyRoom || Rooms.IndexOfByKey(*EarlyRoom) >= ArenaIndex
        || Gate->Bounds->Bounds.GetBox().Intersect(Route->EarlyExtraction->InteractionVolume->Bounds.GetBox()))
    {
        return false;
    }
    TSet<FName> CacheIds;
    for (const auto& Cache : Route->LootCaches)
    {
        if (!IsValidPoint(Cache, EKind::LootCache) || !IsValid(Cache->CacheDefinition)
            || (Cache->CacheId != HuntFinalCacheId && Cache->CacheId != HuntSupplyCacheId))
        {
            return false;
        }
        const bool bFinal = Cache->CacheId == HuntFinalCacheId;
        const auto* CacheRoom = bFinal ? Rooms.Last() : *EarlyRoom;
        if (Cache->bRequiresObjective != bFinal || Cache->RequiredRoomId != CacheRoom->RoomId
            || !CacheRoom->ContainsPoint(Cache->InteractionVolume->GetComponentLocation()))
        {
            return false;
        }
        CacheIds.Add(Cache->CacheId);
    }
    return CacheIds.Num() == 2;
}

bool TryUseHuntFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionLaunch& Launch,
    int32 Seed, const FString& GenerationError, bool bAllowFallback, FText& OutError)
{
    const bool bFallbackReady = bAllowFallback && HasVerifiedHuntFallback(Catalog, Launch);
    UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
        TEXT("Hunt assembly run=%s mission=%s seed=%d fallback=%d reason=%s"),
        *Launch.RunId.ToString(), *Launch.MissionId.ToString(), Seed, bFallbackReady, *GenerationError);
    OutError = bFallbackReady ? FText::GetEmpty()
        : LOCTEXT("HuntAssemblyUnavailable", "Не удалось собрать маршрут охоты или открыть исходную карту.");
    return bFallbackReady;
}

bool HasVerifiedReconnaissanceFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionLaunch& Launch)
{
    const auto* Definition = Catalog.FallbackDefinition.LoadSynchronous();
    FText Error;
    if (!Definition || FSoftObjectPath(Definition) != Launch.MissionDefinition
        || !Definition->ValidateDefinition(Error) || Definition->DestinationMap != Launch.MissionSpec.DestinationMap
        || Definition->DestinationMap != Launch.ExpeditionMap
        || Definition->DestinationMap.ToSoftObjectPath().GetLongPackageName() != ReconnaissanceFixedPackage)
    {
        return false;
    }

    const auto Authored = Definition->MakeSpec();
    const auto* World = Definition->DestinationMap.LoadSynchronous();
    if (!IsSupportedReconnaissanceSpec(Authored) || Authored.Reconnaissance != Launch.MissionSpec.Reconnaissance
        || Authored.CombatLootProfile != Launch.MissionSpec.CombatLootProfile || !World || !World->PersistentLevel)
    {
        return false;
    }
    const ULevel* Level = World->PersistentLevel;
    const AGirlSaviorCombatEncounter* Encounter = nullptr;
    const AGirlSaviorExpeditionRoute* Route = nullptr;
    int32 LandmarkCount = 0;
    for (const AActor* Actor : Level->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorCombatEncounter>(Actor))
        {
            if (Encounter)
            {
                return false;
            }
            Encounter = Candidate;
        }
        if (const auto* Candidate = Cast<AGirlSaviorExpeditionRoute>(Actor))
        {
            if (Route)
            {
                return false;
            }
            Route = Candidate;
        }
        if (const auto* Point = Cast<AGirlSaviorExpeditionInteractionPoint>(Actor))
        {
            LandmarkCount += Point->InteractionKind == EGirlSaviorExpeditionInteractionKind::ReconnaissanceLandmark
                || Point->SourceId == ReconnaissanceFirstLandmarkId || Point->SourceId == ReconnaissanceSecondLandmarkId;
        }
        UpdateColdTransform(Actor);
    }
    if (!Encounter || !Route || Encounter->ExpeditionRoute != Route || Route->MissionId != ReconnaissanceMissionId
        || !IsValid(Encounter->SafeArea) || LandmarkCount != 2 || Encounter->Rooms.Num() != Authored.Rooms.Num()
        || Authored.Rooms.Num() < 5)
    {
        return false;
    }
    const auto& Binding = Route->FixedReconnaissanceRoute;
    const auto* Layout = Binding.Layout.Get();
    TArray<FString> LayoutErrors;
    if (!Layout || Layout->GetLevel() != Level || Layout->Rooms.Num() != Authored.Rooms.Num()
        || Layout->Connections.Num() != Authored.Rooms.Num() - 1
        || Binding.FinalGateConnectionId != ReconnaissanceGateId || !ValidateRoomConnectionLayout(*Layout, LayoutErrors))
    {
        return false;
    }
    TMap<FName, const AGirlSaviorExpeditionRoomModule*> Modules;
    for (const AGirlSaviorExpeditionRoomModule* Module : Layout->Rooms)
    {
        if (!IsValid(Module) || Module->GetLevel() != Level || !IsValid(Module->CombatRoom) || !IsValid(Module->CombatRoom->Volume)
            || !Encounter->Rooms.Contains(Module->CombatRoom)
            || Module->RoomInstanceId != Module->CombatRoom->RoomId)
        {
            return false;
        }
        Modules.Add(Module->RoomInstanceId, Module);
    }
    const auto FindConnection = [Layout](FName From, FName To)
    {
        return Layout->Connections.FindByPredicate([From, To](const auto& Connection)
        {
            return (Connection.First.RoomInstanceId == From && Connection.Second.RoomInstanceId == To)
                || (Connection.First.RoomInstanceId == To && Connection.Second.RoomInstanceId == From);
        });
    };
    const AGirlSaviorCombatDoor* Gate = nullptr;
    for (int32 Index = 0; Index < Authored.Rooms.Num() - 1; ++Index)
    {
        const FName FromId = Authored.Rooms[Index].RoomId;
        const FName ToId = Authored.Rooms[Index + 1].RoomId;
        const auto* Seam = FindConnection(FromId, ToId);
        const bool bFinalSeam = Index == Authored.Rooms.Num() - 2;
        const auto InsertKind = bFinalSeam ? EGirlSaviorRoomInsert::Gate : EGirlSaviorRoomInsert::Arch;
        const auto* From = Modules.FindRef(FromId);
        const auto* To = Modules.FindRef(ToId);
        if (!From || !To || !Seam || Seam->InsertKind != InsertKind)
        {
            return false;
        }
        if (bFinalSeam)
        {
            Gate = Cast<AGirlSaviorCombatDoor>(Seam->InsertActor.Get());
            if (Seam->ConnectionId != ReconnaissanceGateId || !IsValid(Gate) || Gate->GetLevel() != Level
                || Gate->bStartsOpen || !IsValid(Gate->Bounds) || !Gate->GetActorEnableCollision()
                || !Gate->Bounds->IsQueryCollisionEnabled() || Gate->Bounds->GetScaledBoxExtent().GetMin() <= 0.0
                || Gate->Bounds->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
            {
                return false;
            }
            if (!Gate->Bounds->IsRegistered())
            {
                Gate->Bounds->UpdateComponentToWorld();
            }
            const FTransform& GateTransform = Gate->Bounds->GetComponentTransform();
            const FVector LocalFrom = GateTransform.InverseTransformPositionNoScale(From->CombatRoom->Volume->GetComponentLocation());
            const FVector LocalTo = GateTransform.InverseTransformPositionNoScale(To->CombatRoom->Volume->GetComponentLocation());
            const FVector Extent = Gate->Bounds->GetScaledBoxExtent();
            if (!FMath::LineBoxIntersection(FBox(-Extent, Extent), LocalFrom, LocalTo, LocalTo - LocalFrom))
            {
                return false;
            }
        }
        const auto HasNeighbor = [Gate](const AGirlSaviorCombatRoom& Room, const AGirlSaviorCombatRoom* Neighbor)
        {
            return Room.Neighbors.ContainsByPredicate([Neighbor, Gate](const auto& Link)
            {
                return Link.Room == Neighbor && Link.Door == Gate;
            });
        };
        if (From->CombatRoom->Neighbors.Num() != (Index == 0 ? 1 : 2)
            || (bFinalSeam && To->CombatRoom->Neighbors.Num() != 1)
            || !HasNeighbor(*From->CombatRoom, To->CombatRoom) || !HasNeighbor(*To->CombatRoom, From->CombatRoom))
        {
            return false;
        }
    }
    const int32 EarlyIndex = Authored.Rooms.IndexOfByPredicate([&Binding](const auto& Step) { return Step.RoomId == Binding.EarlyHubRoomId; });
    const int32 FirstIndex = Authored.Rooms.IndexOfByPredicate([&Binding](const auto& Step) { return Step.RoomId == Binding.FirstLandmarkRoomId; });
    const FName SecondRoomId = Authored.Rooms[Authored.Rooms.Num() - 2].RoomId;
    const FName FinalRoomId = Authored.Rooms.Last().RoomId;
    if (EarlyIndex <= 0 || FirstIndex <= EarlyIndex || FirstIndex >= Authored.Rooms.Num() - 2
        || Binding.SecondLandmarkRoomId != SecondRoomId)
    {
        return false;
    }
    using EKind = EGirlSaviorExpeditionInteractionKind;
    const auto ContainsPoint = [&Modules, Level](const AGirlSaviorExpeditionInteractionPoint* Point, EKind Kind, FName RoomId)
    {
        const auto* Module = Modules.FindRef(RoomId);
        if (!Module || !IsValid(Point) || Point->GetLevel() != Level || !IsValid(Point->InteractionVolume)
            || Point->InteractionKind != Kind || !Point->InteractionVolume->IsQueryCollisionEnabled())
        {
            return false;
        }
        auto* Volume = Point->InteractionVolume.Get();
        if (!Volume->IsRegistered())
        {
            Volume->UpdateComponentToWorld();
        }
        const FVector Extent = Volume->GetUnscaledBoxExtent();
        for (int32 Corner = 0; Corner < 8; ++Corner)
        {
            const FVector LocalCorner((Corner & 1) ? Extent.X : -Extent.X,
                (Corner & 2) ? Extent.Y : -Extent.Y, (Corner & 4) ? Extent.Z : -Extent.Z);
            if (!Module->CombatRoom->ContainsPoint(Volume->GetComponentTransform().TransformPosition(LocalCorner)))
            {
                return false;
            }
        }
        return Extent.GetMin() > 0.0;
    };
    const auto HasLandmark = [&Modules, Route, &ContainsPoint](const AGirlSaviorExpeditionInteractionPoint* Point, FName RoomId, FName LandmarkId)
    {
        const FTransform* Resume = Route->CheckpointLandmarks.Find(LandmarkId);
        return ContainsPoint(Point, EKind::ReconnaissanceLandmark, RoomId) && Point->SourceId == LandmarkId
            && Resume && !Resume->ContainsNaN() && Modules.FindRef(RoomId)->CombatRoom->ContainsPoint(Resume->GetLocation());
    };
    return ContainsPoint(Route->EarlyExtraction, EKind::EarlyExtraction, Binding.EarlyHubRoomId)
        && ContainsPoint(Route->FinalExtraction, EKind::FinalExtraction, FinalRoomId)
        && HasLandmark(Binding.FirstLandmark, Binding.FirstLandmarkRoomId, ReconnaissanceFirstLandmarkId)
        && HasLandmark(Binding.SecondLandmark, SecondRoomId, ReconnaissanceSecondLandmarkId);
}

bool TryUseReconnaissanceFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionLaunch& Launch, int32 Seed, const FString& GenerationError, bool bAllowFallback, FText& OutError)
{
    const bool bFallbackReady = bAllowFallback && HasVerifiedReconnaissanceFallback(Catalog, Launch);
    UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
        TEXT("Reconnaissance assembly run=%s mission=%s seed=%d fallback=%d reason=%s"),
        *Launch.RunId.ToString(), *Launch.MissionId.ToString(), Seed, bFallbackReady, *GenerationError);
    OutError = bFallbackReady ? FText::GetEmpty()
        : LOCTEXT("ReconnaissanceAssemblyUnavailable", "Не удалось собрать маршрут разведки или открыть исходную карту.");
    return bFallbackReady;
}
