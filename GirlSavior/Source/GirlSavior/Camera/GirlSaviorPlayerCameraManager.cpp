#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camera/GirlSaviorCameraSettings.h"
#include "Expeditions/GirlSaviorExpeditionTransitionSubsystem.h"
#include "Camera/GirlSaviorCameraRoomBounds.h"
#include "Camera/GirlSaviorCameraRoomFraming.h"
#include "Components/BoxComponent.h"
#include "Camera/GirlSaviorCameraChannels.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "GameFramework/PlayerController.h"
#include "Math/RotationMatrix.h"
#include "SceneView.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorCamera, Log, All);

namespace
{
void SetForegroundFade(UPrimitiveComponent& Component, float Amount)
{
	Component.SetCustomPrimitiveDataFloat(0, Amount);
	if (auto* Door = Cast<AGirlSaviorCombatDoor>(Component.GetOwner()))
	{
		Door->SetFaceHiddenByCamera(Amount > UE_KINDA_SMALL_NUMBER);
	}
}

bool ProjectInside(const FVector& Point, const FSceneViewProjectionData& Data, const FVector2D& Margin)
{
	const FVector4 Clip = Data.ComputeViewProjectionMatrix().TransformFVector4(FVector4(Point, 1.));
	if (!FMath::IsFinite(Clip.W) || Clip.W <= UE_SMALL_NUMBER) return false;
	const double X = .5 + .5 * Clip.X / Clip.W;
	const double Y = .5 - .5 * Clip.Y / Clip.W;
	return FMath::IsFinite(X) && FMath::IsFinite(Y)
		&& X >= Margin.X && X <= 1. - Margin.X && Y >= Margin.Y && Y <= 1. - Margin.Y;
}
}

const UGirlSaviorCameraSettings& AGirlSaviorPlayerCameraManager::GetCameraSettings() const
{
	// Native/default instances remain usable before a content settings asset is assigned.
	if (CameraSettings && ensureMsgf(CameraSettings->IsConfigurationValid(), TEXT("Invalid prototype camera settings: %s"), *GetNameSafe(CameraSettings)))
		return *CameraSettings;
	return *GetDefault<UGirlSaviorCameraSettings>();
}

FVector AGirlSaviorPlayerCameraManager::ToWorldMoveIntent(const FVector2D& ScreenIntent) const
{
	const FRotationMatrix Basis(FRotator(0.f, GetCameraSettings().ViewRotation.Yaw, 0.f));
	return Basis.GetUnitAxis(EAxis::Y) * ScreenIntent.X + Basis.GetUnitAxis(EAxis::X) * ScreenIntent.Y;
}

void AGirlSaviorPlayerCameraManager::BeginPuzzleDemonstration(AActor& PuzzleOwner, APawn& Viewer, const FVector& FloorCentre, double DistanceScale)
{
	DemonstrationDistanceScale = FMath::Clamp(DistanceScale, 1., 1.5);
	ReturnElapsedSeconds = ReturnDurationSeconds;
	DemonstrationOwner = &PuzzleOwner;
	DemonstrationViewer = &Viewer;
	DemonstrationCentre = FloorCentre;
}

void AGirlSaviorPlayerCameraManager::EndPuzzleDemonstration(const AActor& PuzzleOwner)
{
	if (DemonstrationOwner.Get() == &PuzzleOwner)
	{
		if (DemonstrationViewer.IsValid() && FollowTarget.Get() == DemonstrationViewer.Get())
		{
			ReturnStartAnchor = FollowAnchor;
			ReturnElapsedSeconds = 0.;
		}
		DemonstrationOwner.Reset();
		DemonstrationViewer.Reset();
	}
}

void AGirlSaviorPlayerCameraManager::RequestFollowSnap()
{
	bSnapRequested = true;
}

void AGirlSaviorPlayerCameraManager::InvalidateRoomListForActor(AActor* Actor)
{
	if (Actor && Actor->IsA<AGirlSaviorCameraRoomBounds>())
	{
		bRoomListDirty = true;
	}
}

void AGirlSaviorPlayerCameraManager::ReleaseRoomDiscovery()
{
	if (UWorld* World = ObservedWorld.Get())
	{
		World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
		World->RemoveOnActorRemovedFromWorldHandler(ActorRemovedHandle);
	}
	ActorSpawnedHandle.Reset();
	ActorRemovedHandle.Reset();
	ObservedWorld.Reset();
	CachedLevels.Reset();
	Rooms.Reset();
	EligibleRoomGeometry.Reset();
	ActiveRooms.Reset();
	RoomFraming.Reset();
	bRoomListDirty = true;
}

void AGirlSaviorPlayerCameraManager::RefreshBoundsCache()
{
	UWorld* World = GetWorld();
	if (World != ObservedWorld.Get())
	{
		ReleaseRoomDiscovery();
		ObservedWorld = World;
		ActorSpawnedHandle = World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(
			this, &ThisClass::InvalidateRoomListForActor));
		ActorRemovedHandle = World->AddOnActorRemovedFromWorldHandler(FOnActorRemovedFromWorld::FDelegate::CreateUObject(
			this, &ThisClass::InvalidateRoomListForActor));
	}

	int32 VisibleLevelCount = 0;
	for (ULevel* Level : World->GetLevels())
	{
		const FLevelCollection* Collection = Level->GetCachedLevelCollection();
		if (!Level->bIsVisible || Level->bIsBeingRemoved || Level->bIsDisassociatingLevel
			|| (Collection && World->GetActiveLevelCollection() && Collection != World->GetActiveLevelCollection()
				&& Collection->GetType() != ELevelCollectionType::StaticLevels))
		{
			continue;
		}
		if (!CachedLevels.IsValidIndex(VisibleLevelCount))
		{
			CachedLevels.Add(Level);
			bRoomListDirty = true;
		}
		else if (CachedLevels[VisibleLevelCount].Get() != Level)
		{
			CachedLevels[VisibleLevelCount] = Level;
			bRoomListDirty = true;
		}
		++VisibleLevelCount;
	}
	if (CachedLevels.Num() != VisibleLevelCount)
	{
		CachedLevels.SetNum(VisibleLevelCount, EAllowShrinking::No);
		bRoomListDirty = true;
	}
	if (!bRoomListDirty)
	{
		return;
	}
	Rooms.Reset();
	for (const auto& Level : CachedLevels)
	{
		for (AActor* Actor : Level->Actors)
		{
			if (auto* Room = Cast<AGirlSaviorCameraRoomBounds>(Actor); IsValid(Room))
			{
				Rooms.Add(Room);
				if (Room->IsActorInitialized() && !Room->IsConfigurationValid())
				{
					UE_LOG(LogGirlSaviorCamera, Warning, TEXT("Invalid camera room: %s"), *Room->GetName());
				}
			}
		}
	}
	bRoomListDirty = false;
}

FVector AGirlSaviorPlayerCameraManager::ResolvePreferredPivot(const FVector& BodyCenter)
{
	RefreshBoundsCache();
	const double Inset = GetCameraSettings().WallInset;
	bool bRebuild = !RoomFraming || CachedWallInset != Inset;
	int32 EligibleCount = 0;
	for (const auto& Entry : Rooms)
	{
		const auto* Room = Entry.Get();
		if (!Room || !Room->IsActorInitialized() || !Room->IsConfigurationValid() || !Room->MembershipBox->IsRegistered())
		{
			continue;
		}
		const FTransform& Transform = Room->MembershipBox->GetComponentTransform();
		const FVector Extent = Room->MembershipBox->GetUnscaledBoxExtent();
		if (FMath::Abs(Transform.InverseTransformPosition(BodyCenter).Z) > Extent.Z)
		{
			continue;
		}
		if (!EligibleRoomGeometry.IsValidIndex(EligibleCount))
		{
			EligibleRoomGeometry.Add({Entry, Transform, Extent});
			bRebuild = true;
		}
		else
		{
			auto& Cached = EligibleRoomGeometry[EligibleCount];
			if (Cached.Room != Entry || !Cached.Transform.Equals(Transform, 0.) || Cached.Extent != Extent)
			{
				Cached = {Entry, Transform, Extent};
				bRebuild = true;
			}
		}
		++EligibleCount;
	}
	if (EligibleCount != EligibleRoomGeometry.Num())
	{
		EligibleRoomGeometry.SetNum(EligibleCount, EAllowShrinking::No);
		bRebuild = true;
	}
	if (bRebuild)
	{
		TArray<TArray<FVector2D>> Polygons;
		Polygons.Reserve(EligibleCount);
		for (const auto& Geometry : EligibleRoomGeometry)
		{
			const FVector& Extent = Geometry.Extent;
			auto& Polygon = Polygons.AddDefaulted_GetRef();
			Polygon.Reserve(4);
			for (const FVector Corner : {FVector(-Extent.X, -Extent.Y, 0), FVector(Extent.X, -Extent.Y, 0),
				FVector(Extent.X, Extent.Y, 0), FVector(-Extent.X, Extent.Y, 0)})
			{
				Polygon.Add(FVector2D(Geometry.Transform.TransformPosition(Corner)));
			}
		}
		RoomFraming = MakeShared<FGirlSaviorCameraRoomFraming>();
		if (!RoomFraming->Build(Polygons, Inset) && !Polygons.IsEmpty())
		{
			UE_LOG(LogGirlSaviorCamera, Warning, TEXT("Could not build room camera framing."));
		}
		CachedWallInset = Inset;
	}
	ActiveRooms.Reset();
	const FVector2D BodyXY(BodyCenter.X, BodyCenter.Y);
	const int32 Region = RoomFraming->GetRegionIndex(BodyXY);
	if (Region == INDEX_NONE)
	{
		return BodyCenter;
	}
	for (const auto& Geometry : EligibleRoomGeometry)
	{
		if (RoomFraming->GetRegionIndex(FVector2D(Geometry.Transform.GetLocation())) == Region)
		{
			ActiveRooms.Add(Geometry.Room);
		}
	}
	const FVector2D Pivot = RoomFraming->GetPreferredPivot(BodyXY);
	return FVector(Pivot.X, Pivot.Y, BodyCenter.Z);
}

bool AGirlSaviorPlayerCameraManager::BuildCandidateProjection(const FMinimalViewInfo& POV, FSceneViewProjectionData& Data) const
{
	const ULocalPlayer* Player = PCOwner ? PCOwner->GetLocalPlayer() : nullptr;
	FViewport* Viewport = Player && Player->ViewportClient ? Player->ViewportClient->Viewport : nullptr;
	if (!Viewport || Viewport->GetSizeXY().X <= 0 || Viewport->GetSizeXY().Y <= 0 || Player->Size.X <= 0 || Player->Size.Y <= 0)
		return false;

	// Match installed LocalPlayer.cpp: raw player rect first, then projection constraint.
	const FIntPoint Size = Viewport->GetSizeXY();
	const FIntPoint Start(FMath::TruncToInt(Player->Origin.X * Size.X) + Viewport->GetInitialPositionXY().X,
		FMath::TruncToInt(Player->Origin.Y * Size.Y) + Viewport->GetInitialPositionXY().Y);
	const FIntPoint Extent(FMath::TruncToInt(Player->Size.X * Size.X), FMath::TruncToInt(Player->Size.Y * Size.Y));
	if (Extent.X <= 0 || Extent.Y <= 0) return false;
	Data.SetViewRectangle(FIntRect(Start, Start + Extent));
	Data.ViewOrigin = POV.Location;
	Data.ViewRotationMatrix = FInverseRotationMatrix(POV.Rotation) * FMatrix(
		FPlane(0, 0, 1, 0), FPlane(1, 0, 0, 0), FPlane(0, 1, 0, 0), FPlane(0, 0, 0, 1));
	FMinimalViewInfo Candidate = POV;
	FMinimalViewInfo::CalculateProjectionMatrixGivenView(Candidate, AspectRatio_MaintainXFOV, Viewport, Data);
	return Data.GetConstrainedViewRect().Width() > 0 && Data.GetConstrainedViewRect().Height() > 0;
}

FVector AGirlSaviorPlayerCameraManager::ConstrainAnchor(const FVector& Anchor, const FVector& BodyCenter, const FMinimalViewInfo& POV) const
{
	FSceneViewProjectionData Data;
	if (!BuildCandidateProjection(POV, Data)) return BodyCenter;
	const FVector2D Margin(FMath::Clamp(GetCameraSettings().HeroScreenMargin.X, 0., .49), FMath::Clamp(GetCameraSettings().HeroScreenMargin.Y, 0., .49));
	if (ProjectInside(BodyCenter, Data, Margin)) return Anchor;
	const FVector Offset = Anchor - POV.Location;
	Data.ViewOrigin = BodyCenter - Offset;
	if (!ProjectInside(BodyCenter, Data, Margin))
	{
		UE_LOG(LogGirlSaviorCamera, Warning, TEXT("Centered hero projection failed; check camera tuning."));
		return BodyCenter;
	}
	double Fail = 0., Pass = 1.;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const double Mid = .5 * (Fail + Pass);
		Data.ViewOrigin = FMath::Lerp(Anchor, BodyCenter, Mid) - Offset;
		if (ProjectInside(BodyCenter, Data, Margin)) Pass = Mid;
		else Fail = Mid;
	}
	return FMath::Lerp(Anchor, BodyCenter, Pass);
}

FVector AGirlSaviorPlayerCameraManager::AdvanceDemonstrationReturn(const FVector& Preferred, float DeltaTime)
{
	ReturnElapsedSeconds = FMath::Min(ReturnDurationSeconds, ReturnElapsedSeconds + FMath::Max(0.f, DeltaTime));
	const double Alpha = FMath::SmoothStep(0., ReturnDurationSeconds, ReturnElapsedSeconds);
	return FMath::Lerp(ReturnStartAnchor, Preferred, Alpha);
}

void AGirlSaviorPlayerCameraManager::UpdateViewTargetInternal(FTViewTarget& OutVT, float DeltaTime)
{
	const AGirlSaviorCharacter* Character = Cast<AGirlSaviorCharacter>(OutVT.Target);
	if (!Character)
	{
		FollowTarget.Reset();
		ActiveRooms.Reset();
		RestoreOcclusion();
		Super::UpdateViewTargetInternal(OutVT, DeltaTime);
		return;
	}
	const FVector BodyCenter = Character->GetCapsuleComponent()->GetComponentLocation();
	FVector Preferred = ResolvePreferredPivot(BodyCenter);
	const bool bShowingPuzzle = DemonstrationOwner.IsValid() && DemonstrationViewer.Get() == Character;
	if (bShowingPuzzle)
	{
		// Keep every floor cue visible from the keys. The normal follow easing and hero margins still apply.
		Preferred = FMath::Lerp(DemonstrationCentre, Preferred, .15);
		Preferred.Z = BodyCenter.Z;
	}
	const bool bSnap = bSnapRequested || FollowTarget.Get() != Character;
	FVector Anchor = Preferred;
	if (bSnap)
	{
		ReturnElapsedSeconds = ReturnDurationSeconds;
	}
	else if (ReturnElapsedSeconds < ReturnDurationSeconds)
	{
		Anchor = AdvanceDemonstrationReturn(Preferred, DeltaTime);
	}
	else
	{
		const float Settle = FMath::IsFinite(GetCameraSettings().FollowSettleSeconds) && GetCameraSettings().FollowSettleSeconds > 0.f ? GetCameraSettings().FollowSettleSeconds : .2f;
		const double Alpha = 1. - FMath::Exp(-FMath::Loge(20.) * FMath::Max(0.f, DeltaTime) / Settle);
		Anchor = FMath::Lerp(FollowAnchor, Preferred, Alpha);
		if (FVector::DistSquaredXY(Anchor, Preferred) < 1.) Anchor = Preferred;
	}
	Anchor.Z = BodyCenter.Z;
	OutVT.POV.Rotation = GetCameraSettings().ViewRotation;
	OutVT.POV.FOV = GetCameraSettings().ViewFieldOfView;
	OutVT.POV.ProjectionMode = ECameraProjectionMode::Perspective;
	OutVT.POV.AspectRatioAxisConstraint = AspectRatio_MaintainXFOV;
	OutVT.POV.bConstrainAspectRatio = false;
	double TargetScale = bShowingPuzzle ? DemonstrationDistanceScale : 1.;
    if (const auto* Passage = GetWorld()->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
        !bShowingPuzzle && Passage && Passage->IsCampReady() && !Passage->IsLiveActive())
    {
        // Both threshold signs fit at once. Ease back to the combat distance within gallery A.
        const auto& Path = Passage->GetPassagePath();
        const FVector Local = Path.Camp.InverseTransformPosition(BodyCenter);
        const double IntoTunnel = FMath::Abs(Local.Y - Path.LaneY) <= 400. ? Local.X - 1100. : 0.;
        TargetScale = FMath::Lerp(1.67, 1., FMath::SmoothStep(0., 1300., IntoTunnel));
    }
	CurrentDistanceScale = bSnap ? TargetScale : FMath::FInterpTo(CurrentDistanceScale, TargetScale, DeltaTime, 6.);
	const FVector ViewOffset = GetCameraSettings().ViewRotation.Vector() * (GetCameraSettings().FollowDistance * CurrentDistanceScale);
	OutVT.POV.Location = Anchor - ViewOffset;
	FollowAnchor = ConstrainAnchor(Anchor, BodyCenter, OutVT.POV);
	OutVT.POV.Location = FollowAnchor - ViewOffset;
    // Keep the follow anchor stable. Gameplay bypasses ordinary camera modifiers.
    if (bSnap || bShowingPuzzle) ImpactSeconds = 0.f;
    if (ImpactSeconds > 0.f)
    {
        ImpactSeconds = FMath::Max(0.f, ImpactSeconds-DeltaTime);
        const float Time = .31f-ImpactSeconds;
        const float Envelope = ImpactStrength * FMath::Square(ImpactSeconds/.31f);
        const FRotationMatrix View(OutVT.POV.Rotation);
        OutVT.POV.Location += Envelope * (View.GetUnitAxis(EAxis::Z)*(5.5f*FMath::Sin(87.f*Time))
            + View.GetUnitAxis(EAxis::Y)*(2.4f*FMath::Sin(63.f*Time)));
    }
	FollowTarget = OutVT.Target;
	bSnapRequested = false;
	if (bSnap)
	{
		RestoreOcclusion();
		bCutEvaluated = true;
		SetGameCameraCutThisFrame();
	}
}

void AGirlSaviorPlayerCameraManager::PlayBoulderImpact(const FVector& ImpactPoint)
{
    const auto* Target = GetViewTarget();
    if (!Target || !Target->IsA<AGirlSaviorCharacter>()) return;
    const double Distance = FVector::Dist2D(Target->GetActorLocation(),ImpactPoint);
    ImpactStrength = 1.f - FMath::SmoothStep(650.f,1850.f,float(Distance));
    ImpactSeconds = .31f;
}

void AGirlSaviorPlayerCameraManager::ApplyCameraModifiers(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	// Gameplay projection is authoritative; modifiers affect only other view targets.
	if (Cast<AGirlSaviorCharacter>(GetViewTarget())) ClearCachedPPBlends();
	else Super::ApplyCameraModifiers(DeltaTime, InOutPOV);
}

void AGirlSaviorPlayerCameraManager::UpdateCamera(float DeltaTime)
{
	bCutEvaluated = false;
	Super::UpdateCamera(DeltaTime);
	if (FollowTarget.IsValid() && FollowTarget.Get() == GetViewTarget())
	{
		const bool bCut = bCutEvaluated || bGameCameraCutThisFrame;
		if (bCut) RestoreOcclusion();
		UpdateOcclusion(DeltaTime, bCut);
	}
	else
	{
		RestoreOcclusion();
		FollowTarget.Reset();
		ActiveRooms.Reset();
	}
}

UPrimitiveComponent* GirlSaviorCamera::ResolveForegroundFadeTarget(const FHitResult& Hit,
	const FVector& CameraWorld, const FVector& HeroWorld, EOcclusionSample Sample)
{
	UPrimitiveComponent* Component = Hit.GetComponent();
	if (!Component || Component->ComponentHasTag(TEXT("PassageOpaque"))) return nullptr;

	const bool bWallProbe = Component->ComponentHasTag(FadeParentTag);
	if (bWallProbe || Component->ComponentHasTag(FadePanelTag))
	{
		// A lateral or warning ray can end behind the hero's back wall. Only the hero and
		// camera decide which side of the struck plane is foreground, even at a jamb edge.
		const FVector ThicknessAxis = bWallProbe ? Component->GetRightVector() : Component->GetForwardVector();
		const double CameraSide = FVector::DotProduct(CameraWorld - Hit.ImpactPoint, ThicknessAxis);
		const double HeroSide = FVector::DotProduct(HeroWorld - Hit.ImpactPoint, ThicknessAxis);
		if (CameraSide * HeroSide >= 0.) return nullptr;
		if (bWallProbe) Component = Cast<UPrimitiveComponent>(Component->GetAttachParent());
	}
	else if (Sample == EOcclusionSample::WallOnly) return nullptr;
	return Component && !Component->ComponentHasTag(TEXT("PassageOpaque"))
        && Component->ComponentHasTag(TEXT("CameraFade")) ? Component : nullptr;
}

void AGirlSaviorPlayerCameraManager::UpdateOcclusion(float DeltaTime, bool bImmediate)
{
	const ULocalPlayer* Player = PCOwner ? PCOwner->GetLocalPlayer() : nullptr;
	FViewport* Viewport = Player && Player->ViewportClient ? Player->ViewportClient->Viewport : nullptr;
	FSceneViewProjectionData Data;
	TSet<TWeakObjectPtr<UPrimitiveComponent>> Obstructing;
	if (Player && Viewport && Player->GetProjectionData(Viewport, Data))
	{
		const FVector BodyCenter = FollowTarget->GetActorLocation();
		TArray<FVector> Samples = { BodyCenter };
		FCollisionQueryParams Params(SCENE_QUERY_STAT(PrototypeCameraOcclusion), false);
		Params.AddIgnoredActor(FollowTarget.Get());
		for (const auto& Entry : ActiveRooms)
		{
			if (const AGirlSaviorCameraRoomBounds* Room = Entry.Get())
			{
				for (AActor* Warning : Room->WarningActors)
				{
					if (!IsValid(Warning)) continue;
					Params.AddIgnoredActor(Warning);
					if (!Warning->IsHidden() && FVector::DistSquaredXY(BodyCenter, Warning->GetActorLocation()) <= FMath::Square(FMath::Max(0.f, GetCameraSettings().NearbyWarningRange)))
						Samples.AddUnique(Warning->GetActorLocation());
				}
			}
		}
		const int32 FirstWallSample = Samples.Num();
		// Floor telegraphs extend beyond the capsule even when the attacker is outside the frame.
		if (const auto* Hero = Cast<AGirlSaviorCharacter>(FollowTarget.Get()))
		{
			const double Height = Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const FVector Feet = BodyCenter - FVector(0, 0, Height - 4.);
			// Cover the full width of a standard passage so both adjoining walls yield at a closed gate.
			constexpr double HalfPassageWidthCm = 170.;
			const FVector Across = GetCameraRotation().RotateVector(FVector::RightVector) * HalfPassageWidthCm;
			Samples.Append({ Feet, Feet - Across, Feet + Across, BodyCenter + FVector(0, 0, Height) });
		}
		for (int32 Index = 0; Index < Samples.Num(); ++Index)
		{
			const FVector& Point = Samples[Index];
			if (!ProjectInside(Point, Data, FVector2D::ZeroVector)) continue;
			TArray<FHitResult> Hits;
			// Overlap-only multi-traces return false but still contain useful hits.
			GetWorld()->LineTraceMultiByChannel(Hits, Data.ViewOrigin, Point, GirlSaviorCamera::OcclusionChannel, Params);
			const auto Sample = Index >= FirstWallSample ? GirlSaviorCamera::EOcclusionSample::WallOnly
				: GirlSaviorCamera::EOcclusionSample::BodyOrWarning;
			for (const FHitResult& Hit : Hits)
			{
				if (auto* Target = GirlSaviorCamera::ResolveForegroundFadeTarget(Hit, Data.ViewOrigin, BodyCenter, Sample))
					Obstructing.Add(Target);
			}
		}
	}
	for (const auto& Component : Obstructing) Fades.FindOrAdd(Component);
	const float Duration = FMath::IsFinite(GetCameraSettings().FadeSeconds) && GetCameraSettings().FadeSeconds > 0.f ? GetCameraSettings().FadeSeconds : .15f;
	const float Step = FMath::Max(0.f, DeltaTime) / Duration;
	for (auto It = Fades.CreateIterator(); It; ++It)
	{
		UPrimitiveComponent* Component = It.Key().Get();
		if (!Component) { It.RemoveCurrent(); continue; }
		const float Target = Obstructing.Contains(It.Key()) ? 1.f : 0.f;
		It.Value() = bImmediate ? Target : FMath::FInterpConstantTo(It.Value(), Target, 1.f, Step);
		SetForegroundFade(*Component, It.Value() * (1.f - FMath::Clamp(GetCameraSettings().MinimumCoverage, 0.f, 1.f)));
		if (It.Value() == 0.f && Target == 0.f) It.RemoveCurrent();
	}
}

void AGirlSaviorPlayerCameraManager::RestoreOcclusion()
{
	for (const auto& Entry : Fades)
		if (UPrimitiveComponent* Component = Entry.Key.Get()) SetForegroundFade(*Component, 0.f);
	Fades.Reset();
}

void AGirlSaviorPlayerCameraManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseRoomDiscovery();
	RestoreOcclusion();
	Super::EndPlay(EndPlayReason);
}
