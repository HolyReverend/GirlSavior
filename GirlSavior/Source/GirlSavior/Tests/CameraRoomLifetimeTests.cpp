#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camera/GirlSaviorCameraRoomBounds.h"
#include "Camera/GirlSaviorCameraSettings.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCameraRoomLifetimeTest, "GirlSavior.Camera.RoomBoundsLifetime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCameraRoomLifetimeTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());
	auto* Initial = World->SpawnActor<AGirlSaviorCameraRoomBounds>();
	auto* Camera = World->SpawnActor<AGirlSaviorPlayerCameraManager>();
	Camera->CameraSettings = NewObject<UGirlSaviorCameraSettings>(Camera);
	Camera->ResolvePreferredPivot(FVector::ZeroVector);
	TestTrue(TEXT("Existing room discovered"), Camera->ActiveRooms.Contains(Initial));
	const FTransform Destination(FVector(4000, 0, 0));
	auto* Added = World->SpawnActorDeferred<AGirlSaviorCameraRoomBounds>(
		AGirlSaviorCameraRoomBounds::StaticClass(), Destination);
	Camera->ResolvePreferredPivot(Destination.GetLocation());
	TestFalse(TEXT("Unfinished room cannot affect framing"), Camera->ActiveRooms.Contains(Added));
	Added->FinishSpawning(Destination);
	auto* Warning = World->SpawnActor<AActor>();
	Added->WarningActors.Add(Warning);
	const FVector Body(4950, 0, 0);
	const FVector Pivot = Camera->ResolvePreferredPivot(Body);
	TestTrue(TEXT("Same-level room changes the pivot"), Pivot.X < Body.X);
	TestTrue(TEXT("New room supplies its warnings to the active region"), Camera->ActiveRooms.Contains(Added)
		&& Added->WarningActors.Contains(Warning));
	const auto Framing = Camera->RoomFraming;
	Camera->ResolvePreferredPivot(Body);
	TestTrue(TEXT("Stationary view reuses framing"), Camera->RoomFraming == Framing);
	Added->MembershipBox->SetBoxExtent(FVector(1400, 1000, 300));
	TestTrue(TEXT("Live extent edits rebuild the old inset"), Camera->ResolvePreferredPivot(Body).Equals(Body)
		&& Camera->RoomFraming != Framing);
	Camera->CameraSettings->WallInset = 650;
	TestTrue(TEXT("Live inset changes the pivot"), Camera->ResolvePreferredPivot(Body).X < Body.X);
	Added->SetActorLocation(FVector(4000, 0, 1000));
	TestTrue(TEXT("Moved floor removes the old warning region"), Camera->ResolvePreferredPivot(Body).Equals(Body)
		&& !Camera->ActiveRooms.Contains(Added));
	Added->SetActorLocation(Destination.GetLocation());
	Camera->ResolvePreferredPivot(Body);
	Added->Destroy();
	TestTrue(TEXT("Destroyed room leaves the active region"), Camera->ResolvePreferredPivot(Body).Equals(Body)
		&& Camera->ActiveRooms.IsEmpty());
	auto* StreamedLevel = NewObject<ULevel>(World);
	StreamedLevel->OwningWorld = World;
	StreamedLevel->bIsVisible = true;
	World->AddLevel(StreamedLevel);
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.OverrideLevel = StreamedLevel;
	auto* StreamedRoom = World->SpawnActor<AGirlSaviorCameraRoomBounds>(
		Destination.GetLocation(), FRotator::ZeroRotator, SpawnParameters);
	Camera->ResolvePreferredPivot(Body);
	TestTrue(TEXT("A room in a newly added level becomes active"), Camera->ActiveRooms.Contains(StreamedRoom));
	StreamedLevel->bIsVisible = false;
	Camera->ResolvePreferredPivot(Body);
	TestTrue(TEXT("A hidden level supplies no warnings"), Camera->ActiveRooms.IsEmpty());
	StreamedLevel->bIsVisible = true;
	Camera->ResolvePreferredPivot(Body);
	TestTrue(TEXT("Showing the same loaded level restores membership"), Camera->ActiveRooms.Contains(StreamedRoom));
	World->RemoveLevel(StreamedLevel);
	Camera->ResolvePreferredPivot(Body);
	TestTrue(TEXT("Level removal retires surviving actors from framing"), Camera->ActiveRooms.IsEmpty());
	World->AddLevel(StreamedLevel);
	StreamedRoom->Destroy();
	World->RemoveLevel(StreamedLevel);
	auto* Viewer = World->SpawnActor<APawn>();
	auto* Other = World->SpawnActor<AActor>();
	Camera->BeginPuzzleDemonstration(*Initial, *Viewer, FVector(55, 85, 0));
	Camera->EndPuzzleDemonstration(*Other);
	TestTrue(TEXT("An unrelated room cannot end the current show"),
		Camera->DemonstrationOwner.Get() == Initial && Camera->DemonstrationViewer.Get() == Viewer);
	Camera->FollowTarget = Viewer;
	Camera->FollowAnchor = FVector::ZeroVector;
	Camera->EndPuzzleDemonstration(*Initial);
	const FVector ReturnPivot(100., 0., 0.);
	TestTrue(TEXT("Return eases out of playback"), FMath::IsNearlyEqual(Camera->AdvanceDemonstrationReturn(ReturnPivot, .25f).X, 15.625));
	TestTrue(TEXT("Halfway after half a second"), FMath::IsNearlyEqual(Camera->AdvanceDemonstrationReturn(ReturnPivot, .25f).X, 50.));
	TestTrue(TEXT("Return reaches the live pivot after one second"), Camera->AdvanceDemonstrationReturn(Body, .5f).Equals(Body));
	TestFalse(TEXT("The instrument releases the focus at the end of playback"), Camera->DemonstrationOwner.IsValid());
	Camera->BeginPuzzleDemonstration(*Other, *Viewer, Body);
	Other->Destroy();
	TestFalse(TEXT("Destroyed instrument cannot retain the camera"), Camera->DemonstrationOwner.IsValid());
	Camera->EndPlay(EEndPlayReason::RemovedFromWorld);
	TestTrue(TEXT("EndPlay releases both world subscriptions and cached framing"),
		!Camera->ActorSpawnedHandle.IsValid() && !Camera->ActorRemovedHandle.IsValid()
		&& !Camera->ObservedWorld.IsValid() && !Camera->RoomFraming && Camera->Rooms.IsEmpty());
	auto* Fresh = World->SpawnActor<AGirlSaviorPlayerCameraManager>();
	Fresh->ResolvePreferredPivot(FVector::ZeroVector);
	TestTrue(TEXT("Replacement manager discovers the original surviving room"), Fresh->ActiveRooms.Contains(Initial));
	return true;
}

#endif
