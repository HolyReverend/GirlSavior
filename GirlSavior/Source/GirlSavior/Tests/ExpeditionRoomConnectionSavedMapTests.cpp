#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Algo/Count.h"
#include "Camera/GirlSaviorCameraChannels.h"
#include "Characters/GirlSaviorCharacter.h"
#include "CollisionQueryParams.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRoomModule.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionFixtureGate.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionStandard.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/LinkerInstancingContext.h"
#include "UObject/Package.h"

namespace
{
constexpr TCHAR MapPackageName[] = TEXT("/Game/Maps/TestMaps/ExpeditionRoomConnections");
constexpr TCHAR StandardObjectPath[] = TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionRoomConnectionStandard.DA_ExpeditionRoomConnectionStandard");
constexpr double GeometryToleranceCm = 0.1;
constexpr double BlockoutWallDepthCm = 40.0;
constexpr double BlockoutWallTopCm = 350.0;

const FName RoomAId(TEXT("Connections.A1"));
const FName RoomBId(TEXT("Connections.B1"));
const FName RoomA2Id(TEXT("Connections.A2"));
const FVector ArchThreshold(800.0, 0.0, 0.0);
const FVector GateThreshold(1400.0, 400.0, 0.0);

bool MatchesOpening(const FGirlSaviorRoomOpeningRef& Opening, FName RoomId, FName OpeningId)
{
    return Opening.RoomInstanceId == RoomId && Opening.OpeningId == OpeningId;
}

bool MatchesPair(const FGirlSaviorRoomConnection& Connection, const FGirlSaviorRoomOpeningRef& First,
    const FGirlSaviorRoomOpeningRef& Second)
{
    return (Connection.First == First && Connection.Second == Second)
        || (Connection.First == Second && Connection.Second == First);
}

void CheckRoomLink(FAutomationTestBase& Test, const AGirlSaviorCombatRoom& From, const AGirlSaviorCombatRoom& To,
    const AGirlSaviorCombatDoor* Door)
{
    const FString Link = FString::Printf(TEXT("%s to %s"), *From.RoomId.ToString(), *To.RoomId.ToString());
    const SIZE_T MatchingLinks = Algo::CountIf(From.Neighbors, [&To, Door](const FGirlSaviorRoomLink& Neighbor)
    {
        return Neighbor.Room.Get() == &To && Neighbor.Door.Get() == Door;
    });
    Test.TestTrue(Link + TEXT(" has exactly one link with the expected door binding"), MatchingLinks == 1);
}

UWorld* LoadFixtureWorld()
{
    // Load the bytes on disk even when the fixture is open with unsaved edits.
    const FName InstanceName = MakeUniqueObjectName(nullptr, UPackage::StaticClass(), TEXT("/Temp/RoomConnectionsAutomation"));
    UPackage* InstancePackage = CreatePackage(*InstanceName.ToString());
    InstancePackage->SetFlags(RF_Transient);
    FLinkerInstancingContext InstancingContext;
    InstancingContext.AddPackageMapping(FName(MapPackageName), InstanceName);

    UWorld::WorldTypePreLoadMap.Add(InstanceName, EWorldType::EditorPreview);
    ON_SCOPE_EXIT { UWorld::WorldTypePreLoadMap.Remove(InstanceName); };
    UPackage* LoadedPackage = LoadPackage(InstancePackage, MapPackageName, LOAD_None, nullptr, &InstancingContext);
    return LoadedPackage ? UWorld::FindWorldInPackage(LoadedPackage) : nullptr;
}

void CheckEntryMarker(FAutomationTestBase& Test, const UWorld& World, const AGirlSaviorExpeditionRoomModule& Room,
    FName OpeningId, const TCHAR* TargetLabel, const UCapsuleComponent& Capsule,
    const UCharacterMovementComponent& Movement, const FCollisionQueryParams& Query)
{
    const FGirlSaviorRoomOpening* Opening = Room.Openings.FindByPredicate([OpeningId](const FGirlSaviorRoomOpening& Candidate)
    {
        return Candidate.OpeningId == OpeningId;
    });
    const FString Entry = FString::Printf(TEXT("%s.%s"), *Room.RoomInstanceId.ToString(), *OpeningId.ToString());
    if (!Test.TestTrue(Entry + TEXT(" has an authored entry"), Opening && Opening->bAllowsEntry))
    {
        return;
    }

    const FTransform MarkerWorld = Opening->EntryTransformLocal * Room.GetActorTransform();
    int32 MatchingTargetCount = 0;
    for (const AActor* Actor : World.PersistentLevel->Actors)
    {
        if (const ATargetPoint* Target = Cast<ATargetPoint>(Actor); Target && Target->GetActorLabel() == TargetLabel)
        {
            ++MatchingTargetCount;
            Test.TestTrue(Entry + TEXT(" matches the saved entry target"),
                MarkerWorld.GetLocation().Equals(Target->GetActorLocation(), GeometryToleranceCm)
                && MarkerWorld.Rotator().Equals(Target->GetActorRotation(), 0.01));
            Test.TestTrue(Entry + TEXT(" target belongs to its room"), Target->GetAttachParentActor() == &Room);
        }
    }
    Test.TestEqual(Entry + TEXT(" has exactly one saved entry target"), MatchingTargetCount, 1);

    const FVector Position = MarkerWorld.GetLocation();
    const FCollisionShape HeroShape = FCollisionShape::MakeCapsule(Capsule.GetScaledCapsuleRadius(), Capsule.GetScaledCapsuleHalfHeight());
    const FName CollisionProfile = Capsule.GetCollisionProfileName();
    const FVector ProbeStart = Position + FVector(0.0, 0.0, 1.0);
    Test.TestFalse(Entry + TEXT(" has room for the hero capsule"),
        World.SweepTestByProfile(Position + FVector(0.0, 0.0, 4.0), ProbeStart,
            FQuat::Identity, CollisionProfile, HeroShape, Query));

    FHitResult Floor;
    const bool bFoundFloor = World.SweepSingleByProfile(Floor, ProbeStart, Position - FVector(0.0, 0.0, 5.0),
        FQuat::Identity, CollisionProfile, HeroShape, Query);
    Test.TestTrue(Entry + TEXT(" seats the hero on walkable floor at capsule-center height"),
        bFoundFloor && Movement.IsWalkable(Floor)
        && FMath::Abs(Floor.ImpactPoint.Z - Room.GetActorLocation().Z) <= GeometryToleranceCm
        && FMath::Abs(Floor.Location.Z - Position.Z) <= GeometryToleranceCm);
}

struct FSeamSide
{
    const TCHAR* Opening;
    const AActor* FrameParent;
};

void CheckOpenSeam(FAutomationTestBase& Test, const UWorld& World, const UGirlSaviorRoomConnectionStandard& Standard,
    const TCHAR* ConnectionLabel, const FVector& Threshold, const FVector& Normal, const FSeamSide& First,
    const FSeamSide& Second, const UCharacterMovementComponent& Movement, FName CollisionProfile,
    const FCollisionQueryParams& Query)
{
    const double HalfWidth = Standard.ClearWidthCm * 0.5;
    const double ClearHeight = Standard.ClearHeightCm;
    const double LandingDepth = Standard.LandingDepthCm;
    const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Normal);

    // Sample within each room's physical jambs so a coincident seam cannot hide a shifted half.
    for (const double SideSign : {-1.0, 1.0})
    {
        const FSeamSide& Side = SideSign < 0.0 ? First : Second;
        const FVector SideThreshold = Threshold + Normal * (SideSign * BlockoutWallDepthCm * 0.5);
        const FVector Center = SideThreshold + FVector::UpVector * (ClearHeight * 0.5);
        for (const double LateralSign : {-1.0, 1.0})
        {
            const FVector End = Center + Tangent * (LateralSign * (HalfWidth + 20.0));
            FHitResult Jamb;
            const bool bHit = World.LineTraceSingleByProfile(Jamb, Center, End, CollisionProfile, Query);
            Test.TestTrue(FString::Printf(TEXT("%s jamb %+.0f is %.1f cm from the center"), Side.Opening, LateralSign, HalfWidth),
                bHit && FMath::Abs(FVector::DotProduct(Jamb.ImpactPoint - Threshold, Tangent) - LateralSign * HalfWidth) <= GeometryToleranceCm
                && Jamb.GetActor() && Jamb.GetActor()->GetAttachParentActor() == Side.FrameParent);
        }

        FHitResult Lintel;
        const bool bHitLintel = World.LineTraceSingleByProfile(Lintel, Center,
            SideThreshold + FVector::UpVector * (ClearHeight + 20.0), CollisionProfile, Query);
        Test.TestTrue(FString(Side.Opening) + TEXT(" has the standard clear height"),
            bHitLintel && FMath::Abs(Lintel.ImpactPoint.Z - (Threshold.Z + ClearHeight)) <= GeometryToleranceCm
            && Lintel.GetActor() && Lintel.GetActor()->GetAttachParentActor() == Side.FrameParent);
    }

    for (const double LateralCm : {-HalfWidth + 2.0, 0.0, HalfWidth - 2.0})
    {
        for (int32 Sample = 0; Sample <= 16; ++Sample)
        {
            const FVector FloorPoint = Threshold + Normal * FMath::Lerp(-LandingDepth, LandingDepth, Sample / 16.0) + Tangent * LateralCm;
            FHitResult Floor;
            const bool bHit = World.LineTraceSingleByProfile(Floor, FloorPoint + FVector(0.0, 0.0, 25.0),
                FloorPoint - FVector(0.0, 0.0, 10.0), CollisionProfile, Query);
            Test.TestTrue(FString::Printf(TEXT("%s has level walkable floor at %s"), ConnectionLabel, *FloorPoint.ToCompactString()),
                bHit && Movement.IsWalkable(Floor) && Floor.ImpactNormal.Z > 0.95
                && FMath::Abs(Floor.ImpactPoint.Z - Threshold.Z) <= GeometryToleranceCm);
        }

        for (const double HeightCm : {5.0, 88.0, 177.0, ClearHeight - 2.0})
        {
            const FVector Lane = Threshold + Tangent * LateralCm + FVector::UpVector * HeightCm;
            FHitResult Blocker;
            Test.TestFalse(FString::Printf(TEXT("%s landing is clear at lateral %.1f cm, height %.1f cm"), ConnectionLabel, LateralCm, HeightCm),
                World.LineTraceSingleByProfile(Blocker, Lane - Normal * LandingDepth,
                    Lane + Normal * LandingDepth, CollisionProfile, Query));
        }
    }
}

void CheckRoomFootprint(FAutomationTestBase& Test, const AGirlSaviorExpeditionRoomModule& Room, double GridStepCm)
{
    const FVector2D HalfRoomCm = FVector2D(Room.FootprintInGridSteps.X, Room.FootprintInGridSteps.Y) * (GridStepCm * 0.5);
    const FBox Footprint = FBox(FVector(-HalfRoomCm.X, -HalfRoomCm.Y, 0.0),
        FVector(HalfRoomCm.X, HalfRoomCm.Y, 0.0)).TransformBy(Room.GetActorTransform());
    const FVector2D ExpectedMinXY(Footprint.Min.X, Footprint.Min.Y);
    const FVector2D ExpectedMaxXY(Footprint.Max.X, Footprint.Max.Y);
    TArray<AActor*> AttachedActors;
    Room.GetAttachedActors(AttachedActors, true, true);
    const FString RoomId = Room.RoomInstanceId.ToString();
    const auto CheckBounds = [&](const FBox& Bounds, const FString& Label)
    {
        Test.TestTrue(RoomId + TEXT(" contains the bounds of ") + Label,
            Bounds.IsValid && Bounds.Min.X >= ExpectedMinXY.X - GeometryToleranceCm
            && Bounds.Min.Y >= ExpectedMinXY.Y - GeometryToleranceCm
            && Bounds.Max.X <= ExpectedMaxXY.X + GeometryToleranceCm && Bounds.Max.Y <= ExpectedMaxXY.Y + GeometryToleranceCm);
    };
    TInlineComponentArray<UStaticMeshComponent*> RoomMeshes(&Room);
    for (const UStaticMeshComponent* Mesh : RoomMeshes)
    {
        if (Mesh->GetStaticMesh())
        {
            CheckBounds(Mesh->Bounds.GetBox(), Mesh->GetName());
        }
    }
    bool bFoundFloor = false;
    for (const AActor* Actor : AttachedActors)
    {
        if (!Cast<AStaticMeshActor>(Actor))
        {
            continue;
        }

        const FBox Bounds = Actor->GetComponentsBoundingBox(true);
        const FVector2D MinXY(Bounds.Min.X, Bounds.Min.Y);
        const FVector2D MaxXY(Bounds.Max.X, Bounds.Max.Y);
        const FString Label = Actor->GetActorLabel();
        CheckBounds(Bounds, Label);
        if (Label == RoomId + TEXT(" Floor"))
        {
            bFoundFloor = true;
            Test.TestTrue(RoomId + TEXT(" floor fills the footprint to its seam edge"),
                MinXY.Equals(ExpectedMinXY, GeometryToleranceCm) && MaxXY.Equals(ExpectedMaxXY, GeometryToleranceCm)
                && FMath::Abs(Bounds.Max.Z - Room.GetActorLocation().Z) <= GeometryToleranceCm);
        }
    }
    Test.TestTrue(RoomId + TEXT(" owns its floor mesh"), bFoundFloor);
}

void CheckGatePassage(FAutomationTestBase& Test, const UWorld& World, AGirlSaviorCombatDoor& Gate,
    const AGirlSaviorCombatRoom& RoomB, const AGirlSaviorCombatRoom& RoomA2, const UCapsuleComponent& Capsule,
    const FCollisionQueryParams& Query)
{
    const FCollisionShape HeroShape = FCollisionShape::MakeCapsule(Capsule.GetScaledCapsuleRadius(), Capsule.GetScaledCapsuleHalfHeight());
    const FVector HeroLane = GateThreshold + FVector::UpVector * (Capsule.GetScaledCapsuleHalfHeight() + 2.0);
    const FCollisionShape ProjectileShape = FCollisionShape::MakeSphere(6.0f);
    FCollisionResponseParams ProjectileResponses;
    ProjectileResponses.CollisionResponse.SetAllChannels(ECR_Ignore);
    ProjectileResponses.CollisionResponse.SetResponse(ECC_WorldStatic, ECR_Block);
    ProjectileResponses.CollisionResponse.SetResponse(ECC_WorldDynamic, ECR_Block);

    // The preview world does not call BeginPlay. Apply the saved state before exercising the same door API as gameplay.
    for (const bool bOpen : {Gate.bStartsOpen, true})
    {
        Gate.SetOpen(bOpen);
        const TCHAR* State = bOpen ? TEXT("open") : TEXT("closed");
        Test.TestTrue(FString::Printf(TEXT("Both turned links report the gate %s"), State), Gate.IsOpen() == bOpen
            && RoomB.HasOpenLinkTo(RoomA2) == bOpen && RoomA2.HasOpenLinkTo(RoomB) == bOpen);
        Test.TestTrue(FString::Printf(TEXT("Only the closed rendered panel participates in camera fade when the gate is %s"), State),
            Gate.Visual && Gate.Visual->ComponentHasTag(TEXT("CameraFade"))
            && Gate.Visual->GetCollisionResponseToChannel(GirlSaviorCamera::OcclusionChannel) == ECR_Overlap
            && Gate.Visual->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore
            && Gate.Visual->GetCollisionEnabled() == (bOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly));
        const auto* FixtureGate = Cast<AGirlSaviorRoomConnectionFixtureGate>(&Gate);
        Test.TestTrue(FString::Printf(TEXT("The low gate marker shows the closed state while the gate is %s"), State),
            FixtureGate && FixtureGate->ClosedMarker && FixtureGate->ClosedMarker->IsVisible() == !bOpen
            && FixtureGate->ClosedMarker->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
        for (const double SideSign : {-1.0, 1.0})
        {
            const TCHAR* Approach = SideSign < 0.0 ? TEXT("B1.North") : TEXT("A2.East");
            const FVector Offset = FVector::RightVector * (SideSign * 100.0);
            FHitResult HeroHit;
            const bool bHeroBlocked = World.SweepSingleByProfile(HeroHit, HeroLane + Offset, HeroLane - Offset,
                FQuat::Identity, Capsule.GetCollisionProfileName(), HeroShape, Query);
            Test.TestTrue(FString::Printf(TEXT("Hero capsule from %s sees the gate %s"), Approach, State),
                bOpen ? !bHeroBlocked : bHeroBlocked && !HeroHit.bStartPenetrating && HeroHit.GetComponent() == Gate.Bounds.Get());

            for (const ECollisionChannel Channel : {GirlSaviorCombatChannels::HeroProjectile, GirlSaviorCombatChannels::EnemyProjectile})
            {
                const TCHAR* Projectile = Channel == GirlSaviorCombatChannels::HeroProjectile ? TEXT("Hero projectile") : TEXT("Enemy projectile");
                for (const double LateralCm : {-160.0, 0.0, 160.0})
                {
                    const FVector Lane = GateThreshold + FVector(LateralCm, 0.0, 150.0);
                    FHitResult ProjectileHit;
                    const bool bProjectileBlocked = World.SweepSingleByChannel(ProjectileHit, Lane + Offset, Lane - Offset,
                        FQuat::Identity, Channel, ProjectileShape, Query, ProjectileResponses);
                    Test.TestTrue(FString::Printf(TEXT("%s from %s at lateral %.0f cm sees the gate %s"), Projectile, Approach, LateralCm, State),
                        bOpen ? !bProjectileBlocked : bProjectileBlocked && ProjectileHit.GetComponent() == Gate.Bounds.Get());
                }
            }
        }
    }
}

void CheckGateFrameDepth(FAutomationTestBase& Test, const UWorld& World, const UGirlSaviorRoomConnectionStandard& Standard,
    const AGirlSaviorExpeditionRoomModule& RoomB, const AGirlSaviorExpeditionRoomModule& RoomA2, const FCollisionQueryParams& Query)
{
    const double JambProbeCm = Standard.ClearWidthCm * 0.5 + 10.0;
    const FVector FrameSamples[] = {
        FVector(-JambProbeCm, 0.0, Standard.ClearHeightCm * 0.5),
        FVector(JambProbeCm, 0.0, Standard.ClearHeightCm * 0.5),
        FVector(0.0, 0.0, Standard.ClearHeightCm + 10.0),
    };
    for (const double SideSign : {-1.0, 1.0})
    {
        const AGirlSaviorExpeditionRoomModule& Room = SideSign < 0.0 ? RoomB : RoomA2;
        for (const FVector& Sample : FrameSamples)
        {
            const FVector Lane = GateThreshold + Sample;
            const FVector Start = Lane + FVector::RightVector * (SideSign * (BlockoutWallDepthCm + 20.0));
            for (const ECollisionChannel Channel : {ECC_Pawn, GirlSaviorCombatChannels::HeroProjectile,
                GirlSaviorCombatChannels::EnemyProjectile, GirlSaviorCombatChannels::Occluder})
            {
                FHitResult Hit;
                const bool bBlocked = World.LineTraceSingleByChannel(Hit, Start, Lane, Channel, Query);
                Test.TestTrue(FString::Printf(TEXT("%s gate frame at %s blocks channel %d at its 40 cm wall depth"),
                    *Room.RoomInstanceId.ToString(), *Lane.ToCompactString(), static_cast<int32>(Channel)),
                    bBlocked && Hit.GetActor() && Hit.GetActor()->GetAttachParentActor() == &Room
                    && FMath::Abs(Hit.ImpactPoint.Y - (GateThreshold.Y + SideSign * BlockoutWallDepthCm)) <= GeometryToleranceCm);
            }
        }
    }
}

void CheckRoomDefinition(FAutomationTestBase& Test, const AGirlSaviorExpeditionRoomModule& Room,
    FName TemplateId, FIntPoint Footprint, const FVector& Center, double YawDegrees,
    const TArray<int32>& Turns, FName FirstSide, FName SecondSide)
{
    const FString RoomId = Room.RoomInstanceId.ToString();
    Test.TestTrue(RoomId + TEXT(" has the expected template and footprint"),
        Room.TemplateId == TemplateId && Room.FootprintInGridSteps == Footprint);
    Test.TestTrue(RoomId + TEXT(" has its expected saved placement"),
        Room.GetActorLocation().Equals(Center, GeometryToleranceCm)
        && Room.GetActorRotation().Equals(FRotator(0.0, YawDegrees, 0.0), 0.01));
    Test.TestTrue(RoomId + TEXT(" certifies the expected rotations"), Room.AllowedYawQuarterTurns == Turns);
    Test.TestTrue(RoomId + TEXT(" has two named prepared sides"), Room.Openings.Num() == 2
        && Room.Openings.ContainsByPredicate([FirstSide](const FGirlSaviorRoomOpening& Opening) { return Opening.OpeningId == FirstSide; })
        && Room.Openings.ContainsByPredicate([SecondSide](const FGirlSaviorRoomOpening& Opening) { return Opening.OpeningId == SecondSide; }));
    const auto HasSet = [&Room](const TArray<FName>& Expected)
    {
        return Room.AllowedActiveOpeningSets.ContainsByPredicate([&Expected](const FGirlSaviorRoomOpeningSet& Set)
        {
            return Set.OpeningIds.Num() == Expected.Num()
                && !Expected.ContainsByPredicate([&Set](FName OpeningId) { return !Set.OpeningIds.Contains(OpeningId); });
        });
    };
    Test.TestTrue(RoomId + TEXT(" has all three approved opening sets"), Room.AllowedActiveOpeningSets.Num() == 3
        && HasSet({FirstSide}) && HasSet({SecondSide}) && HasSet({FirstSide, SecondSide}));
}

void CheckWallCap(FAutomationTestBase& Test, const UWorld& World, const AGirlSaviorRoomConnectionLayout& Layout,
    FName RoomId, FName OpeningId, const FVector& Threshold, const FVector& Outward,
    FName CollisionProfile, const FCollisionQueryParams& Query)
{
    const FGirlSaviorRoomWallCap* Cap = Layout.WallCaps.FindByPredicate([RoomId, OpeningId](const FGirlSaviorRoomWallCap& Candidate)
    {
        return MatchesOpening(Candidate.Opening, RoomId, OpeningId);
    });
    const FString Endpoint = FString::Printf(TEXT("%s.%s"), *RoomId.ToString(), *OpeningId.ToString());
    if (!Test.TestTrue(Endpoint + TEXT(" has a saved wall cap"), Cap && IsValid(Cap->WallActor.Get())))
    {
        return;
    }

    const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Outward);
    const double EdgeCm = Layout.Standard->ClearWidthCm * 0.5 - 2.0;
    for (const double LateralCm : {-EdgeCm, 0.0, EdgeCm})
    {
        for (const double HeightCm : {2.0, Layout.Standard->ClearHeightCm - 2.0})
        {
            const FVector Lane = Threshold + Tangent * LateralCm + FVector(0.0, 0.0, HeightCm);
            FHitResult Wall;
            const bool bHit = World.LineTraceSingleByProfile(Wall, Lane - 80.0 * Outward, Lane + 10.0 * Outward,
                CollisionProfile, Query);
            Test.TestTrue(FString::Printf(TEXT("%s cap blocks and meets its wall at lateral %.1f cm, height %.1f cm"),
                *Endpoint, LateralCm, HeightCm), bHit && Wall.GetActor() == Cap->WallActor.Get()
                && FMath::Abs(FVector::DotProduct(Wall.ImpactPoint - Threshold, Outward) + BlockoutWallDepthCm) <= GeometryToleranceCm);
        }
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRoomConnectionSavedMapTest, "GirlSavior.Expeditions.RoomConnections.SavedMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRoomConnectionSavedMapTest::RunTest(const FString& Parameters)
{
    UWorld* World = LoadFixtureWorld();
    if (!TestNotNull(TEXT("Load the saved ExpeditionRoomConnections map"), World))
    {
        return false;
    }

    GEngine->CreateNewWorldContext(EWorldType::EditorPreview).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    World->InitWorld(UWorld::InitializationValues()
        .AllowAudioPlayback(false).RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false)
        .ShouldSimulatePhysics(false).EnableTraceCollision(true).SetTransactional(false).CreateFXSystem(false));
    World->UpdateWorldComponents(false, false);

    const AGirlSaviorRoomConnectionLayout* Layout = nullptr;
    int32 LayoutCount = 0;
    int32 DoorCount = 0;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RoomConnectionSavedMap));
    for (const AActor* Actor : World->PersistentLevel->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorRoomConnectionLayout>(Actor))
        {
            Layout = Candidate;
            ++LayoutCount;
        }
        if (Actor && Actor->IsA<AGirlSaviorEnemyCharacter>())
        {
            Query.AddIgnoredActor(Actor);
        }
        if (Actor && Actor->IsA<AGirlSaviorCombatDoor>())
        {
            ++DoorCount;
        }
    }
    if (!TestEqual(TEXT("The saved map has exactly one room connection layout"), LayoutCount, 1))
    {
        return false;
    }

    TArray<FString> Errors;
    if (!ValidateRoomConnectionLayout(*Layout, Errors))
    {
        AddError(FString::Printf(TEXT("Saved ExpeditionRoomConnections layout failed validation: %s"),
            *FString::Join(Errors, TEXT("\n"))));
        return false;
    }

    const UGirlSaviorRoomConnectionStandard* Standard = Layout->Standard;
    if (!TestNotNull(TEXT("The layout references a saved opening standard"), Standard))
    {
        return false;
    }
    TestEqual(TEXT("The layout uses the shared expedition opening standard"), Standard->GetPathName(), FString(StandardObjectPath));
    TestTrue(TEXT("The standard preserves the measured 12A opening and proposed insert reserves"),
        Standard->GridStepCm == 200.0 && Standard->ClearWidthCm == 340.0 && Standard->ClearHeightCm == 300.0
        && Standard->LandingDepthCm == 400.0 && Standard->InsertDepthPerSideCm == 60.0
        && Standard->InsertJambReserveCm == 30.0 && Standard->InsertLintelReserveCm == 30.0);
    TestEqual(TEXT("The fixture has three room placements"), Layout->Rooms.Num(), 3);
    TestEqual(TEXT("The fixture has exactly two opening pairs"), Layout->Connections.Num(), 2);
    TestEqual(TEXT("The fixture caps the two unused openings"), Layout->WallCaps.Num(), 2);
    TestEqual(TEXT("The fixture contains one physical gate"), DoorCount, 1);

    const auto* Arch = Layout->Connections.FindByPredicate([](const FGirlSaviorRoomConnection& Connection)
    {
        return Connection.ConnectionId == TEXT("Connections.Arch");
    });
    if (TestNotNull(TEXT("Connections.Arch is saved in the layout"), Arch))
    {
        TestTrue(TEXT("Connections.Arch uses an open arch insert"), Arch->InsertKind == EGirlSaviorRoomInsert::Arch);
        TestTrue(TEXT("Connections.Arch pairs Connections.A1.East with Connections.B1.West"),
            MatchesPair(*Arch, {RoomAId, TEXT("East")}, {RoomBId, TEXT("West")}));
        if (const AActor* ArchActor = Arch->InsertActor; TestNotNull(TEXT("The arch has a physical grouping actor"), ArchActor))
        {
            TestTrue(TEXT("Arch origin is on the common threshold"),
                ArchActor->GetActorLocation().Equals(ArchThreshold, GeometryToleranceCm));
            TArray<AActor*> ArchPieces;
            ArchActor->GetAttachedActors(ArchPieces, true, true);
            TestEqual(TEXT("The two jambs and lintel on each side belong to the same arch"), ArchPieces.Num(), 6);
            for (const AActor* Piece : ArchPieces)
            {
                const FBox Bounds = Piece->GetComponentsBoundingBox(true);
                TestTrue(Piece->GetActorLabel() + TEXT(" stays inside the structural blockout wall"), Bounds.IsValid
                    && Bounds.Min.X >= ArchThreshold.X - BlockoutWallDepthCm - GeometryToleranceCm
                    && Bounds.Max.X <= ArchThreshold.X + BlockoutWallDepthCm + GeometryToleranceCm
                    && Bounds.Min.Z >= -GeometryToleranceCm && Bounds.Max.Z <= BlockoutWallTopCm + GeometryToleranceCm);
            }
        }
    }

    const auto* GateConnection = Layout->Connections.FindByPredicate([](const FGirlSaviorRoomConnection& Connection)
    {
        return Connection.ConnectionId == TEXT("Connections.Gate");
    });
    if (!TestNotNull(TEXT("Connections.Gate is saved in the layout"), GateConnection))
    {
        return false;
    }
    TestTrue(TEXT("Connections.Gate uses a gate insert"), GateConnection->InsertKind == EGirlSaviorRoomInsert::Gate);
    TestTrue(TEXT("Connections.Gate pairs Connections.B1.North with Connections.A2.East"),
        MatchesPair(*GateConnection, {RoomBId, TEXT("North")}, {RoomA2Id, TEXT("East")}));
    auto* Gate = Cast<AGirlSaviorCombatDoor>(GateConnection->InsertActor.Get());
    if (!TestNotNull(TEXT("The shared insert is a combat door"), Gate)
        || !TestNotNull(TEXT("The combat door has a physical blocker"), Gate->Bounds.Get()))
    {
        return false;
    }
    TestFalse(TEXT("Connections.Gate is saved to start closed"), Gate->bStartsOpen);
    const FVector GateCenter = GateThreshold + FVector(0.0, 0.0, 150.0);
    const FRotator GateRotation(0.0, 90.0, 0.0);
    TestTrue(TEXT("Gate is centered and faces along the turned seam"),
        Gate->GetActorLocation().Equals(GateCenter, GeometryToleranceCm) && Gate->GetActorRotation().Equals(GateRotation, 0.01));
    TestTrue(TEXT("Gate blocker fills the standard opening with a 40 cm depth"),
        Gate->Bounds->GetComponentLocation().Equals(GateCenter, GeometryToleranceCm)
        && Gate->Bounds->GetComponentRotation().Equals(GateRotation, 0.01)
        && Gate->Bounds->GetScaledBoxExtent().Equals(FVector(20.0, 170.0, 150.0), GeometryToleranceCm));

    const AGirlSaviorExpeditionRoomModule* RoomA = nullptr;
    const AGirlSaviorExpeditionRoomModule* RoomB = nullptr;
    const AGirlSaviorExpeditionRoomModule* RoomA2 = nullptr;
    for (const AGirlSaviorExpeditionRoomModule* Room : Layout->Rooms)
    {
        if (!Room)
        {
            continue;
        }
        if (Room->RoomInstanceId == RoomAId)
        {
            RoomA = Room;
        }
        else if (Room->RoomInstanceId == RoomBId)
        {
            RoomB = Room;
        }
        else if (Room->RoomInstanceId == RoomA2Id)
        {
            RoomA2 = Room;
        }
    }
    if (!TestNotNull(TEXT("Connections.A1 is placed"), RoomA) || !TestNotNull(TEXT("Connections.B1 is placed"), RoomB)
        || !TestNotNull(TEXT("Connections.A2 is placed"), RoomA2))
    {
        return false;
    }
    TestTrue(TEXT("The two straight rooms are instances of the same Blueprint"), RoomA2->GetClass() == RoomA->GetClass());
    CheckRoomDefinition(*this, *RoomA, TEXT("Connections.Straight"), FIntPoint(8, 6), FVector::ZeroVector, 0.0, {0, 3}, TEXT("East"), TEXT("West"));
    CheckRoomDefinition(*this, *RoomB, TEXT("Connections.Turn"), FIntPoint(6, 4), FVector(1400.0, 0.0, 0.0), 0.0, {0}, TEXT("West"), TEXT("North"));
    CheckRoomDefinition(*this, *RoomA2, TEXT("Connections.Straight"), FIntPoint(8, 6), FVector(1400.0, 1200.0, 0.0), 270.0, {0, 3}, TEXT("East"), TEXT("West"));
    CheckRoomFootprint(*this, *RoomA, Standard->GridStepCm);
    CheckRoomFootprint(*this, *RoomB, Standard->GridStepCm);
    CheckRoomFootprint(*this, *RoomA2, Standard->GridStepCm);

    const AGirlSaviorCombatRoom& CombatA = *RoomA->CombatRoom;
    const AGirlSaviorCombatRoom& CombatB = *RoomB->CombatRoom;
    const AGirlSaviorCombatRoom& CombatA2 = *RoomA2->CombatRoom;
    CheckRoomLink(*this, CombatA, CombatB, nullptr);
    CheckRoomLink(*this, CombatB, CombatA, nullptr);
    CheckRoomLink(*this, CombatB, CombatA2, Gate);
    CheckRoomLink(*this, CombatA2, CombatB, Gate);
    TestTrue(TEXT("Connections.A1 and Connections.B1 are linked both ways through the open seam"),
        CombatA.HasOpenLinkTo(CombatB) && CombatB.HasOpenLinkTo(CombatA));
    TestFalse(TEXT("Connections.A1 and Connections.A2 have no direct neighbor link"),
        CombatA.IsAdjacentTo(CombatA2) || CombatA2.IsAdjacentTo(CombatA));

    const AWorldSettings* WorldSettings = World->GetWorldSettings();
    const AGameModeBase* GameMode = WorldSettings && WorldSettings->DefaultGameMode
        ? WorldSettings->DefaultGameMode->GetDefaultObject<AGameModeBase>() : nullptr;
    const UClass* PawnClass = GameMode ? GameMode->DefaultPawnClass.Get() : nullptr;
    const auto* Hero = PawnClass ? Cast<AGirlSaviorCharacter>(PawnClass->GetDefaultObject()) : nullptr;
    if (!TestNotNull(TEXT("The saved GameMode selects the combat hero"), Hero))
    {
        return false;
    }
    const UCapsuleComponent& Capsule = *Hero->GetCapsuleComponent();
    const UCharacterMovementComponent& Movement = *Hero->GetCharacterMovement();
    const FName CollisionProfile = Capsule.GetCollisionProfileName();
    const AActor* ArchActor = Arch ? Arch->InsertActor.Get() : nullptr;
    CheckOpenSeam(*this, *World, *Standard, TEXT("Connections.Arch"), ArchThreshold, FVector::ForwardVector,
        {TEXT("Connections.A1.East"), ArchActor}, {TEXT("Connections.B1.West"), ArchActor}, Movement, CollisionProfile, Query);
    CheckGatePassage(*this, *World, *Gate, CombatB, CombatA2, Capsule, Query);
    CheckOpenSeam(*this, *World, *Standard, TEXT("Connections.Gate"), GateThreshold, FVector::RightVector,
        {TEXT("Connections.B1.North"), RoomB}, {TEXT("Connections.A2.East"), RoomA2}, Movement, CollisionProfile, Query);
    CheckGateFrameDepth(*this, *World, *Standard, *RoomB, *RoomA2, Query);
    Gate->SetOpen(Gate->bStartsOpen);
    CheckWallCap(*this, *World, *Layout, RoomAId, TEXT("West"), FVector(-800.0, 0.0, 0.0), -FVector::ForwardVector, CollisionProfile, Query);
    CheckWallCap(*this, *World, *Layout, RoomA2Id, TEXT("West"), FVector(1400.0, 2000.0, 0.0), FVector::RightVector, CollisionProfile, Query);
    CheckEntryMarker(*this, *World, *RoomA, TEXT("East"), TEXT("Entry A1 East"), Capsule, Movement, Query);
    CheckEntryMarker(*this, *World, *RoomA, TEXT("West"), TEXT("Entry A1 West"), Capsule, Movement, Query);
    CheckEntryMarker(*this, *World, *RoomB, TEXT("West"), TEXT("Entry B1 West"), Capsule, Movement, Query);
    CheckEntryMarker(*this, *World, *RoomB, TEXT("North"), TEXT("Entry B1 North"), Capsule, Movement, Query);
    CheckEntryMarker(*this, *World, *RoomA2, TEXT("East"), TEXT("Entry A2 East"), Capsule, Movement, Query);
    CheckEntryMarker(*this, *World, *RoomA2, TEXT("West"), TEXT("Entry A2 West"), Capsule, Movement, Query);
    return true;
}

#endif
