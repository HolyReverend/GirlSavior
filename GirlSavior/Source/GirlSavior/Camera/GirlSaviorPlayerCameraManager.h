#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "GirlSaviorPlayerCameraManager.generated.h"

class AGirlSaviorCameraRoomBounds;
class FGirlSaviorCameraRoomFraming;
class UPrimitiveComponent;
class UGirlSaviorCameraSettings;
struct FSceneViewProjectionData;

UCLASS()
class GIRLSAVIOR_API AGirlSaviorPlayerCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()

public:
	const UGirlSaviorCameraSettings& GetCameraSettings() const;
	FVector ToWorldMoveIntent(const FVector2D& ScreenIntent) const;
	virtual void UpdateCamera(float DeltaTime) override;

	// Resolve destination and replace follow history at the next evaluation.
	UFUNCTION(BlueprintCallable, Category = "Prototype|Camera")
	void RequestFollowSnap();
	void PlayBoulderImpact(const FVector& ImpactPoint);

	void BeginPuzzleDemonstration(AActor& PuzzleOwner, APawn& Viewer, const FVector& FloorCentre, double DistanceScale = 1.);
	void EndPuzzleDemonstration(const AActor& PuzzleOwner);

protected:
	virtual void UpdateViewTargetInternal(FTViewTarget& OutVT, float DeltaTime) override;
	virtual void ApplyCameraModifiers(float DeltaTime, FMinimalViewInfo& InOutPOV) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Prototype|Camera")
	TObjectPtr<UGirlSaviorCameraSettings> CameraSettings;

private:
	float ImpactSeconds = 0.f;
	float ImpactStrength = 0.f;
#if WITH_DEV_AUTOMATION_TESTS
	friend class FGirlSaviorCameraRoomLifetimeTest;
#endif
	void RefreshBoundsCache();
	void InvalidateRoomListForActor(AActor* Actor);
	void ReleaseRoomDiscovery();
	FVector ResolvePreferredPivot(const FVector& BodyCenter);
	FVector ConstrainAnchor(const FVector& Anchor, const FVector& BodyCenter, const FMinimalViewInfo& POV) const;
	bool BuildCandidateProjection(const FMinimalViewInfo& POV, FSceneViewProjectionData& Data) const;
	void UpdateOcclusion(float DeltaTime, bool bImmediate);
	void RestoreOcclusion();

	struct FRoomGeometry
	{
		TWeakObjectPtr<AGirlSaviorCameraRoomBounds> Room;
		FTransform Transform;
		FVector Extent;
	};

	TWeakObjectPtr<AActor> DemonstrationOwner;
	TWeakObjectPtr<APawn> DemonstrationViewer;
	double DemonstrationDistanceScale = 1.;
	double CurrentDistanceScale = 1.;
	FVector DemonstrationCentre = FVector::ZeroVector;
	FVector ReturnStartAnchor = FVector::ZeroVector;
	static constexpr double ReturnDurationSeconds = 1.0;
	double ReturnElapsedSeconds = ReturnDurationSeconds;
	FVector AdvanceDemonstrationReturn(const FVector& Preferred, float DeltaTime);

	TWeakObjectPtr<UWorld> ObservedWorld;
	FDelegateHandle ActorSpawnedHandle;
	FDelegateHandle ActorRemovedHandle;
	bool bRoomListDirty = true;
	TArray<TWeakObjectPtr<ULevel>> CachedLevels;
	TArray<TWeakObjectPtr<AGirlSaviorCameraRoomBounds>> Rooms;
	TSharedPtr<FGirlSaviorCameraRoomFraming> RoomFraming;
	TArray<FRoomGeometry> EligibleRoomGeometry;
	double CachedWallInset = -1.;
	TArray<TWeakObjectPtr<AGirlSaviorCameraRoomBounds>> ActiveRooms;
	TWeakObjectPtr<AActor> FollowTarget;
	FVector FollowAnchor = FVector::ZeroVector;
	TMap<TWeakObjectPtr<UPrimitiveComponent>, float> Fades;
	bool bSnapRequested = true;
	bool bCutEvaluated = false;
};
