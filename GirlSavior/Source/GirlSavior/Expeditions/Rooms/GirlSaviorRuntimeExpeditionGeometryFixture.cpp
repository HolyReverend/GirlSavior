#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionGeometryFixture.h"

#if !UE_BUILD_SHIPPING

#include "Expeditions/Rooms/GirlSaviorMissionRouteGenerator.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionStandard.h"
#include "Expeditions/Traps/GirlSaviorBetrayingFloor.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
using FGeometryFixtureSlot = FGirlSaviorRuntimeExpeditionSlotRule;
using EStatus = ERuntimeExpeditionLongProfileStatus;


struct FGeometryModuleRecipe
{
    FName TemplateId;
    FName VariantId;
    FIntPoint FootprintInGridSteps;
};

const FGeometryModuleRecipe SmallStraight{TEXT("Rescue.Room.SmallStraight"), TEXT("Rescue.Liora.Variant.SmallTransition"), FIntPoint(12, 12)};
const FGeometryModuleRecipe EarlyStraight{TEXT("Rescue.Room.SmallStraight"), TEXT("Runtime.Return.Early"), FIntPoint(12, 12)};
const FGeometryModuleRecipe EarlyTurn{TEXT("Rescue.Room.SmallTurn"), TEXT("Runtime.Return.Early"), FIntPoint(12, 12)};
const FGeometryModuleRecipe LargeStraight{TEXT("Rescue.Room.Straight"), TEXT("Rescue.Liora.Variant.RescueArena"), FIntPoint(24, 24)};
const FGeometryModuleRecipe Turn{TEXT("Rescue.Room.Turn"), TEXT("Rescue.Liora.Variant.EarlyExit"), FIntPoint(24, 24)};
const FGeometryModuleRecipe Junction{TEXT("Rescue.Room.MediumJunction"), TEXT("Rescue.Liora.Variant.WaveFreeFork"), FIntPoint(18, 18)};
const FGeometryModuleRecipe StartModule{TEXT("Rescue.Room.End"), TEXT("Rescue.Liora.Variant.Start"), FIntPoint(24, 24)};
const FGeometryModuleRecipe SideEnd{TEXT("Rescue.Room.MediumEnd"), TEXT("Rescue.Liora.Variant.PocketQuiet"), FIntPoint(18, 18)};
const FGeometryModuleRecipe FinalModule{TEXT("Rescue.Room.SmallEnd"), TEXT("Runtime.Return.Final"), FIntPoint(12, 12)};

struct FLongGeometryRecipe
{
    FGirlSaviorRuntimeExpeditionProfile Profile;
    TMap<FName, const FGeometryModuleRecipe*> Modules;

    void AddRoom(TArray<FGeometryFixtureSlot>& Section, FName RoomId, FName RoleId, const FGeometryModuleRecipe& Module)
    {
        Section.Add({RoleId, RoomId, RoomId, NAME_None});
        Modules.Add(RoomId, &Module);
    }
};

FName NumberedRoom(const TCHAR* Prefix, int32 Index)
{
    return FName(*FString::Printf(TEXT("%s%02d"), Prefix, Index));
}

FLongGeometryRecipe MakeWitnessRecipe(int32 PhysicalRoomCount, int32 PrimaryPathRoomCount, int32 AlternatePathRoomCount)
{
    FLongGeometryRecipe Recipe;
    auto& Profile = Recipe.Profile;
    Profile.ProfileId = PhysicalRoomCount == 18 ? TEXT("Runtime.Development.ShortGeometryWitness")
        : TEXT("Runtime.Development.LongGeometryWitness");
    Profile.Revision = 1;
    Profile.Mode = EGirlSaviorExpeditionMode::HeroineRescue;
    Profile.Size.bScalable = true;
    Profile.Size.Scale.StartingRoomCount = PhysicalRoomCount;
    Profile.Size.CompatibleRoomCounts = {PhysicalRoomCount};
    Profile.PrimaryPathRoomCount = PrimaryPathRoomCount;
    Profile.AlternatePathRoomCount = AlternatePathRoomCount;
    Profile.Milestones = {{TEXT("EarlyExit"), TEXT("Rescue")}, TEXT("Start"), TEXT("EarlyExit"),
        TEXT("Rescue"), TEXT("FinalExit"), TEXT("LongGeometryWitness.Gate.Final")};
    return Recipe;
}

FLongGeometryRecipe MakeShortWitnessRecipe()
{
    FLongGeometryRecipe Recipe = MakeWitnessRecipe(18, 13, 13);
    auto& Profile = Recipe.Profile;
    Recipe.AddRoom(Profile.Prefix, TEXT("Start"), TEXT("Start"), StartModule);
    Recipe.AddRoom(Profile.Prefix, TEXT("Introduction"), TEXT("Introduction"), LargeStraight);
    Recipe.AddRoom(Profile.Prefix, TEXT("EarlyHearth"), TEXT("Campfire"), LargeStraight);
    Recipe.AddRoom(Profile.Prefix, TEXT("EarlyExit"), TEXT("EarlyExit"), EarlyStraight);
    Recipe.AddRoom(Profile.Prefix, TEXT("SpurHost"), TEXT("SpurHost"), Junction);
    Recipe.AddRoom(Profile.Prefix, TEXT("Fork"), TEXT("Fork"), Junction);

    // The diagonal join keeps the two-room legs clear of each other without lengthening either path.
    Recipe.AddRoom(Profile.QuietLeg, TEXT("Quiet01"), TEXT("SmallTransition"), SmallStraight);
    Recipe.AddRoom(Profile.QuietLeg, TEXT("Quiet02"), TEXT("Passage"), Turn);
    Recipe.AddRoom(Profile.RiskLeg, TEXT("Risk01"), TEXT("Passage"), Turn);
    Recipe.AddRoom(Profile.RiskLeg, TEXT("Risk02"), TEXT("SmallTransition"), SmallStraight);

    Recipe.AddRoom(Profile.Suffix, TEXT("Merge"), TEXT("Merge"), Junction);
    Recipe.AddRoom(Profile.Suffix, TEXT("Approach"), TEXT("SmallTransition"), SmallStraight);
    Recipe.AddRoom(Profile.Suffix, TEXT("Rescue"), TEXT("RescueArena"), LargeStraight);
    Recipe.AddRoom(Profile.Suffix, TEXT("FinalPassage"), TEXT("SmallTransition"), SmallStraight);
    Recipe.AddRoom(Profile.Suffix, TEXT("FinalExit"), TEXT("FinalExit"), FinalModule);

    auto& Spur = Profile.Spurs.AddDefaulted_GetRef();
    Spur.HostSourceId = TEXT("SpurHost");
    Recipe.AddRoom(Spur.Rooms, TEXT("Side01_01"), TEXT("Passage"), Turn);
    Recipe.AddRoom(Spur.Rooms, TEXT("Side01_02"), TEXT("Passage"), LargeStraight);
    Recipe.AddRoom(Spur.Rooms, TEXT("Side01_03"), TEXT("Pocket"), SideEnd);
    return Recipe;
}

FLongGeometryRecipe MakeLongWitnessRecipe()
{
    FLongGeometryRecipe Recipe = MakeWitnessRecipe(50, 19, 23);
    auto& Profile = Recipe.Profile;
    Recipe.AddRoom(Profile.Prefix, TEXT("Start"), TEXT("Start"), StartModule);
    Recipe.AddRoom(Profile.Prefix, TEXT("Common01"), TEXT("SmallTransition"), SmallStraight);
    Recipe.AddRoom(Profile.Prefix, TEXT("Common02"), TEXT("Passage"), LargeStraight);
    Recipe.AddRoom(Profile.Prefix, TEXT("Common03"), TEXT("SmallTransition"), SmallStraight);
    Recipe.AddRoom(Profile.Prefix, TEXT("EarlyExit"), TEXT("EarlyExit"), EarlyTurn);
    Recipe.AddRoom(Profile.Prefix, TEXT("EarlyHearth"), TEXT("Campfire"), Turn);
    Recipe.AddRoom(Profile.Prefix, TEXT("Common06"), TEXT("SmallTransition"), SmallStraight);
    Recipe.AddRoom(Profile.Prefix, TEXT("Common07"), TEXT("SpurHost"), Junction);
    Recipe.AddRoom(Profile.Prefix, TEXT("Fork"), TEXT("Fork"), Junction);

    // From fork to merge the quiet lane spans 18 + 78 grid steps. The risk lane
    // spans 24 + 72 along its raised horizontal run, using the actual catalog footprints.
    Recipe.AddRoom(Profile.QuietLeg, TEXT("Quiet01"), TEXT("SmallTransition"), SmallStraight);
    Recipe.AddRoom(Profile.QuietLeg, TEXT("Quiet02"), TEXT("SmallTransition"), SmallStraight);
    Recipe.AddRoom(Profile.QuietLeg, TEXT("Quiet03"), TEXT("SpurHost"), Junction);
    Recipe.AddRoom(Profile.QuietLeg, TEXT("Quiet04"), TEXT("Quiet"), LargeStraight);
    Recipe.AddRoom(Profile.QuietLeg, TEXT("Quiet05"), TEXT("SmallTransition"), SmallStraight);

    Recipe.AddRoom(Profile.RiskLeg, TEXT("Risk01"), TEXT("SmallTransition"), SmallStraight);
    Recipe.AddRoom(Profile.RiskLeg, TEXT("Risk02"), TEXT("Passage"), Turn);
    for (int32 Index = 3; Index <= 7; ++Index)
    {
        const bool bSpurHost = Index == 4 || Index == 7;
        Recipe.AddRoom(Profile.RiskLeg, NumberedRoom(TEXT("Risk"), Index),
            bSpurHost ? TEXT("SpurHost") : TEXT("SmallTransition"), bSpurHost ? Junction : SmallStraight);
    }
    Recipe.AddRoom(Profile.RiskLeg, TEXT("Risk08"), TEXT("Passage"), Turn);
    Recipe.AddRoom(Profile.RiskLeg, TEXT("Risk09"), TEXT("SmallTransition"), SmallStraight);

    Recipe.AddRoom(Profile.Suffix, TEXT("Merge"), TEXT("Merge"), Junction);
    Recipe.AddRoom(Profile.Suffix, TEXT("LateHearth"), TEXT("Campfire"), LargeStraight);
    Recipe.AddRoom(Profile.Suffix, TEXT("Rescue"), TEXT("RescueArena"), LargeStraight);
    Recipe.AddRoom(Profile.Suffix, TEXT("FinalPassage"), TEXT("SmallTransition"), SmallStraight);
    Recipe.AddRoom(Profile.Suffix, TEXT("FinalExit"), TEXT("FinalExit"), FinalModule);

    const FName Hosts[] = {TEXT("Common07"), TEXT("Quiet03"), TEXT("Risk04"), TEXT("Risk07")};
    const int32 Depths[] = {5, 6, 5, 6};
    for (int32 SpurIndex = 0; SpurIndex < UE_ARRAY_COUNT(Hosts); ++SpurIndex)
    {
        auto& Spur = Profile.Spurs.AddDefaulted_GetRef();
        Spur.HostSourceId = Hosts[SpurIndex];
        for (int32 Index = 1; Index <= Depths[SpurIndex]; ++Index)
        {
            const FName RoomId(*FString::Printf(TEXT("Side%02d_%02d"), SpurIndex + 1, Index));
            const bool bEndpoint = Index == Depths[SpurIndex];
            Recipe.AddRoom(Spur.Rooms, RoomId, bEndpoint ? TEXT("Pocket") : TEXT("SmallTransition"),
                bEndpoint ? SideEnd : SmallStraight);
        }
    }
    return Recipe;
}

void ReserveDirections(FGirlSaviorRuntimeExpeditionContent& Content, TConstArrayView<FGeometryFixtureSlot> Section,
    const TCHAR* Headings, FName Previous = NAME_None, FName Next = NAME_None)
{
    const auto AddSeam = [&Content](FName From, FName To, TCHAR Heading)
    {
        const FIntPoint Direction = Heading == TEXT('E') ? FIntPoint(1, 0)
            : FIntPoint(0, Heading == TEXT('N') ? 1 : -1);
        Content.ReservedPassageDirections.FindOrAdd(From).Add(To, Direction);
    };
    for (const FGeometryFixtureSlot& Room : Section)
    {
        if (!Previous.IsNone())
        {
            AddSeam(Previous, Room.RoomId, *Headings++);
        }
        Previous = Room.RoomId;
    }
    if (!Next.IsNone())
    {
        AddSeam(Previous, Next, *Headings++);
    }
    check(*Headings == 0);
}

bool TryReadModuleSnapshot(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGeometryModuleRecipe& Recipe,
    FGirlSaviorRuntimeExpeditionModule& OutModule)
{
    const auto* Template = Catalog.Templates.FindByPredicate([&Recipe](const auto& Entry)
        { return Entry.TemplateId == Recipe.TemplateId; });
    const auto* Variant = Catalog.Variants.FindByPredicate([&Recipe](const auto& Entry)
        { return Entry.VariantId == Recipe.VariantId; });
    if (!Template || !Variant || Template->RegionId != Catalog.RegionId || !Variant->TemplateIds.Contains(Recipe.TemplateId)
        || Template->FootprintInGridSteps != Recipe.FootprintInGridSteps)
    {
        return false;
    }

    const UClass* ModuleClass = Template->ModuleClass.LoadSynchronous();
    const auto* Defaults = ModuleClass ? Cast<AGirlSaviorExpeditionRoomModule>(ModuleClass->GetDefaultObject()) : nullptr;
    if (!Defaults || Defaults->TemplateId != Template->TemplateId
        || Defaults->FootprintInGridSteps != Template->FootprintInGridSteps)
    {
        return false;
    }
    OutModule.ModuleClass = FSoftClassPath(Template->ModuleClass.ToSoftObjectPath().ToString());
    OutModule.Payload.TemplateId = Template->TemplateId;
    OutModule.Payload.VariantId = Variant->VariantId;
    OutModule.FootprintInGridSteps = Defaults->FootprintInGridSteps;
    OutModule.Openings = Defaults->Openings;
    OutModule.AllowedYawQuarterTurns = Defaults->AllowedYawQuarterTurns;
    OutModule.AllowedActiveOpeningSets = Defaults->AllowedActiveOpeningSets;
    OutModule.EligibleYawQuarterTurns = Variant->AllowedYawQuarterTurns;
    OutModule.EligibleActiveOpeningSets = Variant->ActiveOpeningSets;
    return true;
}
}

ERuntimeExpeditionLongProfileStatus BuildRuntimeExpeditionLongGeometryWitness(int32 Seed,
    FGirlSaviorRuntimeExpeditionPlan& OutPlan, FString& OutFailureReason, int32 PhysicalRoomCount)
{
    OutPlan = {};
    OutFailureReason.Reset();
    if (PhysicalRoomCount != 18 && PhysicalRoomCount != 50)
    {
        OutFailureReason = FString::Printf(TEXT("No saved-module geometry witness for %d physical rooms"), PhysicalRoomCount);
        return EStatus::UnsupportedRoomCount;
    }
    const auto CatalogPath = GirlSavior::ExpeditionAssembly::GetMissionCatalogSaveKey(TEXT("Rescue.Liora"));
    const auto* Catalog = GirlSavior::ExpeditionAssembly::LoadSavedGeneration(CatalogPath);
    if (!Catalog || !Catalog->Standard || Catalog->Standard->GridStepCm != 100.0)
    {
        OutFailureReason = FString::Printf(TEXT("The saved one-meter module catalog is unavailable: %s"), *CatalogPath.ToString());
        return EStatus::CatalogUnavailable;
    }

    const bool bShortWitness = PhysicalRoomCount == 18;
    FLongGeometryRecipe Recipe = bShortWitness ? MakeShortWitnessRecipe() : MakeLongWitnessRecipe();
    FGirlSaviorRuntimeExpeditionContent Content;
    Content.MissionId = Catalog->MissionId;
    Content.ObjectiveId = Catalog->ObjectiveId;
    Content.RegionId = Catalog->RegionId;
    Content.Mode = Recipe.Profile.Mode;
    Content.Catalog = GirlSavior::ExpeditionAssembly::GetCatalogSaveKey(Catalog);
    Content.Revision = Catalog->Revision;
    Content.ConnectionRules = FGirlSaviorRoomConnectionRules::FromStandard(*Catalog->Standard);
    Content.MinimumGridCorner = FIntPoint(-20, -120);
    Content.MaximumGridCorner = FIntPoint(360, 200);
    Content.ArchClass = FSoftClassPath(TEXT("/Script/Engine.TargetPoint"));
    Content.GateClass = FSoftClassPath(TEXT("/Script/GirlSavior.GirlSaviorCombatDoor"));
    Content.WallCapClass = FSoftClassPath(TEXT("/Script/Engine.StaticMeshActor"));
    Content.Milestones = Recipe.Profile.Milestones;

    const auto& Profile = Recipe.Profile;
    ReserveDirections(Content, Profile.Prefix, bShortWitness ? TEXT("EEEEE") : TEXT("EEEENEEE"));
    ReserveDirections(Content, Profile.QuietLeg, bShortWitness ? TEXT("EEN") : TEXT("EEEEEE"), TEXT("Fork"), TEXT("Merge"));
    ReserveDirections(Content, Profile.RiskLeg, bShortWitness ? TEXT("NEE") : TEXT("NNEEEEEESS"), TEXT("Fork"), TEXT("Merge"));
    ReserveDirections(Content, Profile.Suffix, TEXT("EEEE"));
    const auto AddSection = [&](TConstArrayView<FGeometryFixtureSlot> Section)
    {
        for (const FGeometryFixtureSlot& Room : Section)
        {
            auto& Module = Content.Modules.AddDefaulted_GetRef();
            const auto& ModuleRecipe = *Recipe.Modules.FindChecked(Room.RoomId);
            if (!TryReadModuleSnapshot(*Catalog, ModuleRecipe, Module))
            {
                OutFailureReason = FString::Printf(TEXT("Saved geometry is unavailable for %s (%s / %s)"),
                    *Room.RoomId.ToString(), *ModuleRecipe.TemplateId.ToString(), *ModuleRecipe.VariantId.ToString());
                return false;
            }
            // Witness roles reserve topology and facility locations. Wave and puzzle actors use a separate admission contract.
            Module.SourceId = Room.SourceId;
            Module.Payload.RoleId = Room.RoleId;
            Module.Payload.ObjectiveId = Room.SourceId == Profile.Milestones.ObjectiveSourceId
                ? Content.ObjectiveId : NAME_None;
        }
        return true;
    };
    if (!AddSection(Profile.Prefix) || !AddSection(Profile.QuietLeg) || !AddSection(Profile.RiskLeg)
        || !AddSection(Profile.Suffix))
    {
        return EStatus::CatalogUnavailable;
    }
    for (int32 Index = 0; Index < Profile.Spurs.Num(); ++Index)
    {
        const auto& Spur = Profile.Spurs[Index];
        const FString Headings = bShortWitness ? FString(TEXT("SEE"))
            : FString::ChrN(Spur.Rooms.Num(), Index < 2 ? TEXT('S') : TEXT('N'));
        ReserveDirections(Content, Spur.Rooms, *Headings, Spur.HostSourceId);
        if (!AddSection(Spur.Rooms))
        {
            return EStatus::CatalogUnavailable;
        }
    }

    FGirlSaviorRuntimeExpeditionRequest Request;
    Request.RegionId = Content.RegionId;
    Request.Assembly.MissionId = Content.MissionId;
    Request.Assembly.ObjectiveId = Content.ObjectiveId;
    Request.Assembly.Seed = Seed;
    Request.Assembly.Budget.Profile = Catalog->Profile;
    Request.Profile = MoveTemp(Recipe.Profile);
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!TryBuildRuntimeExpeditionPlan(Request, Content, OutPlan, Diagnostics))
    {
        OutFailureReason = FString::Printf(TEXT("%s (%s, attempts=%d, placements=%d)"), *Diagnostics.Reason,
            *Diagnostics.SubjectId.ToString(), Diagnostics.Attempts, Diagnostics.ExaminedPlacements);
        return EStatus::GeometryRejected;
    }
    return EStatus::GeometryFitPayloadsUnqualified;
}

namespace
{
DEFINE_LOG_CATEGORY_STATIC(LogRuntimeExpeditionLongWitness, Log, All);

bool CheckCookedModuleCollision(UWorld& World, const FGirlSaviorRuntimeExpeditionPlan& Plan,
    int32& OutMountedRooms, int32& OutCheckedPassages, FString& OutReason)
{
    const auto* Catalog = GirlSavior::ExpeditionAssembly::LoadSavedGeneration(Plan.Catalog);
    const auto* Capsule = GetDefault<AGirlSaviorCharacter>()->GetCapsuleComponent();
    if (!Catalog || !Catalog->Standard || !Capsule)
    {
        OutReason = TEXT("The witness is missing its connection standard or hero capsule.");
        return false;
    }

    const FVector Origin(200000.0, 200000.0, 1000.0);
    const double GridStepCm = Plan.Layout.GridStepCm;
    const auto ToWorld = [&](FIntPoint Point) { return Origin + FVector(Point.X * GridStepCm, Point.Y * GridStepCm, 0.0); };
    const auto Profile = Capsule->GetCollisionProfileName();
    const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const FVector CapsuleOffset(0, 0, HalfHeight + 2.5);
    const auto Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), HalfHeight);
    const auto HasFloor = [&](const FVector& Floor, const AGirlSaviorExpeditionRoomModule* ExpectedModule)
    {
        FHitResult Hit;
        return World.LineTraceSingleByProfile(Hit, Floor + FVector(0, 0, 20), Floor - FVector(0, 0, 20), Profile)
            && Hit.GetActor() == ExpectedModule && Hit.ImpactNormal.Z > 0.95
            && FMath::Abs(Hit.ImpactPoint.Z - Floor.Z) <= 2.0;
    };

    TMap<FName, AGirlSaviorExpeditionRoomModule*> Rooms;
    ON_SCOPE_EXIT
    {
        for (const auto& Entry : Rooms)
        {
            Entry.Value->Destroy();
        }
    };
    for (const auto& Placement : Plan.Layout.Rooms)
    {
        const auto* Binding = Plan.RoomBindings.FindByPredicate([&Placement](const auto& Entry)
            { return Entry.RoomId == Placement.SlotId; });
        UClass* ModuleClass = Binding ? Binding->ModuleClass.TryLoadClass<AGirlSaviorExpeditionRoomModule>() : nullptr;
        const FTransform Transform(FRotator(0.0, Placement.YawQuarterTurns * 90.0, 0.0), ToWorld(Placement.GridCenter));
        auto* Module = ModuleClass ? World.SpawnActorDeferred<AGirlSaviorExpeditionRoomModule>(ModuleClass, Transform,
            nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
        if (!Module)
        {
            OutReason = FString::Printf(TEXT("Could not mount room %s."), *Placement.SlotId.ToString());
            return false;
        }
        Rooms.Add(Placement.SlotId, Module);
        Module->RoomInstanceId = Placement.SlotId;
        Module->FinishSpawning(Transform);
        if (Module->TemplateId != Placement.TemplateId || !HasFloor(Transform.GetLocation(), Module))
        {
            OutReason = FString::Printf(TEXT("Mounted room %s lacks the expected template or floor support."), *Placement.SlotId.ToString());
            return false;
        }
        ++OutMountedRooms;
    }

    for (const auto& Connection : Plan.Layout.Connections)
    {
        const auto* First = Rooms.FindChecked(Connection.First.RoomInstanceId);
        const auto* Second = Rooms.FindChecked(Connection.Second.RoomInstanceId);
        const auto* Placement = Plan.Layout.Rooms.FindByPredicate([&Connection](const auto& Entry)
            { return Entry.SlotId == Connection.First.RoomInstanceId; });
        const auto* Opening = First->Openings.FindByPredicate([&Connection](const auto& Entry)
            { return Entry.OpeningId == Connection.First.OpeningId; });
        FGirlSaviorRoomOpeningGeometry Geometry;
        if (!Placement || !Opening || !GirlSavior::RoomConnection::TryResolveOpeningGeometry(First->FootprintInGridSteps,
            Placement->GridCenter, Placement->YawQuarterTurns, *Opening, *Catalog->Standard, Geometry))
        {
            OutReason = FString::Printf(TEXT("Cannot resolve mounted passage %s."), *Connection.ConnectionId.ToString());
            return false;
        }
        const FVector Threshold = ToWorld(Geometry.Threshold);
        const FVector Outward(Geometry.Normal.X, Geometry.Normal.Y, 0.0);
        const FVector FloorOffset = Outward * Catalog->Standard->LandingDepthCm;
        const FVector SeamSampleOffset = Outward * 5.0;
        const FVector FirstFloor = Threshold - FloorOffset;
        const FVector SecondFloor = Threshold + FloorOffset;
        FHitResult Obstruction;
        if (!HasFloor(FirstFloor, First) || !HasFloor(SecondFloor, Second)
            || !HasFloor(Threshold - SeamSampleOffset, First) || !HasFloor(Threshold + SeamSampleOffset, Second)
            || World.SweepSingleByProfile(Obstruction, FirstFloor + CapsuleOffset, SecondFloor + CapsuleOffset,
                FQuat::Identity, Profile, Shape))
        {
            OutReason = FString::Printf(TEXT("Mounted passage %s lacks floor support or capsule clearance."), *Connection.ConnectionId.ToString());
            return false;
        }
        ++OutCheckedPassages;
    }
    return true;
}

bool CheckCookedBetrayingFloor(UWorld& World)
{
    auto* Floor = World.SpawnActor<AGirlSaviorBetrayingFloor>(FVector(100000.0, 100000.0, 1000.0), FRotator::ZeroRotator);
    if (!Floor)
    {
        return false;
    }
    FGirlSaviorRuntimeCheckpointSideContent State;
    State.RoomId = TEXT("LongGeometry.FloorRoom");
    State.SourceId = TEXT("LongGeometry.BetrayingFloor");
    State.FamilyId = TEXT("BetrayingFloor");
    State.VariantId = TEXT("Trial");
    State.Definition = FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube"));
    State.RewardCacheId = TEXT("LongGeometry.FloorReward");
    const auto HasSupportAt = [&World, Floor](double LocalY, double ExpectedHeight)
    {
        FHitResult Hit;
        const FVector Base = Floor->GetActorLocation() + FVector(0, LocalY, 0);
        return World.LineTraceSingleByObjectType(Hit, Base + FVector(0, 0, 20), Base - FVector(0, 0, 100),
            FCollisionObjectQueryParams(ECC_WorldStatic)) && Hit.GetActor() == Floor
            && FMath::IsNearlyEqual(Hit.ImpactPoint.Z, Base.Z + ExpectedHeight, 0.1);
    };
    const bool bReady = Floor->TryInitialize(State, FVector2D(1200.0, 1200.0)) && HasSupportAt(0, 0) && HasSupportAt(-260, 0);
    State.Phase = EGirlSaviorRuntimeCheckpointSideContentPhase::Resolved;
    State.MechanismStateId = TEXT("Collapsed");
    const bool bCollapsed = bReady && Floor->TryRestore(State) && HasSupportAt(0, -90) && HasSupportAt(-260, 0);
    Floor->Destroy();
    return bCollapsed;
}

const FDelegateHandle LongGeometryWitness = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    if (IsRunningCommandlet() || !FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorLongGeometryWitness")))
    {
        return;
    }
    FGirlSaviorRuntimeExpeditionPlan Plan;
    FString Reason;
    int32 PhysicalRoomCount = 50;
    FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorLongGeometryWitnessRooms="), PhysicalRoomCount);
    const double FitStart = FPlatformTime::Seconds();
    const auto Status = BuildRuntimeExpeditionLongGeometryWitness(0, Plan, Reason, PhysicalRoomCount);
    const double FitMilliseconds = (FPlatformTime::Seconds() - FitStart) * 1000.0;
    UWorld* World = nullptr;
    if (GEngine)
    {
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            if (Context.WorldType == EWorldType::Game && Context.World())
            {
                World = Context.World();
                break;
            }
        }
    }
    const bool bGeometryFits = Status == EStatus::GeometryFitPayloadsUnqualified && Plan.Layout.Rooms.Num() == PhysicalRoomCount
        && Plan.Layout.Connections.Num() == PhysicalRoomCount
        && (PhysicalRoomCount == 18
            ? Plan.PrimaryPath.Num() == 13 && Plan.AlternatePath.Num() == 13 && Plan.Spurs.Num() == 1
            : Plan.PrimaryPath.Num() == 19 && Plan.AlternatePath.Num() == 23 && Plan.Spurs.Num() == 4);
    int32 MountedRooms = 0;
    int32 CheckedPassages = 0;
    const double MountStart = FPlatformTime::Seconds();
    const bool bModuleCollision = bGeometryFits && World
        && CheckCookedModuleCollision(*World, Plan, MountedRooms, CheckedPassages, Reason);
    const double MountProbeMilliseconds = (FPlatformTime::Seconds() - MountStart) * 1000.0;
    const bool bFloorCollision = World && CheckCookedBetrayingFloor(*World);
    const bool bPassed = bGeometryFits && bModuleCollision && bFloorCollision;
    UE_LOG(LogRuntimeExpeditionLongWitness, Display,
        TEXT("GS41_GEOMETRY_%s rooms=%d paths=%d/%d spurs=%d mountedRooms=%d sampledPassages=%d/%d floorCollision=%d livePayloadsQualified=0 fitMs=%.2f mountProbeMs=%.2f reason=%s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), Plan.Layout.Rooms.Num(), Plan.PrimaryPath.Num(), Plan.AlternatePath.Num(),
        Plan.Spurs.Num(), MountedRooms, CheckedPassages, Plan.Layout.Connections.Num(), bFloorCollision,
        FitMilliseconds, MountProbeMilliseconds, *Reason);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
});
}
}

#endif
