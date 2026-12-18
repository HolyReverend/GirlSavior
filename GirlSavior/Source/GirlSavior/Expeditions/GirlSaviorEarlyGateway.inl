// A route remains in its canonical projected position. The empty corridor and the next
// Camp instance align to the early room, so the floor below the player never changes owner.
namespace
{
constexpr double GatewayHalfWidth = 600.;
const FVector OriginalSocket(7100., 245., 0.);

FTransform FrameAtRear(const FTransform& Rear)
{
    return FTransform(Rear.GetRotation(), Rear.GetLocation() - Rear.TransformVectorNoScale(OriginalSocket));
}

bool IsTunnelActor(const AActor& Actor)
{
    if (Actor.IsA<AGirlSaviorPassageArt>() || Actor.IsA<AGirlSaviorCombatDoor>()) return true;
    if (!Actor.IsA<AStaticMeshActor>()) return false;
    for (const FName Tag : Actor.Tags)
    {
        const FString Label = Tag.ToString();
        if (Label.StartsWith(TEXT("A.")) || Label.StartsWith(TEXT("B.")) || Label.StartsWith(TEXT("Gateway."))
            || Label.StartsWith(TEXT("Entry.")) || Label.StartsWith(TEXT("Midpoint."))
            || Label.StartsWith(TEXT("Rear.")) || Label.StartsWith(TEXT("Front."))) return true;
    }
    return false;
}
}

namespace
{
bool IsStraightGallerySlab(const AActor& Actor)
{
    return Actor.ActorHasTag(TEXT("B.Floor")) || Actor.ActorHasTag(TEXT("B.Side1")) || Actor.ActorHasTag(TEXT("B.Side-1"));
}

bool FollowsGateway(const AActor& Actor)
{
    if (const auto* Art = Cast<AGirlSaviorPassageArt>(&Actor)) return Art->SectionIndex == 3 || Art->SectionIndex == 5;
    for (const FName Tag : Actor.Tags)
    {
        const FString Id = Tag.ToString();
        if (Id.StartsWith(TEXT("Gateway.")) || Id == TEXT("Front") || Id == TEXT("Rear")
            || Id.StartsWith(TEXT("Front.")) || Id.StartsWith(TEXT("Rear."))) return true;
    }
    return false;
}
}

void UGirlSaviorExpeditionTransitionSubsystem::PlacePassage(const FTransform& Frame, bool bBoot)
{
    if (TunnelActors.IsEmpty())
    {
        for (AActor* Actor : GetWorld()->PersistentLevel->Actors)
        {
            if (IsValid(Actor) && IsTunnelActor(*Actor))
            {
                TunnelActors.Add(Actor);
                AuthoredTransforms.Add(Actor, Actor->GetActorTransform());
            }
        }
    }
    for (auto& Part : BendCollision) if (Part.IsValid()) Part->DestroyComponent();
    BendCollision.Reset();
    const auto* Binding = GirlSavior::Passage::FindEntrance(SelectedDoor);
    PassagePath = GirlSavior::Passage::FPath::AtGateway(Frame, Binding && Binding->FacesY());
    for (auto& Weak : TunnelActors)
    {
        AActor* Actor = Weak.Get();
        if (!Actor) continue;
        const FTransform Local = AuthoredTransforms.FindChecked(Weak);
        Actor->GetRootComponent()->SetMobility(EComponentMobility::Movable);
        Actor->SetActorTransform(Local * (FollowsGateway(*Actor) ? PassagePath.Gateway : PassagePath.Camp),
            false, nullptr, ETeleportType::TeleportPhysics);
        if (IsStraightGallerySlab(*Actor)) Actor->SetActorEnableCollision(!bCorridorDetached && !PassagePath.Turn);
        auto* Art = Cast<AGirlSaviorPassageArt>(Actor);
        if (!Art) continue;
        Art->SetGalleryTurn(PassagePath.Turn);
        if (Art->SectionIndex != 2) continue;
        PassagePath.ForEachBendBox([&](FVector Center, FVector Extent)
        {
            auto* Box = NewObject<UBoxComponent>(Art, NAME_None, RF_Transient);
            Box->SetupAttachment(Art->GetRootComponent());
            Box->InitBoxExtent(Extent);
            Box->SetRelativeLocation(Center);
            Box->SetGenerateOverlapEvents(false);
            Box->SetCollisionProfileName(TEXT("BlockAll"));
            Box->RegisterComponent();
            BendCollision.Add(Box);
        });
    }
    if (bBoot && !PassagePath.Camp.Equals(FTransform::Identity))
    {
        // Only before the first possession on a cold Camp boot.
        for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
        {
            if (It->GetLevel() == GetWorld()->PersistentLevel)
            {
                It->GetRootComponent()->SetMobility(EComponentMobility::Movable);
                It->SetActorTransform(It->GetActorTransform() * PassagePath.Camp);
            }
        }
    }
    UE_LOG(LogSeamless, Display, TEXT("GS58 turn=%d camp=%s gateway=%s parts=%d boot=%d"),
        PassagePath.Turn, *PassagePath.Camp.ToString(), *Frame.ToString(), TunnelActors.Num(), bBoot);
}

// The streamed Camp keeps its own origin. The movable corridor aligns with one
// selected opening and is the only door that can admit an outbound crossing.
FTransform UGirlSaviorExpeditionTransitionSubsystem::FitSuspendedGallery(FName MissionId, FVector& OutStartingSocket) const
{
    const auto* Binding = GirlSavior::Passage::FindEntrance(MissionId);
    const FVector Offset = CampOrigin + (Binding ? Binding->Offset() : FVector::ZeroVector);
    const bool bFacesY = Binding && Binding->FacesY();
    // In the right-angle variant gallery B bends back onto the canonical +X mission grid.
    const FVector StraightShift = Offset - GirlSavior::Passage::FPath::AtGateway(FTransform::Identity, bFacesY).Camp.GetLocation();
    OutStartingSocket = OriginalSocket + StraightShift;
    const auto* Save = GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Saved = State ? State->Visits.FindDoor(MissionId) : nullptr;
    if (!Saved || !GirlSavior::Visits::IsEarlyGateway(Saved->Checkpoint)) return FTransform(StraightShift);
    const auto& Point = Saved->Checkpoint;
    const auto& Path = Point.Route.Runtime.PrimaryPath;
    const int32 Index = Path.IndexOfByKey(Point.Marker.RoomId);
    const auto Find = [&](FName Id)
    {
        return Point.Route.Rooms.FindByPredicate([Id](const auto& Row) { return Row.RoomId == Id; });
    };
    const auto* Hub = Find(Point.Marker.RoomId);
    const auto* Prior = Index > 0 ? Find(Path[Index - 1]) : nullptr;
    const auto* Start = Path.IsEmpty() ? nullptr : Find(Path[0]);
    const auto* Kit = GirlSavior::ExpeditionAssembly::LoadSavedGeneration(Point.Route.Assembly.Catalog);
    if (!Start || !Prior || !Hub || !Kit || !Kit->Standard) return FTransform(StraightShift);
    const double Step = Kit->Standard->GridStepCm;
    const FIntPoint GridOffset = Hub->GridCenter - Start->GridCenter;
    const FVector Center = OriginalSocket + FVector(1200. + GridOffset.X * Step, GridOffset.Y * Step, 0.);
    const FIntPoint Delta = Hub->GridCenter - Prior->GridCenter;
    const FVector Axis = FVector(Delta.X, Delta.Y, 0.).GetSafeNormal();
    FTransform Frame = FrameAtRear(FTransform(Axis.Rotation(), Center - Axis * GatewayHalfWidth));
    const FVector Shift = Offset - GirlSavior::Passage::FPath::AtGateway(Frame, bFacesY).Camp.GetLocation();
    Frame.AddToTranslation(Shift);
    OutStartingSocket = OriginalSocket + Shift;
    return Frame;
}

void UGirlSaviorExpeditionTransitionSubsystem::RestoreCampFrame()
{
    auto* Save = GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
    const auto* Definition = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    FText Error;
    const auto* State = Save && Definition && Save->EnsureCampaignLoaded(Definition->WeaponTable, Error)
        == EGirlSaviorCampaignLoadStatus::Ready ? Save->GetCommittedCampaignState() : nullptr;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (!State && FParse::Param(FCommandLine::Get(), TEXT("Passage60Walk")))
        UE_LOG(LogSeamless, Warning, TEXT("Passage61 Camp boot has no committed state. %s"), *Error.ToString());
#endif
    bool bAtDoor = false;
    if (bContinueActive) SelectedDoor = Pending.Visit.Door.DoorId;
    else if (State && GirlSavior::Passage::FindEntrance(State->Visits.CampApproach))
    {
        SelectedDoor = State->Visits.CampApproach;
        bAtDoor = State->Visits.CurrentHealth > 0. && !State->GetActiveExpeditionCheckpoint();
    }
    const auto Frame = FitSuspendedGallery(SelectedDoor, StartingSocket);
    PlacePassage(Frame, false);
    if (!bAtDoor) return;
    for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
    {
        if (It->GetLevel() != GetWorld()->PersistentLevel) continue;
        It->GetRootComponent()->SetMobility(EComponentMobility::Movable);
        It->SetActorLocation(PassagePath.Camp.TransformPosition(FVector(820.,245.,It->GetActorLocation().Z)));
    }
}

void UGirlSaviorExpeditionTransitionSubsystem::SelectPassage(FName MissionId)
{
    const auto* Binding = GirlSavior::Passage::FindEntrance(MissionId);
    if (!Binding || !Anchors.Contains(Binding->AnchorId())) return;
    if (Gates[0].Door.IsValid())
    {
        Gates[0].Door->SetOpen(false);
        Gates[0].Art->ResetForThresholdChange();
        Gates[0].OpenAt = -1.;
    }
    SelectedDoor = MissionId;
    Entrance = Anchors.FindRef(Binding->AnchorId());
    const auto Frame = FitSuspendedGallery(MissionId, StartingSocket);
    PlacePassage(Frame, false);
    for (auto& Pair : ClosedPanels)
        if (Pair.Value.IsValid()) Pair.Value->SetCollisionEnabled(Pair.Key == Binding->AnchorId()
            ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    if (Preload.IsValid()) Preload->CancelHandle();
    Preload.Reset();
    TravelTrace.PrefetchTime = 0.;
    ProjectedGeneration = INDEX_NONE;
    EntrancePrompt.Reset();
    SelectedProjection = {};
    Previous.Reset();
    Outward = {};
    Inward = {};
}

void UGirlSaviorExpeditionTransitionSubsystem::RefreshEntrance(const FVector& HeroPosition)
{
    auto* Save = GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    if (!State || !Catalog.IsValid() || !bCampReady) return;
    const auto& Session = GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>()->PassageSession();
    const bool bCamp = Session.Phase() == GirlSavior::Passage::EPhase::Camp;
    const bool bChanged = ProjectedGeneration != Save->GetGeneration() || ProjectedCampaign != Save->GetCampaignId()
        || bProjectedUncertain != Save->HasUncertainWrite() || PathMissions.IsEmpty();
    if (bChanged)
    {
        PathMissions = GirlSavior::CampPaths::Missions(*Catalog, State);
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
        FString Case;
        if (Save->UsesIsolatedCampaignStorage() && !FParse::Param(FCommandLine::Get(), TEXT("Passage60Source"))
            && FParse::Param(FCommandLine::Get(), TEXT("Passage60Walk"))
            && FParse::Value(FCommandLine::Get(), TEXT("Passage60Case="), Case))
        {
            if (Case == TEXT("Gathering")) PathMissions[2] = TEXT("ResourceGathering.Weapon");
            if (Case == TEXT("Borderland")) PathMissions[2] = TEXT("ResourceGathering.Borderland");
            if (Case.StartsWith(TEXT("Guardroom"))) PathMissions[2] = TEXT("WeaponSearch.AssaultRifle");
            if (Case.StartsWith(TEXT("Vault"))) PathMissions[2] = TEXT("WeaponSearch.Shotgun");
        }
#endif
        if (Platform.IsValid()) Platform->SetResourceGatheringMarker(
            Save->ProjectVisitDoor(*Catalog, PathMissions[2]).Door.Mode != EGirlSaviorExpeditionResultRunType::Weapon);
    }
    if (!bCamp) return;
    // Keep ownership through a crossing. A neighbouring room can be beyond the
    // infinite plane of the selected door without touching its aperture.
    if (Entrance.IsValid())
    {
        const FVector Local = Entrance->GetActorTransform().InverseTransformPosition(HeroPosition);
        if (Local.X < -68. || FMath::Abs(Local.Y) > 345. || bChanged)
        {
            FName Best = SelectedDoor;
            double Distance = TNumericLimits<double>::Max();
            for (FName Id : PathMissions)
            {
                const auto* Row = GirlSavior::Passage::FindEntrance(Id);
                if (!Row) continue;
                const double Candidate = FVector::DistSquared2D(HeroPosition, CampOrigin + Row->Threshold());
                if (Candidate < Distance) { Distance = Candidate; Best = Id; }
            }
            if (Best != SelectedDoor) SelectPassage(Best);
        }
    }
    if (!bChanged && ProjectedGeneration == Save->GetGeneration()) return;
    if (Platform.IsValid() && Entrance.IsValid()) Platform->SetSelectedThreshold(Entrance->GetActorLocation());
    EntrancePrompt.Reset();
    ProjectedGeneration = Save->GetGeneration();
    ProjectedCampaign = Save->GetCampaignId();
    bProjectedUncertain = Save->HasUncertainWrite();
    SelectedProjection = Save->ProjectVisitDoor(*Catalog, SelectedDoor);
}

FName UGirlSaviorExpeditionTransitionSubsystem::GetPreparationMissionId() const
{
    const auto* Controller = Cast<AGirlSaviorCampPlayerController>(GetWorld()->GetFirstPlayerController());
    const APawn* Hero = Controller ? Controller->GetPawn().Get() : nullptr;
    return bCampReady && Hero && Entrance.IsValid() && Controller->GetCurrentPage() == EGirlSaviorCampPage::Walking
        && Entrance->Approach->Bounds.GetBox().IsInsideOrOn(Hero->GetActorLocation())
        && PassagePath.Station(Hero->GetActorLocation()) < 1032.
        && GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>()->PassageSession().Phase()
            == GirlSavior::Passage::EPhase::Camp ? SelectedDoor : NAME_None;
}
void UGirlSaviorExpeditionTransitionSubsystem::SetCorridorEnabled(bool bEnabled)
{
    for (auto& Weak : TunnelActors)
    {
        if (auto* Actor = Weak.Get())
        {
            if (!Actor->IsA<AStaticMeshActor>()) Actor->SetActorHiddenInGame(!bEnabled);
            Actor->SetActorEnableCollision(bEnabled && !(PassagePath.Turn && IsStraightGallerySlab(*Actor)));
            if (auto* Door = Cast<AGirlSaviorCombatDoor>(Actor))
            {
                if (auto* Nav = Door->FindComponentByClass<UGirlSaviorDoorNavModifier>())
                    Nav->SetNavigationRelevancy(bEnabled && !Door->IsOpen());
            }
        }
    }
    bCorridorDetached = !bEnabled;
}

void UGirlSaviorExpeditionTransitionSubsystem::HideOutsideGateway()
{
    if (!Destination.IsValid() || !Destination->GetLoadedLevel() || !HiddenRoute.IsEmpty()) return;
    const auto* Launch = GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>()->GetPassageLaunch(*GetWorld());
    for (AActor* Actor : Destination->GetLoadedLevel()->Actors)
    {
        if (!IsValid(Actor) || Actor->IsA<AWorldSettings>() || Actor == StagedEncounter.Get()
            || Actor->IsA<AGirlSaviorExpeditionRoute>() || Actor->IsA<AGirlSaviorRoomConnectionLayout>()) continue;
        const FVector InFrame = PassagePath.Gateway.InverseTransformPosition(Actor->GetActorLocation());
        if (FMath::Abs(InFrame.X - 7700.) < GatewayHalfWidth - 1. && FMath::Abs(InFrame.Y - 245.) < GatewayHalfWidth - 1.)
        {
            if (auto* Cache = Cast<AGirlSaviorLootCache>(Actor); Cache && Launch && Launch->ResumeCheckpoint)
            {
                if (const auto* Saved = Launch->ResumeCheckpoint->Loot.Caches.Find(Cache->CacheId))
                    Cache->ApplyOpenedVisual(Saved->bOpened, false);
            }
            continue;
        }
        HiddenRoute.Add({Actor, Actor->IsHidden(), Actor->GetActorEnableCollision(), Actor->IsActorTickEnabled()});
        // Actor tick and movement component tick are independent. Retain the staged
        // character transform while its supporting floor has no collision.
        if (auto* Enemy = Cast<AGirlSaviorEnemyCharacter>(Actor))
        {
            auto* Movement = Enemy->GetCharacterMovement();
            if (Movement && Movement->IsComponentTickEnabled())
            {
                HeldMovements.Add(Movement);
                Movement->SetComponentTickEnabled(false);
            }
        }
        SilenceHiddenSources(*Actor);
        Actor->SetActorHiddenInGame(true);
        Actor->SetActorEnableCollision(false);
        Actor->SetActorTickEnabled(false);
    }
}

bool UGirlSaviorExpeditionTransitionSubsystem::RestoreOutsideGateway(double BudgetSeconds)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(GS61_RestoreNeighbours);
    const double Deadline = FPlatformTime::Seconds() + BudgetSeconds;
    while (!HiddenRoute.IsEmpty())
    {
        const auto Hidden = HiddenRoute.Pop(EAllowShrinking::No);
        if (auto* Actor = Hidden.Actor.Get())
        {
            Actor->SetActorEnableCollision(Hidden.bCollision);
            Actor->SetActorHiddenInGame(Hidden.bHidden);
            Actor->SetActorTickEnabled(Hidden.bTick);
        }
        if (BudgetSeconds > 0. && FPlatformTime::Seconds() >= Deadline) return false;
    }
    // A movement component can fall through a floor whose collision has yet to return.
    for (auto& Weak : HeldMovements) if (auto* Movement = Weak.Get()) Movement->SetComponentTickEnabled(true);
    HeldMovements.Reset();
    return true;
}

void UGirlSaviorExpeditionTransitionSubsystem::ClearGatewaySeals()
{
    for (auto& Seal : Seals)
    {
        if (Seal.IsValid()) Seal->Destroy();
    }
    Seals.Reset();
    RearSeal.Reset();
}

bool UGirlSaviorExpeditionTransitionSubsystem::SealOtherOpenings()
{
    if (!StagedEncounter.IsValid()) return false;
    auto* Route = StagedEncounter->ExpeditionRoute.Get();
    const auto* Layout = Route ? Route->GeneratedRoomLayout.Get() : nullptr;
    if (!Layout) return false;
    FName Hub = Route->GetGatewayRoomId(bFinalGateway);
    if (Hub.IsNone() && !bFinalGateway)
    {
        // Re-entry stages the isolated room before full route registration.
        const auto* Owner = GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
        const auto* Launch = Owner ? Owner->GetPassageLaunch(*GetWorld()) : nullptr;
        if (!Launch || !Launch->ResumeCheckpoint || !GirlSavior::Visits::IsEarlyGateway(*Launch->ResumeCheckpoint)) return false;
        Hub = Launch->ResumeCheckpoint->Marker.RoomId;
    }
    const FVector Center = PassagePath.Gateway.TransformPosition(FVector(7700.,245.,0.));
    const FVector Rear = PassagePath.Gateway.TransformPosition(OriginalSocket);
    int32 RearCount = 0;
    for (const auto& Connection : Layout->Connections)
    {
        if (!Connection.InsertActor || (Connection.First.RoomInstanceId != Hub && Connection.Second.RoomInstanceId != Hub)) continue;
        const FVector Point = Connection.InsertActor->GetActorLocation();
        const FVector Plane(Point.X, Point.Y, Center.Z);
        if (Plane.Equals(Rear, 1.)) { ++RearCount; continue; }
        auto* Door = GetWorld()->SpawnActor<AGirlSaviorCombatDoor>(Plane + FVector(0.,0.,150.), (Center - Plane).Rotation());
        if (!Door) return false;
        Door->SetOpen(false);
        Seals.Add(Door);
    }
    UE_LOG(LogSeamless, Display, TEXT("GS58 gateway=%s rear=%s matches=%d sealed=%d"),
        *Hub.ToString(), *Rear.ToCompactString(), RearCount, Seals.Num());
    return RearCount == 1 && (bFinalGateway || !Seals.IsEmpty());
}

bool UGirlSaviorExpeditionTransitionSubsystem::CanIsolateEarlyGateway(AGirlSaviorCombatEncounter& Encounter, FText& Error) const
{
    return CanReturnThroughGateway(Encounter, false, Error);
}

bool UGirlSaviorExpeditionTransitionSubsystem::CanReturnThroughGateway(AGirlSaviorCombatEncounter& Encounter,
    bool bFinal, FText& Error) const
{
    const auto* Hero = Encounter.GetHero();
    const auto* Route = Encounter.GetBoundExpeditionRoute();
    FTransform Rear;
    TArray<FTransform> Other;
    Error = LOCTEXT("ClearEarlyRoom", "Освободите проход и отойдите от створок.");
    if (!bLiveActive || &Encounter != StagedEncounter.Get() || !Hero || !Hero->GetDamageReceiver()->IsAlive()
        || !Route || (bFinal && !Route->IsObjectiveComplete()) || !Route->GetReturnGatewaySockets(bFinal, Rear, Other)) return false;
    const FVector Center = Rear.TransformPosition(FVector(GatewayHalfWidth,0.,0.));
    const double Radius = Hero->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const auto Local = Hero->GetActorLocation() - Center;
    if (FMath::Abs(Local.X) + Radius > 550. || FMath::Abs(Local.Y) + Radius > 550. || FMath::Abs(Local.Z) > 160.) return false;
    for (const auto* Enemy : Encounter.GetLivingEnemies())
    {
        if (!IsValid(Enemy)) continue;
        const FVector Delta = Enemy->GetActorLocation() - Center;
        const double Margin = Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() + 40.;
        if (FMath::Abs(Delta.X) < 600. + Margin && FMath::Abs(Delta.Y) < 600. + Margin) return false;
    }
    Error = FText::GetEmpty();
    return true;
}

void UGirlSaviorExpeditionTransitionSubsystem::SetPassageProtection(AGirlSaviorCharacter& Hero)
{
    Hero.GetDamageReceiver()->DamageAdmission.BindLambda([](const FGirlSaviorDamageSpec&)
    {
        return EGirlSaviorDamageOutcome::BlockedBySafeArea;
    });
    if (Torch.IsValid()) Torch->SetVisibility(true);
}

void UGirlSaviorExpeditionTransitionSubsystem::BeginDepositedReturn(AGirlSaviorCombatEncounter& Encounter, bool bTerminal, bool bFinal)
{
    using namespace GirlSavior::Passage;
    auto* World = GetWorld();
    auto* Controller = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
    auto* Hero = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
    FTransform Rear;
    TArray<FTransform> Other;
    auto* Route = Encounter.ExpeditionRoute.Get();
    if (!Hero || !Route || &Encounter != StagedEncounter.Get() || !Route->GetReturnGatewaySockets(bFinal, Rear, Other)) return;
    bTerminalReturn = bTerminal;
    bFinalGateway = bFinal;
    auto& Session = World->GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>()->PassageSession();
    if (!Session.Advance(EPhase::IsolatedReturn)) return;
    TravelTrace.Begin(Session.Ticket(), true, bTerminal);
    if (auto* Hud = Cast<AGirlSaviorCombatHUD>(Controller->GetHUD())) Hud->ReleasePresentation();
    Controller->LeaveLiveExpedition();
    SetPassageProtection(*Hero);
    if (StartSeal.IsValid()) StartSeal->DestroyComponent();
    StartSeal.Reset();
    SetCorridorEnabled(false);
    PlacePassage(FrameAtRear(Rear), false);
    TravelTrace.Station = PassagePath.Station(Hero->GetActorLocation()) - 1100.;
    TravelTrace.Mark(TEXT("swap"));
    if (const auto* Binding = GirlSavior::Passage::FindEntrance(SelectedDoor))
        CampOrigin = PassagePath.Camp.GetLocation() - Binding->Offset();
    HideOutsideGateway();
    ClearGatewaySeals();
    const bool bSealed = SealOtherOpenings();
    for (auto& Gate : Gates)
    {
        Gate.OpenAt = -1.;
        Gate.Door->SetOpen(false);
        Gate.Art->SetGateOpen(false);
    }
    SetCorridorEnabled(true);
    bLiveActive = bCommitHeld = bLiveReady = bGatewayOnly = bExchanging = false;
    bDeposited = bReturning = true;
    bStreamingFailed = !bSealed;
    Previous.Reset();
    DirectionPivotCm = 6600.;
    UE_LOG(LogSeamless, Display, TEXT("GS58 return run=%s visit=%d sealed=%d position=%s"),
        *Session.Ticket().Visit.RunId.ToString(), Session.Ticket().Visit.Number, bSealed, *Hero->GetActorLocation().ToCompactString());
}

void UGirlSaviorExpeditionTransitionSubsystem::AcknowledgeArrival()
{
    if (!Catalog.IsValid() || GetWorld()->GetTimeSeconds() < NextTransferAttempt) return;
    auto* Save = GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Receipt = State ? State->Visits.PendingTransfer() : nullptr;
    if (!Receipt) return;
    const FGirlSaviorVisitIntent Intent{Save->GetCampaignId(), Save->GetGeneration(), Receipt->Visit, Receipt->OperationId};
    int64 Units = 0;
    TArray<FText> Items;
    TArray<FName> MaterialIds;
    Receipt->Materials.GetKeys(MaterialIds);
    MaterialIds.Sort(FNameLexicalLess());
    for (FName Id : MaterialIds)
    {
        const int32 Count = Receipt->Materials.FindChecked(Id);
        Units += Count;
        const auto* Table = Catalog->ConstructionMaterialTable.Get();
        const auto* Material = Table ? Table->FindRow<FGirlSaviorMaterialRow>(Id, TEXT("Arrival"), false) : nullptr;
        Items.Add(FText::Format(LOCTEXT("ArrivalCount", "{0} × {1}"),
            Material ? Material->DisplayName : FText::FromName(Id), FText::AsNumber(Count)));
    }
    if (!Receipt->DeliveredRequest.IsNone())
    {
        ++Units;
        Items.Add(LOCTEXT("ArrivalRing", "Медное кольцо"));
    }
    const FText Cargo = Items.IsEmpty() ? LOCTEXT("ArrivedEmpty", "Без добычи")
        : FText::Format(LOCTEXT("Stored", "Передано на склад · {0}"), FText::Join(LOCTEXT("ItemSeparator", " · "), Items));
    FText Error;
    const auto Result = Save->TryAcknowledgeTransfer(*Catalog->WeaponTable, Intent, Error);
    if (Result == EGirlSaviorCampaignCommitResult::Applied || Result == EGirlSaviorCampaignCommitResult::AlreadyApplied)
    {
        TransferPrompt = FText::Format(LOCTEXT("Delivered", "Поход отложен · {0}\nПродолжить можно у той же двери"), Cargo);
        TransferUntil = GetWorld()->GetTimeSeconds() + 6.;
        UE_LOG(LogSeamless, Display, TEXT("GS58 acknowledged run=%s visit=%d units=%lld generation=%lld"),
            *Intent.Visit.RunId.ToString(), Intent.Visit.Number, Units, Save->GetGeneration());
    }
    else
    {
        NextTransferAttempt = GetWorld()->GetTimeSeconds() + 2.;
        TransferUntil = NextTransferAttempt;
        TransferPrompt = LOCTEXT("DeliveryRetry", "Добыча уже на складе. Повторяем подтверждение записи…");
    }
}

void UGirlSaviorExpeditionTransitionSubsystem::RollbackExchange()
{
    if (bCommitHeld) return;
    if (bWaitingForRear && (!HiddenRoute.IsEmpty() || !HeldMovements.IsEmpty()))
        RestoreOutsideGateway(0.);
    if (RearSeal.IsValid())
    {
        Seals.Remove(RearSeal);
        RearSeal->Destroy();
    }
    RearSeal.Reset();
    if (StartSeal.IsValid()) StartSeal->DestroyComponent();
    StartSeal.Reset();
    HideOutsideGateway();
    SetCorridorEnabled(true);
    bExchanging = false;
    bWaitingForRear = false;
    bStreamingFailed = true;
    bGatewayOnly = bLiveReady = true;
}

void UGirlSaviorExpeditionTransitionSubsystem::TickExchange(AGirlSaviorCampPlayerController& Controller,
    AGirlSaviorCharacter& Hero)
{
    using namespace GirlSavior::Passage;
    auto* World = GetWorld();
    auto& Session = World->GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>()->PassageSession();
    const auto* Save = World->GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
    if (!bCommitHeld && (!Save || !Session.Accepts(Pending, *World, Save->GetCampaignId(), Save->GetGeneration())
        || !StagedEncounter.IsValid() || World->GetTimeSeconds() - ExchangeStarted > 16.))
    {
        UE_LOG(LogSeamless, Warning, TEXT("Gateway exchange invalidated or timed out after %.3f seconds at %s"),
            World->GetTimeSeconds() - ExchangeStarted, *Hero.GetActorLocation().ToCompactString());
        RollbackExchange();
        return;
    }
    if (World->GetTimeSeconds() - ExchangeStarted < .35) return;
    if (!bWaitingForRear)
    {
        SetCorridorEnabled(false);
        TravelTrace.Mark(TEXT("swap"));
        bWaitingForRear = true;
        // Hold both physical edges until the original neighbours are registered.
        auto* Panel = World->SpawnActor<AGirlSaviorCombatDoor>(PassagePath.Gateway.TransformPosition(OriginalSocket) + FVector(0,0,150),
            PassagePath.Gateway.Rotator());
        if (!Panel) { RollbackExchange(); return; }
        Panel->SetOpen(false);
        Panel->FindComponentByClass<UGirlSaviorDoorNavModifier>()->SetNavigationRelevancy(false);
        Seals.Add(Panel);
        RearSeal = Panel;
        return;
    }
    if (!RestoreOutsideGateway(.003)) return;
    TravelTrace.Mark(TEXT("neighbours"));
    FText Error;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (InjectedFault == TEXT("Rear"))
    {
        UE_LOG(LogSeamless, Display, TEXT("GS58 rejected rear fit"));
        RollbackExchange();
        return;
    }
    if (InjectedFault == TEXT("Quit"))
    {
        UE_LOG(LogSeamless, Display, TEXT("PASSAGE58 RESULT PASS stopped before resume generation=%lld"), Save->GetGeneration());
        FPlatformMisc::RequestExitWithStatus(false, 0, TEXT("Passage58Quit"));
        return;
    }
#endif
    for (auto& Seal : Seals) if (Seal.IsValid())
    {
        Seal->FindComponentByClass<UGirlSaviorDoorNavModifier>()->SetNavigationRelevancy(false);
        Seal->SetActorEnableCollision(false);
    }
    const auto Ready = StagedEncounter->PollPassageAssembly(Hero, Error);
    for (auto& Seal : Seals) if (Seal.IsValid()) Seal->SetActorEnableCollision(true);
    if (Ready == EGirlSaviorExpeditionLayoutReadiness::Pending) return;
    if (Ready != EGirlSaviorExpeditionLayoutReadiness::Ready)
    {
        UE_LOG(LogSeamless, Warning, TEXT("GS58 rear failed %s"), *Error.ToString());
        RollbackExchange();
        return;
    }
    TravelTrace.Mark(TEXT("nav"));
    ActivateArrival(Controller, Hero);
    if (bCommitHeld) return;
    if (!bLiveActive) { RollbackExchange(); return; }
    Session.Advance(EPhase::Active);
    bExchanging = bGatewayOnly = bWaitingForRear = false;
    ClearGatewaySeals();
    auto* Barrier = NewObject<UBoxComponent>(StagedEncounter.Get(), NAME_None, RF_Transient);
    Barrier->SetWorldLocation(StartingSocket + FVector(0.,0.,150.));
    Barrier->InitBoxExtent(FVector(20.,170.,150.));
    Barrier->SetCollisionProfileName(TEXT("BlockAll"));
    Barrier->RegisterComponent();
    StartSeal = Barrier;
    if (auto* Route = StagedEncounter->ExpeditionRoute.Get()) Route->ResetCheckpointArrival(Hero.GetActorLocation());
    UE_LOG(LogSeamless, Display, TEXT("GS58 resumed run=%s visit=%d generation=%lld rear=restored"),
        *Pending.Visit.RunId.ToString(), Pending.Visit.Number, Save->GetGeneration());
}
