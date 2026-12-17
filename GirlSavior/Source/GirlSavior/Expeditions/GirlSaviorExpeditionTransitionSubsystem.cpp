#include "Expeditions/GirlSaviorExpeditionTransitionSubsystem.h"

#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Core/GirlSaviorMainMenu.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Expeditions/Passages/GirlSaviorHallArt.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorTorchSettings.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/WorldSettings.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionStandard.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRoomModule.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Save/GirlSaviorVisitRoute.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchLayout.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutMaterializer.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DataTable.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/LevelStreamingDynamic.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "Async/TaskGraphInterfaces.h"
#include "Misc/ScopeExit.h"
#include "Components/AudioComponent.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Passages/GirlSaviorPassageArt.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "Story/GirlSaviorRelationshipProgression.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"

DEFINE_LOG_CATEGORY_STATIC(LogSeamless, Log, All);
#define LOCTEXT_NAMESPACE "GirlSaviorSeamless"

AGirlSaviorSeamlessGameMode::AGirlSaviorSeamlessGameMode()
{
    static ConstructorHelpers::FClassFinder<APawn> Hero(TEXT("/Game/Blueprints/Characters/BP_Character"));
    static ConstructorHelpers::FClassFinder<APlayerController> Controller(TEXT("/Game/Blueprints/Camp/BP_CampPlayerController"));
    static ConstructorHelpers::FObjectFinder<UInputMappingContext> Walking(TEXT("/Game/Input/IMC_Gameplay.IMC_Gameplay"));
    static ConstructorHelpers::FClassFinder<AGirlSaviorCharacter> Combat(TEXT("/Game/Blueprints/Combat/BP_CombatCharacter"));
    static ConstructorHelpers::FClassFinder<AGirlSaviorPlayerController> Actions(TEXT("/Game/Blueprints/Core/BP_PlayerController"));
    CombatDefaults = Combat.Class;
    ActionDefaults = Actions.Class;
    HUDClass = AGirlSaviorCombatHUD::StaticClass();
    DefaultPawnClass = Hero.Class;
    PlayerControllerClass = Controller.Class;
    PassageContext = Walking.Object;
    static ConstructorHelpers::FObjectFinder<UGirlSaviorTorchSettings> TorchAsset(
        TEXT("/Game/Data/DataAssets/Combat/DA_ExpeditionTorchSettings.DA_ExpeditionTorchSettings"));
    BaseTorch = TorchAsset.Object;
    CampLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/SeamlessCamp.SeamlessCamp")));
}

void AGirlSaviorSeamlessGameMode::HandleStartingNewPlayer_Implementation(APlayerController* Player)
{
    auto* Transition = GetWorld()->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
    if (Transition && Transition->Bootstrap(CampLevel))
    {
        Super::HandleStartingNewPlayer_Implementation(Player);
    }
    else
    {
        UE_LOG(LogSeamless, Error, TEXT("Camp could not supply a supported player start"));
        if (auto* Controller = Cast<AGirlSaviorCampPlayerController>(Player)) Controller->RecoverPassageToMenu();
    }
}

AGirlSaviorExpeditionEntrance::AGirlSaviorExpeditionEntrance()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Threshold")));
    Approach = CreateDefaultSubobject<UBoxComponent>(TEXT("Approach"));
    Approach->SetupAttachment(GetRootComponent());
    Approach->SetRelativeLocation(FVector(-290., 0., 120.));
    Approach->InitBoxExtent(FVector(310., 345., 120.));
    Approach->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Approach->SetCanEverAffectNavigation(false);
}

TStatId UGirlSaviorExpeditionTransitionSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UGirlSaviorExpeditionTransitionSubsystem, STATGROUP_Tickables);
}

bool UGirlSaviorExpeditionTransitionSubsystem::Bootstrap(const TSoftObjectPtr<UWorld>& CampLevel)
{
    if (Camp.IsValid()) return Camp->IsLevelVisible();
    CampSource = CampLevel;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    bUseMock = FParse::Param(FCommandLine::Get(), TEXT("Passage56Walk"));
    bRescue = FParse::Param(FCommandLine::Get(), TEXT("Passage57Rescue"));
    bColdRead = FParse::Param(FCommandLine::Get(), TEXT("Passage57Cold"));
    if (FParse::Param(FCommandLine::Get(), TEXT("Passage57Walk")))
        FParse::Value(FCommandLine::Get(), TEXT("Passage57Fault="), InjectedFault);
    if (FParse::Param(FCommandLine::Get(), TEXT("Passage58Walk")))
        FParse::Value(FCommandLine::Get(), TEXT("Passage58Fault="), InjectedFault);
    bInjectFaults = FParse::Param(FCommandLine::Get(), TEXT("Passage56Faults"))
        && FParse::Param(FCommandLine::Get(), TEXT("Passage56Walk"));
#endif
    auto* Owner = GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
    bContinueActive = Owner && Owner->IsContinuingVisit();
    if (bContinueActive)
    {
        FText Error;
        if (!Owner->ClaimContinuingVisit(*GetWorld(), Error)) return false;
        Pending = Owner->PassageSession().Ticket();
        bRescue = Pending.Visit.Door.Mode == EGirlSaviorExpeditionResultRunType::HeroineRescue;
        RequestedAt = GetWorld()->GetTimeSeconds();
    }
    bool bLoaded = false;
    RestoreCampFrame();
    Camp = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(GetWorld(), CampSource, CampOrigin,
        FRotator::ZeroRotator, bLoaded);
    if (!bLoaded || !Camp.IsValid()) return false;
    // The initial player must never spawn over an unmounted floor. Walking uses async streaming only.
    GetWorld()->FlushLevelStreaming(EFlushLevelStreamingType::Full);
    UE_LOG(LogSeamless, Display, TEXT("Bootstrap Camp visible=%d"), Camp->IsLevelVisible());
    return Camp->IsLevelVisible();
}


namespace
{
constexpr double GatePlanes[] = {0., 2400., 4800., 6000.};
constexpr int32 GateSections[] = {0, 2, 3, 5};
const FName GateNames[] = {TEXT("Entry"), TEXT("Midpoint"), TEXT("Rear"), TEXT("Front")};

void ReleaseStream(TWeakObjectPtr<ULevelStreamingDynamic>& Stream)
{
    if (auto* Handle = Stream.Get())
    {
        if (auto* Level = Handle->GetLoadedLevel())
        {
            for (AActor* Actor : Level->Actors)
            {
                if (!IsValid(Actor)) continue;
                Actor->GetWorldTimerManager().ClearAllTimersForObject(Actor);
                Actor->SetActorTickEnabled(false);
            }
        }
        Handle->SetShouldBeVisible(false);
        Handle->SetShouldBeLoaded(false);
        Handle->SetIsRequestingUnloadAndRemoval(true);
    }
    Stream.Reset();
}

bool SupportedJoin(AGirlSaviorCombatDoor& Gate, APawn& Hero)
{
    auto* World = Gate.GetWorld();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SeamlessJoin), false, &Hero);
    Query.AddIgnoredActor(&Gate);
    const FVector Plane = Gate.GetActorLocation() - FVector(0, 0, 150);
    for (double Lane : {-100., 0., 100.})
    {
        const FVector Centre = Plane + Gate.GetActorQuat().RotateVector(FVector(0, Lane, 95.));
        for (double X : {-160., -4., 4., 160.})
        {
            FHitResult Hit;
            FVector Start = Centre + Gate.GetActorForwardVector() * X;
            if (!World->LineTraceSingleByChannel(Hit, Start, Start - FVector(0, 0, 115.), ECC_Pawn, Query)
                || FMath::Abs(Hit.ImpactPoint.Z - Plane.Z) > 2. || Hit.ImpactNormal.Z < .99) return false;
        }
        if (World->SweepTestByChannel(Centre - Gate.GetActorForwardVector() * 160., Centre + Gate.GetActorForwardVector() * 160.,
            FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(42.f, 90.f), Query)) return false;
    }
    return true;
}
}

bool UGirlSaviorExpeditionTransitionSubsystem::IsGateOpen(int32 Index) const
{
    return Index >= 0 && Index < 4 && Gates[Index].Door.IsValid() && Gates[Index].Door->IsOpen();
}

bool UGirlSaviorExpeditionTransitionSubsystem::IsGateMoving(int32 Index) const
{
    return Index >= 0 && Index < 4 && Gates[Index].Art.IsValid() && Gates[Index].Art->IsMoving();
}

void UGirlSaviorExpeditionTransitionSubsystem::FGate::Set(bool bOpen, double Now, double Distance, double Radius)
{
    if (!Door.IsValid() || !Art.IsValid()) return;
    if (!bOpen && !GirlSavior::Passage::CanSeal(Distance, Radius, 32.)) return;
    if (bOpen && OpenAt < 0.)
    {
        const auto* Player = Door->GetWorld()->GetFirstPlayerController();
        if (!Player || !Player->GetPawn() || !SupportedJoin(*Door, *Player->GetPawn())) return;
        Door->GetWorld()->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>()->PassageAudio.GateChanged(
            *Door->GetWorld(), Door->GetActorLocation(), true);
        OpenAt = Now + Art->SlideSeconds;
        Art->SetGateOpen(true);
    }
    if (!bOpen)
    {
        if (OpenAt >= 0.)
            Door->GetWorld()->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>()->PassageAudio.GateChanged(
                *Door->GetWorld(), Door->GetActorLocation(), false);
        OpenAt = -1.;
        Art->SetGateOpen(false);
    }
    if (bOpen && (Now < OpenAt || !Art->IsPhysicallyClear())) return;
    if (Door->IsOpen() != bOpen)
    {
        Door->SetOpen(bOpen);
        UE_LOG(LogSeamless, Display, TEXT("gate=%s open=%d clearance=%.1f time=%.3f"),
            *Door->Tags[0].ToString(), bOpen, FMath::Abs(Distance) - Radius, Now);
    }
}

bool UGirlSaviorExpeditionTransitionSubsystem::BindRoute(AGirlSaviorCampPlayerController& Controller)
{
    auto* Hero = Cast<AGirlSaviorCharacter>(Controller.GetPawn());
    const auto* Mode = GetWorld()->GetAuthGameMode<AGirlSaviorSeamlessGameMode>();
    if (!Hero || !Mode || !Mode->BaseTorch || !Mode->BaseTorch->IsValidForUse()) return false;
    for (TActorIterator<AGirlSaviorCombatDoor> It(GetWorld()); It; ++It)
    {
        for (int32 Index = 0; Index < 4; ++Index)
        {
            if (It->ActorHasTag(GateNames[Index])) Gates[Index].Door = *It;
        }
    }
    for (TActorIterator<AGirlSaviorPassageArt> It(GetWorld()); It; ++It)
    {
        for (int32 Index = 0; Index < 4; ++Index)
        {
            if (It->SectionIndex == GateSections[Index]) Gates[Index].Art = *It;
        }
    }
    for (const FGate& Gate : Gates)
    {
        if (!Gate.Door.IsValid() || !Gate.Art.IsValid()) return false;
    }
    for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
    {
        Daylight = It->FindComponentByClass<UDirectionalLightComponent>();
        if (Daylight.IsValid()) { CampLux = Daylight->Intensity; break; }
    }
    if (!Mode->CombatDefaults) return false;
    Hero->CombatVitals = Mode->CombatDefaults.GetDefaultObject()->CombatVitals;
    Hero->TorchSettings = Mode->BaseTorch;
    const auto* ActionDefaults = Mode->CombatDefaults.GetDefaultObject()->GetFireComponent();
    Hero->GetFireComponent()->bUsesExpeditionWeapons = ActionDefaults->bUsesExpeditionWeapons;
    Hero->GetFireComponent()->DefaultWeaponTable = ActionDefaults->DefaultWeaponTable;
    const auto& Settings = *Mode->BaseTorch;
    auto* Light = NewObject<UPointLightComponent>(Hero, NAME_None, RF_Transient);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetIntensityUnits(ELightUnits::Lumens);
    TorchLumens = Settings.IntensityLumens;
    Light->SetIntensity(0.f);
    Light->SetAttenuationRadius(Settings.BaseRadiusCm);
    Light->SetLightColor(Settings.LightColor);
    Light->SetSourceRadius(Settings.SourceRadiusCm);
    Light->SetCastShadows(true);
    Light->SetupAttachment(Hero->GetRootComponent());
    Light->SetRelativeLocation(Settings.LocalOffsetCm);
    if (auto* Mesh = Hero->FindBodyMesh()) Mesh->SetCastShadow(false);
    Light->RegisterComponent();
    Torch = Light;
    Hero->GetDamageReceiver()->DamageAdmission.BindLambda([](const FGirlSaviorDamageSpec&)
    {
        return EGirlSaviorDamageOutcome::BlockedBySafeArea;
    });
    UE_LOG(LogSeamless, Display, TEXT("Bound actor=%s camera=%s Torch=%s radius=%.1f"),
        *Hero->GetPathName(), *GetNameSafe(Controller.PlayerCameraManager), *Settings.GetName(), Settings.BaseRadiusCm);
    return true;
}

void UGirlSaviorExpeditionTransitionSubsystem::UpdateLighting(double Distance)
{
    if (Daylight.IsValid()) Daylight->SetIntensity(CampLux * (1.f - FMath::SmoothStep(0.f, 1850.f, float(Distance))));
    if (Torch.IsValid()) Torch->SetIntensity(TorchLumens * FMath::SmoothStep(0.f, 950.f, float(Distance)));
}

bool UGirlSaviorExpeditionTransitionSubsystem::BindCamp(AGirlSaviorCampPlayerController& Controller)
{
    if (!Camp.IsValid() || !Camp->IsLevelVisible()) return false;
    auto* Level = Camp->GetLoadedLevel();
    // A remount is invisible until the signs of all seven entrances are registered.
    // Spread first-use procedural mesh creation over the walk back to the midpoint.
    if (!Anchors.IsEmpty())
    {
        for (const auto& Pair : Anchors)
        {
            if (Fronts.Contains(Pair.Key)) continue;
            auto* AnchorActor = Pair.Value.Get();
            if (!AnchorActor) return false;
            FActorSpawnParameters Params;
            Params.OverrideLevel = Level;
            Params.Owner = AnchorActor;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* Front = GetWorld()->SpawnActor<AGirlSaviorHallArt>(AnchorActor->GetActorLocation(), FRotator::ZeroRotator, Params);
            if (!Front) return false;
            ApplyEntranceState(Pair.Key, *Front);
            Fronts.Add(Pair.Key, Front);
            if (Fronts.Num() < Anchors.Num() && (Requests || bReturning)) return false;
        }
        ProjectedGeneration = INDEX_NONE;
        UE_LOG(LogSeamless, Display, TEXT("Camp registered level=%s door=%s anchors=%d"), *Level->GetPathName(),
            *SelectedDoor.ToString(), Anchors.Num());
        return true;
    }
    AGirlSaviorExpeditionTable* Table = nullptr;
    TMap<FName, TWeakObjectPtr<AGirlSaviorExpeditionEntrance>> Found;
    for (AActor* Actor : Level->Actors)
    {
        if (auto* A = Cast<AGirlSaviorExpeditionEntrance>(Actor))
        {
            const auto* Binding = GirlSavior::Passage::FindEntrance(A->MissionId);
            if (!Binding || Found.Contains(A->DoorId) || A->DoorId != Binding->Mission || A->RegionId != Binding->Region
                || A->Mode != Binding->SearchMode || !A->GetActorLocation().Equals(CampOrigin + Binding->Threshold(), .1)
                || !A->GetActorForwardVector().Equals(FVector::ForwardVector)) return false;
            Found.Add(A->DoorId, A);
        }
        if (auto* Candidate = Cast<AGirlSaviorExpeditionTable>(Actor)) Table = Candidate;
    }
    const auto* Anchor = Found.FindRef(SelectedDoor).Get();
    const auto* Definition = Table ? Table->GetCatalog() : nullptr;
    if (!Anchor || !Definition || !Definition->ExpeditionCatalog || !Controller.GetPawn()
        || Found.Num() != GirlSavior::Passage::EntranceRoster().Num()
        || !Anchor->GetActorLocation().Equals(Gates[0].Art->GetActorLocation(), .1)
        || !SupportedJoin(*Gates[0].Door, *Controller.GetPawn())) return false;
    TArray<FName> MissionIds;
    TArray<FText> Errors;
    Definition->ExpeditionCatalog->InspectMissionIds(MissionIds, Errors);
    if (!Errors.IsEmpty() || MissionIds.Num() != Found.Num()) return false;
    for (FName Id : MissionIds)
    {
        FText Error;
        FGirlSaviorExpeditionSpec Spec;
        if (!Found.Contains(Id) || !Definition->ResolveExpedition(Id, Spec, Error)
            || Spec.RegionId != Found.FindChecked(Id)->RegionId) return false;
    }
    if (!Controller.RegisterMountedCamp(*Level)) return false;
    Catalog = Definition;
    Anchors = MoveTemp(Found);
    Entrance = Anchors.FindRef(SelectedDoor);
    for (auto& Pair : Anchors)
    {
        auto* A = Pair.Value.Get();
        auto* Panel = NewObject<UBoxComponent>(A, NAME_None, RF_Transient);
        Panel->InitBoxExtent(FVector(20,400,150));
        Panel->SetWorldLocation(A->GetActorLocation() + FVector(0,0,150));
        Panel->SetCollisionProfileName(TEXT("BlockAll"));
        Panel->SetGenerateOverlapEvents(false);
        Panel->SetCanEverAffectNavigation(false);
        if (Pair.Key == SelectedDoor) Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Panel->RegisterComponent();
        ClosedPanels.Add(Pair.Key, Panel);
    }
    if (TravelTrace.bInbound) TravelTrace.Mark(TEXT("support"));
    // First possession needs the full Camp before accepting any movement.
    if (!Requests && !bReturning) return BindCamp(Controller);
    return false;
}

void UGirlSaviorExpeditionTransitionSubsystem::ShowCampReturnFeedback(const FText& Message)
{
    TransferPrompt = Message;
    TransferUntil = GetWorld()->GetTimeSeconds() + 6.;
}

FName UGirlSaviorExpeditionTransitionSubsystem::GetAbandonableDoorId() const
{
    const auto* Player = Cast<AGirlSaviorCampPlayerController>(GetWorld()->GetFirstPlayerController());
    const APawn* Hero = Player ? Player->GetPawn().Get() : nullptr;
    FGirlSaviorDoorProjection Door;
    return Hero && bCampReady && Entrance.IsValid() && Player->GetCurrentPage() == EGirlSaviorCampPage::Walking
        && Entrance->Approach->Bounds.GetBox().IsInsideOrOn(Hero->GetActorLocation())
        && PassagePath.Station(Hero->GetActorLocation()) < 1100.
        && GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>()->PassageSession().Phase()
            == GirlSavior::Passage::EPhase::Camp
        && CanDepart(Door) && Door.Availability == EGirlSaviorVisitAvailability::Suspended ? Door.Door.DoorId : NAME_None;
}

bool UGirlSaviorExpeditionTransitionSubsystem::CanDepart(FGirlSaviorDoorProjection& Door) const
{
    const auto* Save = GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
    auto* Profile = GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    if (!bCampReady || !Entrance.IsValid() || !Catalog.IsValid() || !Profile || !GirlSavior::Story::IsStoryCampReady(State)
        || State->PendingExpeditionResultRunId.IsValid() || Save->HasUncertainWrite()
        || State->GetActiveExpeditionCheckpoint() || State->Visits.PendingTransfer() || !Catalog->WeaponTable
        || !State->Story.Checkpoint.SceneId.IsNone()) return false;
    Door = Save->ProjectVisitDoor(*Catalog, Entrance->MissionId);
    if ((Door.Availability != EGirlSaviorVisitAvailability::Available
        && Door.Availability != EGirlSaviorVisitAvailability::Suspended) || Door.Door.DoorId != Entrance->DoorId
        || !GirlSavior::Passage::IsPlayableDoor(Door.Door)) return false;
    if (Door.Availability == EGirlSaviorVisitAvailability::Available
        && Door.Door.Mode == EGirlSaviorExpeditionResultRunType::Hunt
        && !State->UnlockedWeaponIds.Contains(State->HuntTargetId)) return false;
    TArray<FGirlSaviorResolvedWeaponSlot> Slots;
    FText Error;
    if (!Profile->ValidateLoadout(*Catalog->WeaponTable, State->ConfirmedLoadout, Slots, Error)) return false;
    TSet<FName> Selected;
    for (FName Id : State->ConfirmedSupportIds)
    {
        if (Id.IsNone()) continue;
        const auto Offer = Catalog->FindOffer(Id);
        if (!Offer.Ability || !Offer.Heroine || !State->RescuedHeroineIds.Contains(Offer.Heroine->HeroineId)
            || Selected.Contains(Offer.Heroine->HeroineId)) return false;
        Selected.Add(Offer.Heroine->HeroineId);
    }
    // A delivered request no longer applies. It must not lock this repeatable entrance.
    return true;
}

void UGirlSaviorExpeditionTransitionSubsystem::ReleaseCamp(AGirlSaviorCampPlayerController& Controller)
{
    bCampReady = false;
    Entrance.Reset();
    Fronts.Reset();
    ClosedPanels.Reset();
    Anchors.Reset();
    Catalog.Reset();
    Controller.UnregisterMountedCamp();
    if (TravelTrace.bRunning && !TravelTrace.bInbound)
    {
        RetiringLevel = Camp;
        TravelTrace.Mark(TEXT("releaseRequest"));
    }
    ReleaseStream(Camp);
    UE_LOG(LogSeamless, Display, TEXT("Camp released behind midpoint"));
}

void UGirlSaviorExpeditionTransitionSubsystem::ReleaseDestination()
{
    Pending = {};
    HiddenRoute.Reset();
    HeldMovements.Reset();
    ClearGatewaySeals();
    bGatewayOnly = false;
    bFinalGateway = false;
    bDeposited = false;
    if (!bUseMock && !bLiveActive && !bCommitHeld)
    {
        if (StagedEncounter.IsValid()) StagedEncounter->CancelPassageAssembly();
        if (auto* Game = GetWorld()->GetGameInstance())
        {
            if (auto* Owner = Game->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>())
                Owner->CancelPassageLaunch(*GetWorld());
        }
    }
    if (WardExit.IsValid()) WardExit->DestroyComponent();
    WardExit.Reset();
    StagedEncounter.Reset();
    bPreparedLaunch = false;
    bActivationAttempted = false;
    bLiveReady = false;
    GateWaitStart = 0.;
    bMockReady = false;
    bStreamingFailed = false;
    if (Destination.IsValid() && TravelTrace.bInbound)
    {
        RetiringLevel = Destination;
        TravelTrace.Mark(TEXT("releaseRequest"));
    }
    ReleaseStream(Destination);
}

void UGirlSaviorExpeditionTransitionSubsystem::UpdateDestination(GirlSavior::Passage::FSession& Session)
{
    if (bStreamingFailed) return;
    auto* World = GetWorld();
    auto* Save = World->GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
    if (!Save || !Session.Accepts(Pending, *World, Save->GetCampaignId(), Save->GetGeneration()))
    {
        bStreamingFailed = true;
        return;
    }
    if (!bUseMock)
    {
        UpdateLiveDestination(false);
        return;
    }
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (bMockReady) return;
    if (bInjectFaults && Requests == 1)
    {
        StaleResponse = Pending;
        bStreamingFailed = true;
        UE_LOG(LogSeamless, Display, TEXT("Injected destination failure"));
        return;
    }
    if (StaleResponse.TransitionId.IsValid())
    {
        if (Session.Accepts(StaleResponse, *World, Save->GetCampaignId(), Save->GetGeneration()))
        {
            UE_LOG(LogSeamless, Error, TEXT("Accepted expired response"));
            bStreamingFailed = true;
            return;
        }
        StaleResponse = {};
        UE_LOG(LogSeamless, Display, TEXT("Ignored expired response"));
    }
    if (!Destination.IsValid())
    {
        bool bStarted = false;
        Destination = ULevelStreamingDynamic::LoadLevelInstance(World, TEXT("/Game/Maps/TestMaps/SeamlessMock"),
            FVector::ZeroVector, FRotator::ZeroRotator, bStarted);
        if (!bStarted || !Destination.IsValid()) { bStreamingFailed = true; return; }
    }
    if (Destination->IsLevelVisible() && SupportedJoin(*Gates[3].Door, *World->GetFirstPlayerController()->GetPawn()))
    {
        bMockReady = true;
        UE_LOG(LogSeamless, Display, TEXT("Mock supported after %.3fs transition=%s"),
            World->GetTimeSeconds() - RequestedAt, *Pending.TransitionId.ToString());
    }
    else if (World->GetTimeSeconds() - RequestedAt > 12.) bStreamingFailed = true;
#endif
}

void UGirlSaviorExpeditionTransitionSubsystem::BeginNavigationWindowUpdate(ARecastNavMesh& Mesh)
{
    if (WindowMesh.Get() != &Mesh)
    {
        WindowMesh = &Mesh;
        // UE 5.9 caps the generator at twice the task-graph worker count at
        // initialization. The runtime setter bypasses that cap even on reset.
        const int32 Configured = Mesh.GetMaxSimultaneousTileGenerationJobsCount();
        NormalJobLimit = FMath::Min(Configured, FMath::Max(1, FTaskGraphInterface::Get().GetNumWorkerThreads() * 2));
        WindowJobLimit = FMath::Min(Configured, 256);
    }
    // A window shift invalidates thousands of empty tiles. Drain those in bounded
    // batches while the far door is locked, then restore the normal worker limit.
    if (WindowJobLimit > NormalJobLimit) Mesh.SetMaxSimultaneousTileGenerationJobsCount(WindowJobLimit);
    WindowChangeFrame = GFrameCounter;
    WindowChangeSeconds = FPlatformTime::Seconds();
    NextNavigationSample = WindowChangeSeconds;
}

void UGirlSaviorExpeditionTransitionSubsystem::PollNavigationWindowUpdate()
{
    if (!WindowMesh.IsValid() || WindowChangeSeconds == 0. || GFrameCounter <= WindowChangeFrame + 2) return;
    auto* Navigation = UNavigationSystemV1::GetCurrent(GetWorld());
    if (!Navigation) return;
    const int32 Remaining = Navigation->GetNumRemainingBuildTasks();
    const double Now = FPlatformTime::Seconds();
    const bool bFinished = !Remaining && !Navigation->GetNumDirtyAreas()
        && !UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(GetWorld());
    if (bFinished || Now >= NextNavigationSample)
    {
        UE_LOG(LogSeamless, Display, TEXT("Window update elapsed=%.3f limit=%d pending=%d dirty=%d activeTiles=%d finished=%d"),
            Now - WindowChangeSeconds, WindowJobLimit, Remaining, Navigation->GetNumDirtyAreas(),
            WindowMesh->GetNumActiveTiles(), bFinished);
        NextNavigationSample = Now + 1.;
    }
    if (bFinished)
    {
        if (WindowJobLimit > NormalJobLimit) WindowMesh->SetMaxSimultaneousTileGenerationJobsCount(NormalJobLimit);
        WindowChangeSeconds = 0.;
    }
}

void UGirlSaviorExpeditionTransitionSubsystem::Tick(float DeltaSeconds)
{
    using namespace GirlSavior::Passage;
    auto* World = GetWorld();
    if (CampSource.IsNull() || !World || World->bIsTearingDown) return;
    PollNavigationWindowUpdate();
    if (RespawnAt >= 0.)
    {
        if (auto* Player = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController())) TickDefeatReturn(*Player);
        return;
    }
    auto* Controller = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
    auto* Hero = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
    if (!Hero || !World->GetGameInstance()) return;
    auto& Session = World->GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>()->PassageSession();
    TravelTrace.Station = PassagePath.Station(Hero->GetActorLocation()) - 1100.;
    Metrics.Tick(*World, TravelTrace.TransitionId, bExchanging ? 6 : int32(Session.Phase()), TravelTrace.Station);
    PassageAudio.Tick(*World, TravelTrace.Station, bLiveActive);
    if (TravelTrace.bRunning && TravelTrace.Recorded.Contains(TEXT("releaseRequest"))
        && (!RetiringLevel.IsValid() || !RetiringLevel->GetLoadedLevel()))
        TravelTrace.Mark(TEXT("oldReleased"));
    if (bLiveActive) return;
    TRACE_CPUPROFILER_EVENT_SCOPE(GS61_Transition);
    ON_SCOPE_EXIT { if (!World->bIsTearingDown) UpdatePassageVisibility(*Controller); };
    if (!bBound)
    {
        bBound = BindRoute(*Controller);
        if (!bBound) return;
    }
    if (bContinueActive)
    {
        TickContinue(*Controller, *Hero);
        return;
    }
    if (bExchanging)
    {
        TickExchange(*Controller, *Hero);
        return;
    }
    if (!bCampReady && Camp.IsValid())
    {
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
        if (bInjectFaults && Requests == 2 && !bRemountFaultUsed)
        {
            bRemountFaultUsed = true;
            CampRequestedAt = World->GetTimeSeconds() - 9.;
            UE_LOG(LogSeamless, Display, TEXT("Injected Camp visibility timeout"));
        }
        else
#endif
        {
            if (TravelTrace.bInbound && Camp->IsLevelVisible()) TravelTrace.Mark(TEXT("resident"));
            bCampReady = BindCamp(*Controller);
        }
        if (bCampReady)
        {
            bRetryingCamp = false;
            CampRetries = 0;
            if (TravelTrace.bInbound)
            {
                TravelTrace.Mark(TEXT("registered"));
                TravelTrace.Mark(TEXT("ready"));
            }
        }
        else if (Requests > 0 && World->GetTimeSeconds() - CampRequestedAt > 8.)
        {
            // The resident gallery is still behind a locked midpoint. A failed handle is never reused.
            ReleaseCamp(*Controller);
            bRetryingCamp = true;
            ++CampRetries;
            NextMountAt = World->GetTimeSeconds() + 1.;
        }
    }

    const double Now = World->GetTimeSeconds();
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (!bFixtureReady && bCampReady && !bUseMock)
    {
        auto* Save = World->GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
        if (!Save || !Save->GetCommittedCampaignState()) return;
        bFixtureReady = true;
        FText Error;
        // Establish level before the roster adds teaching, purchases or rescue history.
        if (!bColdRead && !FParse::Param(FCommandLine::Get(), TEXT("Passage60Source")) && (bRescue || FParse::Param(FCommandLine::Get(), TEXT("Passage57Max")))
            && !Save->PreparePassage57Fixture(*Catalog, bRescue, Error))
        {
            FailPassage(TEXT("profile"), Error);
            return;
        }
        FString Case;
        if (FParse::Param(FCommandLine::Get(), TEXT("Passage60Walk"))
            && FParse::Value(FCommandLine::Get(), TEXT("Passage60Case="), Case))
        {
            if (Save->UsesIsolatedCampaignStorage())
            {
                bControlLane = FParse::Param(FCommandLine::Get(), TEXT("Passage61Control"));
                bLateNavigation = FParse::Param(FCommandLine::Get(), TEXT("Passage61Delay"));
                if (Torch.IsValid() && FParse::Param(FCommandLine::Get(), TEXT("Passage61Bright")))
                    Torch->SetAttenuationRadius(Hero->TorchSettings->ExtendedRadiusCm);
            }
            const int32 Index = Case == TEXT("Liora") ? 0 : Case == TEXT("Hunt") ? 1 : Case == TEXT("Recon") ? 2
                : Case == TEXT("Borderland") ? 4 : Case.StartsWith(TEXT("Vault")) ? 5 : Case.StartsWith(TEXT("Guardroom")) ? 6 : 3;
            if (!Save->PrepareRosterFixture(*Catalog, EntranceRoster()[Index].Mission, Case.EndsWith(TEXT("Replay")), Error))
                FailPassage(TEXT("roster fixture"), Error);
        }
        RequestedAt = Now;
    }
    if (bColdRead)
    {
        if (bFixtureReady && !bStreamingFailed && !bLiveReady) UpdateLiveDestination(true);
        return;
    }
#endif
    RefreshEntrance(Hero->GetActorLocation());
    const FVector Local = Gates[0].Art->GetActorTransform().InverseTransformPosition(Hero->GetActorLocation());
    const double D = PassagePath.Station(Hero->GetActorLocation()) - 1100.;
    const double Radius = Hero->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const FVector2D Position(D, Local.Y);
    const FVector2D Prior = Previous.Get(Position);
    const double Prev = Prior.X;
    Previous = Position;
    UpdateLighting(D);

    FText Prompt;
    bool bEntry = false;
    bool bMid = false;
    bool bRear = false;
    bool bFront = false;
    if (Session.Phase() == EPhase::Camp)
    {
        if (bCampReady && bTerminalReturn)
        {
            bTerminalReturn = false;
            Controller->ShowPendingCampReceipt();
        }
        if (bCampReady) AcknowledgeArrival();
        FGirlSaviorDoorProjection View;
        const bool bApproach = Entrance.IsValid() && Entrance->Approach->Bounds.GetBox().IsInsideOrOn(Hero->GetActorLocation());
        bEntry = (bApproach || D >= -50.) && Controller->GetCurrentPage() == EGirlSaviorCampPage::Walking && CanDepart(View);
        if (bCampReady && !bUseMock && !Preload.IsValid() && D > -1350. && D <= 0. && FMath::Abs(Local.Y) <= 345.)
        {
            FGirlSaviorDoorProjection PrefetchView;
            if (const auto* Row = FindEntrance(SelectedDoor); Row && (bEntry || CanDepart(PrefetchView)))
            {
                const FSoftObjectPath Shell(Row->Package() + TEXT(".") + Row->Shell);
                TravelTrace.Prefetch();
                Preload = UAssetManager::GetStreamableManager().RequestAsyncLoad(Shell, FStreamableDelegate());
            }
        }
        else if (D < -1500. && Preload.IsValid())
        {
            Preload->CancelHandle();
            Preload.Reset();
            TravelTrace.PrefetchTime = 0.;
        }
        if (bApproach && bCampReady && Catalog.IsValid())
        {
            if (bEntry && (SummaryGeneration != View.Generation || SummaryCampaign != View.CampaignId))
            {
                const auto* State = World->GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>()->GetCommittedCampaignState();
                TArray<FText> Names;
                const auto& Loadout = State->ConfirmedLoadout;
                for (FName Id : {Loadout.Slot1, Loadout.Slot2, Loadout.Slot3})
                {
                    if (Id.IsNone()) continue;
                    if (const auto* Row = Catalog->WeaponTable->FindRow<FGirlSaviorWeaponRow>(Id, TEXT("Entrance"), false))
                        Names.Add(Row->DisplayName);
                }
                for (FName Id : State->ConfirmedSupportIds)
                {
                    if (const auto* Heroine = Catalog->FindOffer(Id).Heroine) Names.Add(Heroine->DisplayName);
                }
                if (View.Door.Mode == EGirlSaviorExpeditionResultRunType::ResourceGathering && State->bSearchForLioraRing
                    && GirlSavior::Story::CanSearchForLioraCopperRing(*State)
                    && !State->Visits.FindRequestReservation(GirlSavior::ExpeditionRequests::LioraCopperRingId, State->GetActiveExpeditionCheckpoint()).IsValid())
                    Names.Add(LOCTEXT("Ring", "Кольцо Лиоры"));
                DoorSummary = FText::Join(LOCTEXT("Separator", " · "), Names);
                SummaryCampaign = View.CampaignId;
                SummaryGeneration = View.Generation;
            }
            const auto* State = World->GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>()->GetCommittedCampaignState();
            const auto& Id = Entrance->MissionId;
            FGirlSaviorExpeditionSpec Spec;
            FText Error;
            if (Catalog->ResolveExpedition(Id, Spec, Error))
            {
                const bool bReplay = View.Door.Mode == EGirlSaviorExpeditionResultRunType::ResourceReplay;
                const FText Name = bReplay ? FText::Format(LOCTEXT("Replay", "Сбор · {0}"), Spec.DisplayName) : Spec.DisplayName;
                const FText Region = Entrance->RegionId == TEXT("Abyss.Start") ? LOCTEXT("Start", "Стартовый район") : LOCTEXT("Border", "Пограничье");
                if (bEntry)
                {
                    FText Goal;
                    switch (View.Door.Mode)
                    {
                    case EMode::Weapon:
                        if (const auto* Item = Catalog->WeaponTable->FindRow<FGirlSaviorWeaponRow>(Spec.RewardWeaponId, TEXT("Door reward"), false))
                            Goal = FText::Format(LOCTEXT("FindAndDeliver", "Пройдите охрану и вынесите оружие · {0}"), Item->DisplayName);
                        break;
                    case EMode::ResourceReplay: Goal = LOCTEXT("ClearLocation", "Зачистите зал и заберите припасы"); break;
                    case EMode::HeroineRescue: Goal = LOCTEXT("Evacuate", "Защитите портал до эвакуации"); break;
                    case EMode::Hunt: Goal = LOCTEXT("HuntGoal", "Победите отмеченную цель · Деталь оружия"); break;
                    case EMode::Reconnaissance: Goal = LOCTEXT("Survey", "Два ориентира · Вынесите карту"); break;
                    case EMode::ResourceGathering: Goal = LOCTEXT("GatherGoal", "Материалы · Откройте два тайника"); break;
                    default: break;
                    }
                    const FText Risk = View.Door.Mode == EMode::Hunt ? LOCTEXT("HuntDanger", "Опасность — цель охоты")
                        : LOCTEXT("GuardDanger", "На пути враги");
                    if (View.Availability == EGirlSaviorVisitAvailability::Suspended)
                    {
                        const auto& Objective = View.Objective;
                        const FText Progress = Objective.TargetCount > 0
                            ? FText::Format(LOCTEXT("Counts", "{0}/{1}"), FText::AsNumber(Objective.CurrentCount),
                                FText::AsNumber(Objective.TargetCount)) : LOCTEXT("Held", "поход отложен");
                        Prompt = FText::Format(LOCTEXT("ResumeAtAnchor",
                            "{0} · {1} · {2}\n{3} · {4}\n{5}\nВойдите, чтобы продолжить · [{6}] Отказаться · [{7}] Подготовка"),
                            Region, Name, Progress, Goal, Risk, DoorSummary, Controller->GetCampAbandonKeyText(),
                            Controller->GetCampPreparationKeyText());
                    }
                    else
                    {
                        Prompt = FText::Format(LOCTEXT("ReadyAtAnchor", "{0} · {1} · [{4}] Подготовка\n{2} · {5}\n{3}"),
                            Region, Name, Goal, DoorSummary, Controller->GetCampPreparationKeyText(), Risk);
                    }
                }
                else
                {
                    FText Reason = LOCTEXT("NotReady", "Проверьте подготовку у Стола");
                    if (View.Availability == EGirlSaviorVisitAvailability::Completed) Reason = LOCTEXT("CompleteDoor", "Задание выполнено");
                    else if (View.Availability == EGirlSaviorVisitAvailability::Unavailable) Reason = LOCTEXT("UnavailableDoor", "Проход временно недоступен");
                    else if (View.Availability == EGirlSaviorVisitAvailability::Locked)
                    {
                        if (Id == TEXT("Hunt.Stonebreaker")) Reason = LOCTEXT("HuntLock", "Сначала спасите Лиору");
                        else if (Id == TEXT("Reconnaissance.Borderland")) Reason = LOCTEXT("ReconLock", "Постройте Стол II");
                        else if (Id == TEXT("ResourceGathering.Borderland")) Reason = LOCTEXT("RegionLock", "Принесите карту Пограничья");
                    }
                    else if (Id == TEXT("Hunt.Stonebreaker") && State && State->HuntTargetId.IsNone())
                        Reason = LOCTEXT("HuntTarget", "[E] Выберите оружие для награды");
                    Prompt = FText::Format(LOCTEXT("UnavailableAtAnchor", "{0} · {1}\n{2}"), Region, Name, Reason);
                }
            }
        }
        if (Controller->GetCurrentPage() != EGirlSaviorCampPage::Walking) Prompt = FText::GetEmpty();
        else if (Now < TransferUntil) Prompt = TransferPrompt;
        if (D > 68. && !Outward.bEntering && Session.Phase() == EPhase::Camp)
        {
            bEntry = bCampReady;
            Prompt = LOCTEXT("BackToEntry", "Вернитесь за порог и проверьте подготовку.");
        }
        const bool bAtPlane = Prev <= 0. && D > 0.;
        const bool bValidLane = !bAtPlane || CrossesOpening(Prior, Position, Radius);
        if (bValidLane && Outward.Observe(Prev, D, Radius, 32.)
            && Gates[0].Door->IsOpen() && bEntry && Session.Begin(*World, View, Entrance->DoorId))
        {
            if (View.Availability == EGirlSaviorVisitAvailability::Available && !bUseMock)
            {
                // The old far end can now be straightened behind the closed midpoint.
                PlacePassage(PassagePath.Camp, false);
                StartingSocket = PassagePath.Camp.TransformPosition(FVector(7100.,245.,0.));
            }
            ++Requests;
            if (Requests > 1) InjectedFault.Reset();
            UE_LOG(LogSeamless, Display, TEXT("GS60 door=%s mode=%d"), *SelectedDoor.ToString(), int32(View.Door.Mode));
            DirectionPivotCm = D;
            Pending = Session.Ticket();
            TravelTrace.Begin(Pending, false);
            TravelTrace.Mark(TEXT("selection"));
            DelayedReadyAt = 0.;
            PassageFailure = FText::GetEmpty();
            RequestedAt = Now;
            bReturning = false;
            UE_LOG(LogSeamless, Display, TEXT("Outbound %d transition=%s run=%s generation=%lld"),
                Requests, *Pending.TransitionId.ToString(), *Pending.Visit.RunId.ToString(), Pending.Generation);
        }
    }

    if (Session.Phase() != EPhase::Camp)
    {
        const bool bOut = Session.Phase() == EPhase::Outbound;
        if (!bControlLane && !bCommitHeld && !bDeposited && !bGatewayOnly
            && (bOut || Session.Phase() == EPhase::IsolatedEntry)) UpdateDestination(Session);
        if (!bUseMock && !bLiveReady && D > 4660. && GateWaitStart == 0.) GateWaitStart = Now;
        // A change of walking direction preloads the other side. Only a complete crossing
        // back into Camp cancels the ticket, so turning around in either gallery is reversible.
        if (bOut)
        {
            DirectionPivotCm = bReturning ? FMath::Min(DirectionPivotCm, D) : FMath::Max(DirectionPivotCm, D);
            if (FMath::Abs(DirectionPivotCm - D) > 85.)
            {
                bReturning = !bReturning;
                DirectionPivotCm = D;
            }
        }
        if (!bControlLane && bOut && D > 2900. && !bReturning && Camp.IsValid() && bCampReady && !IsGateOpen(1) && !IsGateMoving(1))
        {
            ReleaseCamp(*Controller);
        }
        if (bOut && !bReturning && D > 4800. + Radius + 38. && D < 6000.)
        {
            TravelTrace.Mark(TEXT("heroInside"));
            Session.Advance(EPhase::IsolatedEntry);
            UE_LOG(LogSeamless, Display, TEXT("Isolated entry at %.1f"), D);
        }
        if (Session.Phase() == EPhase::IsolatedEntry)
        {
            if (!bUseMock && bLiveReady && !bStreamingFailed && Gates[3].Door->IsOpen()
                && (D > 6235. || bCommitHeld))
            {
                if (bGatewayOnly)
                {
                    Gates[3].Set(false, Now, D - 6000., Radius);
                    bExchanging = true;
                    ExchangeStarted = Now;
                    Controller->ShowPassagePrompt(LOCTEXT("RearRestore", "Восстанавливаем проход к началу вылазки…"));
                    return;
                }
                ActivateArrival(*Controller, *Hero);
                if (bLiveActive)
                {
                    Session.Advance(EPhase::Active);
                    Gates[3].Set(false, Now, D - 6000., Radius);
                    return;
                }
            }
            else if (bUseMock && D > 6000. + Radius + 38. && Gates[3].Door->IsOpen())
            {
                Session.Advance(EPhase::Active);
                UE_LOG(LogSeamless, Display, TEXT("Mock arrival at %.1f"), D);
            }
            else if ((D < 5190. && D + .1 < Prev) || (bStreamingFailed && D < 5870.))
            {
                bReturning = true;
                DirectionPivotCm = D;
                Session.Advance(bStreamingFailed ? EPhase::Inbound : EPhase::Outbound);
            }
        }
        if (Session.Phase() == EPhase::Active && D < 6000. - Radius - 38.)
        {
            Session.Advance(EPhase::IsolatedReturn);
            bReturning = true;
            UE_LOG(LogSeamless, Display, TEXT("Isolated return at %.1f"), D);
        }
        if (Session.Phase() == EPhase::IsolatedReturn && !IsGateOpen(3) && !IsGateMoving(3) && (!bDeposited || D < 5610.))
        {
            Session.Advance(EPhase::Inbound);
        }
        if (Session.Phase() == EPhase::Inbound && Destination.IsValid() && !IsGateOpen(3) && !IsGateMoving(3) && D < 5850.)
        {
            ReleaseDestination();
        }

        if (CampRetries >= 2)
        {
            if (D < 2750.) bMountRequiresRetreat = true;
            if (bMountRequiresRetreat && D > 3250.)
            {
                CampRetries = 0;
                bMountRequiresRetreat = false;
            }
        }
        if (!Camp.IsValid() && (bReturning || D <= 2700.) && Now >= NextMountAt && CampRetries < 2)
        {
            bool bStarted = false;
            if (TravelTrace.bInbound) TravelTrace.Mark(TEXT("prefetch"));
            CampRequestedAt = Now;
            Camp = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(World, CampSource,
                CampOrigin, FRotator::ZeroRotator, bStarted);
            if (!bStarted || !Camp.IsValid())
            {
                bRetryingCamp = true;
                ++CampRetries;
                NextMountAt = Now + 1.;
            }
        }

        bEntry = bCampReady && D < 1600.;
        bMid = bCampReady && D > 1500. && (D < 2680. || (bReturning && D < 3550.))
            && !IsGateOpen(2) && !IsGateMoving(2);
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
        if (bInjectFaults && Requests == 2 && !bReturning && Now - RequestedAt < 5.2) bMid = false;
#endif
        if (bLateNavigation && bOut && D > 4600. && DelayedReadyAt == 0.) DelayedReadyAt = Now + 1.5;
        const bool bReady = bControlLane || (bUseMock ? bMockReady : bLiveReady)
            && (!bLateNavigation || (DelayedReadyAt > 0. && Now >= DelayedReadyAt));
        if (bReady && bOut) TravelTrace.Mark(TEXT("ready"));
        Gates[2].Art->SetWaiting(bOut && !bReady && !bStreamingFailed && !bReturning && D > 3600.);
        Gates[1].Art->SetWaiting(bReturning && !bCampReady && D < 3350.);
        // A 35-degree view still projects the opaque near leaf across the pawn just
        // after the crossing. Hold the occupied side until the pawn clears that view.
        const bool bLeavingRear = Session.Phase() == EPhase::IsolatedEntry && D < 5190. && IsGateOpen(2);
        bRear = (bLeavingRear || (Session.Phase() == EPhase::Outbound && bReady && !bStreamingFailed)
            || Session.Phase() == EPhase::Inbound) && D > 3950. && !IsGateOpen(1) && !IsGateMoving(1) && !IsGateOpen(3) && !IsGateMoving(3);
        bFront = ((Session.Phase() == EPhase::IsolatedEntry || Session.Phase() == EPhase::Active)
            && bReady && !bControlLane) || (bDeposited && D >= 5610.);
        bFront = bFront && !IsGateOpen(2) && !IsGateMoving(2);
        if (bCommitHeld) Prompt = LOCTEXT("VerifyVisit", "Проверяем сохранение похода…");
        else if (CampRetries >= 2) Prompt = LOCTEXT("MountFailed", "Лагерь недоступен. Отойдите от средней двери на десять шагов для повтора.");
        else if (bRetryingCamp) Prompt = LOCTEXT("CampRetry", "Повторяем загрузку Лагеря…");
        else if (bStreamingFailed) Prompt = PassageFailure.IsEmpty()
            ? LOCTEXT("WalkBack", "Проход недоступен. Вернитесь к Костру и войдите снова.") : PassageFailure;
        else if (bTerminalReturn) Prompt = LOCTEXT("TerminalHomeward", "Вылазка завершена · Вернитесь к Костру");
        else if (bDeposited) Prompt = LOCTEXT("Homeward", "Поход отложен · Идите через проход к Костру");
        else if (bOut && !bReady && D > 3600.) Prompt = LOCTEXT("WaitForRoute", "Готовим путь. Можно вернуться к Костру.");
        else if (!bCampReady && D < 2800.) Prompt = LOCTEXT("Mount", "Открываем путь к Костру…");
        else if (Session.Phase() == EPhase::Active) Prompt = LOCTEXT("Arrival", "Проверка прохода · Вернитесь к Костру");
        else if (Session.Phase() == EPhase::Inbound) Prompt = LOCTEXT("Inbound", "Обратный путь к Костру");

        if (Inward.Observe(-Prev, -D, Radius, 32.) && bCampReady && Gates[0].Door->IsOpen())
        {
            if (Session.Phase() == EPhase::Outbound)
                UE_LOG(LogSeamless, Display, TEXT("Cancelled outward request at %.1f"), D);
            Session.Advance(EPhase::Inbound);
            ReleaseDestination();
            // The approach is a prompt volume, not a second threshold. Rearm here even
            // when the next input crosses outward again without ever leaving that volume.
            TravelTrace.Mark(TravelTrace.bInbound ? TEXT("camp") : TEXT("withdraw"));
            ++Returns;
            Session.Invalidate(*World);
            Outward = {};
            Inward = {};
            bReturning = false;
            Prompt = FText::GetEmpty();
            UE_LOG(LogSeamless, Display, TEXT("Returned %d at %.1f streams=%d"), Returns, D, World->GetStreamingLevels().Num());
        }
    }

    const bool bAway = Session.Phase() != EPhase::Camp && D > -Radius - 36.;
    Controller->SetPassageWalking(bAway, bAway && D > 0. && D < 4800.);
    Controller->ShowPassagePrompt(Prompt);
    const bool Open[] = {bEntry, bMid, bRear, bFront};
    for (int32 Index = 0; Index < 4; ++Index)
    {
        if (!Gates[Index].Door.IsValid()) continue;
        const FVector GateSpace = Gates[Index].Door->GetActorTransform().InverseTransformPosition(Hero->GetActorLocation());
        // Near a bend, path distance can differ from clearance of the moving leaves.
        const double Clearance = FMath::Abs(GateSpace.Y) <= 170. + Radius ? GateSpace.X : D - GatePlanes[Index];
        Gates[Index].Set(Open[Index], Now, Clearance, Radius);
    }
    if (TravelTrace.bRunning && Session.Phase() != EPhase::Camp)
    {
        const bool bIn = TravelTrace.bInbound;
        if (bIn && D <= 4800.) TravelTrace.Mark(TEXT("lane"));
        if (bIn && D < 5870.) TravelTrace.Mark(TEXT("heroInside"));
        if (IsGateOpen(1)) TravelTrace.Mark(TEXT("midOpen"));
        if (bIn ? D <= 2400. : D >= 2400.) TravelTrace.Mark(TEXT("midCross"));
        if (bIn ? D <= 600. : D >= 4200.) TravelTrace.Mark(TEXT("approach"));
        if (IsGateOpen(bIn ? 0 : 2)) TravelTrace.Mark(TEXT("clear"));
        if (IsGateOpen(3)) TravelTrace.Mark(TEXT("frontOpen"));
        if ((bIn ? D < 5610. : D > 5190.) && !IsGateOpen(bIn ? 3 : 2) && !IsGateMoving(bIn ? 3 : 2))
            TravelTrace.Mark(TEXT("sealed"));
    }
}

void UGirlSaviorExpeditionTransitionSubsystem::Deinitialize()
{
    ClearPassageVisibility();
    PassageAudio.Stop();
    Metrics.Flush();
    if (Preload.IsValid()) Preload->CancelHandle();
    if (auto* World = GetWorld(); World && !CampSource.IsNull())
    {
        if (auto* Game = World->GetGameInstance())
        {
            if (auto* Owner = Game->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>())
                Owner->PassageSession().Invalidate(*World);
        }
        Pending = {};
        if (auto* Controller = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController()))
            Controller->UnregisterMountedCamp();
        ReleaseDestination();
        ReleaseStream(Camp);
    }
    Super::Deinitialize();
}

void UGirlSaviorExpeditionTransitionSubsystem::FailPassage(const TCHAR* Stage, const FText& Reason)
{
    bStreamingFailed = true;
    TravelTrace.Mark(TEXT("failure"));
    PassageFailure = FText::Format(LOCTEXT("RouteBack", "{0} Вернитесь к Костру и войдите снова."),
        Reason.IsEmpty() ? LOCTEXT("NoPath", "Не удалось подготовить безопасный проход.") : Reason);
    UE_LOG(LogSeamless, Warning, TEXT("GS57 failure stage=%s transition=%s reason=%s"),
        Stage, *Pending.TransitionId.ToString(), *Reason.ToString());
}

void UGirlSaviorExpeditionTransitionSubsystem::UpdateLiveDestination(bool bCold)
{
    if (bLiveReady || bStreamingFailed) return;
    auto* World = GetWorld();
    auto* Owner = World->GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
    auto* Player = World->GetFirstPlayerController();
    auto* Hero = Cast<AGirlSaviorCharacter>(Player->GetPawn());
    const double Now = World->GetTimeSeconds();
    FText Error;
    if (Now - RequestedAt > 25.) { FailPassage(TEXT("watchdog"), Error); return; }
    if (!bPreparedLaunch)
    {
        if (InjectedFault == TEXT("Missing") || (!bContinueActive && !Catalog.IsValid())) { FailPassage(TEXT("catalog"), Error); return; }
        const double Start = FPlatformTime::Seconds();
        if (bContinueActive) bPreparedLaunch = Owner->GetPassageLaunch(*World) != nullptr;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
        else if (bCold) bPreparedLaunch = Owner->PreparePassageColdRead(*World, *Catalog, Error);
#endif
        else bPreparedLaunch = Owner->PreparePassageLaunch(*World, *Catalog, Pending, Error);
        if (!bPreparedLaunch) { FailPassage(TEXT("plan"), Error); return; }
        if (Owner->IsPassagePlanning()) { bPreparedLaunch = false; return; }
        const auto* Launch = Owner->GetPassageLaunch(*World);
        if (!Launch || !Launch->AssemblyRecord) { FailPassage(TEXT("record"), Error); return; }
        UE_LOG(LogSeamless, Display, TEXT("GS57 plan cold=%d run=%s rooms=%d seed=%d finalPollMs=%.2f"),
            bCold, *Launch->RunId.ToString(), Launch->AssemblyRecord->Layout.Rooms.Num(),
            Launch->AssemblyRecord->Layout.Request.Seed, 1000. * (FPlatformTime::Seconds() - Start));
        bool bStarted = false;
        TravelTrace.Mark(TEXT("geometry"));
        const auto* Binding = GirlSavior::Passage::FindEntrance(Launch->MissionId);
        if (!Binding) { FailPassage(TEXT("shell"), Error); return; }
        Destination = ULevelStreamingDynamic::LoadLevelInstance(World, Binding->Package(),
            FVector::ZeroVector, FRotator::ZeroRotator, bStarted);
        if (!bStarted || !Destination.IsValid()) FailPassage(TEXT("stream"), Error);
        return;
    }
    const auto* Launch = Owner->GetPassageLaunch(*World);
    if (!Hero || !Launch || !Destination.IsValid() || (!bCold && Launch->RunId != Pending.Visit.RunId))
    {
        FailPassage(TEXT("identity"), Error);
        return;
    }
    if (!Destination->IsLevelVisible()) return;
    TravelTrace.Mark(TEXT("shell"));
    if (!StagedEncounter.IsValid())
    {
        for (AActor* Actor : Destination->GetLoadedLevel()->Actors)
        {
            if (auto* Encounter = Cast<AGirlSaviorCombatEncounter>(Actor))
            {
                if (StagedEncounter.IsValid()) { FailPassage(TEXT("duplicate"), Error); return; }
                StagedEncounter = Encounter;
            }
        }
        const double Start = FPlatformTime::Seconds();
        if (!StagedEncounter.IsValid() || !StagedEncounter->BeginPassageAssembly(*Launch,
            FTransform(StartingSocket), Error))
        {
            FailPassage(TEXT("assembly"), Error);
            return;
        }
        AssemblyTime = FPlatformTime::Seconds();
        UE_LOG(LogSeamless, Display, TEXT("GS57 staged planAndStreamSeconds=%.3f queueMs=%.2f"),
            Now - RequestedAt, (AssemblyTime - Start) * 1000.);
        return;
    }
    if (!Preload.IsValid() || Preload->HasLoadCompleted()) TravelTrace.Mark(TEXT("resident"));
    const bool bReentry = !bCold && Pending.Visit.Number > 1;
    const auto Ready = StagedEncounter->PollPassageAssembly(*Hero, Error);
    if (StagedEncounter->HasStagedPassageGeometry()) TravelTrace.Mark(TEXT("registered"));
    if (bReentry && Ready != EGirlSaviorExpeditionLayoutReadiness::Failed)
    {
        if (StagedEncounter->HasStagedPassageGeometry())
        {
            HideOutsideGateway();
            if (!SealOtherOpenings() || !SupportedJoin(*Gates[3].Door, *Hero))
            {
                FailPassage(TEXT("gateway"), Error);
                return;
            }
            bGatewayOnly = bLiveReady = true;
            UE_LOG(LogSeamless, Display, TEXT("GS58 borrowed rear ready run=%s visit=%d"),
                *Pending.Visit.RunId.ToString(), Pending.Visit.Number);
        }
        return;
    }
    if (Ready == EGirlSaviorExpeditionLayoutReadiness::Pending) return;
    if (Ready != EGirlSaviorExpeditionLayoutReadiness::Ready || InjectedFault == TEXT("Nav")
        || !SupportedJoin(*Gates[3].Door, *Hero))
    {
        FailPassage(TEXT("navigation"), Error);
        return;
    }
    const auto* Ward = StagedEncounter->SafeArea.Get();
    if (!Ward || !Ward->SafeVolume) { FailPassage(TEXT("ward"), Error); return; }
    // Keep the entire front of the ward sealed as long as a rejected or uncertain visit could still return.
    auto* Barrier = NewObject<UBoxComponent>(StagedEncounter.Get(), NAME_None, RF_Transient);
    const auto& Box = Ward->SafeVolume->Bounds.GetBox();
    Barrier->SetWorldLocation(Box.GetCenter() + FVector(Box.GetExtent().X - 10., 0., 0.));
    Barrier->InitBoxExtent(FVector(10., Box.GetExtent().Y + 40., 240.));
    Barrier->SetCanEverAffectNavigation(false);
    Barrier->SetGenerateOverlapEvents(false);
    Barrier->SetCollisionResponseToAllChannels(ECR_Ignore);
    Barrier->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Barrier->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Barrier->RegisterComponent();
    WardExit = Barrier;
    TravelTrace.Mark(TEXT("nav"));
    bLiveReady = true;
    UE_LOG(LogSeamless, Display, TEXT("GS57 entry=%s"), *StagedEncounter->GetPassageEntryTransform().ToString());
    UE_LOG(LogSeamless, Display, TEXT("GS57 ready run=%s sources=%d registrationAndNavSeconds=%.3f gateWait=%.3f cold=%d"),
        *Launch->RunId.ToString(), Launch->AssemblyRecord->Sources.Num(), FPlatformTime::Seconds() - AssemblyTime,
        GateWaitStart > 0. ? Now - GateWaitStart : 0., bCold);
}

void UGirlSaviorExpeditionTransitionSubsystem::ActivateArrival(AGirlSaviorCampPlayerController& Controller,
    AGirlSaviorCharacter& Hero)
{
    if (!StagedEncounter.IsValid() || !StagedEncounter->SafeArea || !StagedEncounter->SafeArea->SafeVolume) return;
    const auto& Bounds = StagedEncounter->SafeArea->SafeVolume->Bounds.GetBox();
    if (Pending.Visit.Number <= 1 && !Bounds.IsInsideOrOn(Hero.GetCapsuleComponent()->Bounds.GetBox())) return;
    auto* Save = GetWorld()->GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
    if (!bActivationAttempted)
    {
        bActivationAttempted = true;
        Controller.SetGameplayInputAvailable(false);
        Hero.GetDamageReceiver()->DamageAdmission.Unbind();
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
        if (InjectedFault == TEXT("Write")) Save->SetBankWriteFailureForTests(Pending.CampaignId, true);
        if (InjectedFault == TEXT("Lost")) Save->LoseNextVisitReadbackForTest();
#endif
    }
    FText Error;
    const double Start = FPlatformTime::Seconds();
    const auto Result = StagedEncounter->TryActivatePassage(Hero, Error);
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (InjectedFault == TEXT("Write")) Save->SetBankWriteFailureForTests(Pending.CampaignId, false);
#endif
    bCommitHeld = Result == EGirlSaviorCampaignCommitResult::Uncertain;
    UE_LOG(LogSeamless, Display, TEXT("GS57 commit result=%d generation=%lld commitMs=%.2f fault=%s detail=%s"),
        int32(Result), Save->GetGeneration(), 1000. * (FPlatformTime::Seconds() - Start), *InjectedFault, *Error.ToString());
    if (bCommitHeld) return;
    if (Result != EGirlSaviorCampaignCommitResult::Applied && Result != EGirlSaviorCampaignCommitResult::AlreadyApplied)
    {
        StagedEncounter->ReleaseRejectedPassageHero();
        Hero.GetDamageReceiver()->DamageAdmission.BindLambda([](const FGirlSaviorDamageSpec&)
        {
            return EGirlSaviorDamageOutcome::BlockedBySafeArea;
        });
        Controller.SetFireAllowed(false);
        Controller.SetGameplayInputAvailable(true);
        FailPassage(TEXT("checkpoint"), Error);
        return;
    }
    if (WardExit.IsValid()) WardExit->DestroyComponent();
    WardExit.Reset();
    TravelTrace.Mark(TEXT("commit"));
    bLiveActive = true;
    if (Torch.IsValid()) Torch->SetVisibility(false);
    Controller.EnterLiveExpedition();
    TravelTrace.Mark(TEXT("gameplay"));
    Preload.Reset();
}

#include "GirlSaviorPassageVisibility.inl"
#include "GirlSaviorEarlyGateway.inl"
#include "GirlSaviorTerminalPassage.inl"

#undef LOCTEXT_NAMESPACE
