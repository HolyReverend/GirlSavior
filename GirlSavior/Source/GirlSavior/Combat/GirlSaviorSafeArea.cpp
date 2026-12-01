#include "Combat/GirlSaviorSafeArea.h"

#include "Combat/GirlSaviorCombatChannels.h"
#include "CollisionShape.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "GameFramework/Pawn.h"

// Safe areas overlap pawns without obstructing movement or projectiles.
AGirlSaviorSafeArea::AGirlSaviorSafeArea()
{
	PrimaryActorTick.bCanEverTick = false;
	SafeVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("SafeVolume"));
	SetRootComponent(SafeVolume);
	SafeVolume->InitBoxExtent(FVector(150.0f, 150.0f, 120.0f));
	SafeVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SafeVolume->SetCollisionObjectType(ECC_WorldDynamic);
	SafeVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	SafeVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	SafeVolume->SetGenerateOverlapEvents(true);
	SafeVolume->SetCanEverAffectNavigation(false);
	SafeVolume->OnComponentBeginOverlap.AddDynamic(this, &AGirlSaviorSafeArea::HandleBeginOverlap);
	SafeVolume->OnComponentEndOverlap.AddDynamic(this, &AGirlSaviorSafeArea::HandleEndOverlap);
}

// Include pawns already inside when the level starts.
void AGirlSaviorSafeArea::BeginPlay()
{
	Super::BeginPlay();
	SetProtectionActive(IsProtectionActive());
}

void AGirlSaviorSafeArea::ConfigureForCombat()
{
	bUseCombatCollision = true;
	RefreshCombatCollision();
}

void AGirlSaviorSafeArea::SetProtectionActive(bool bActive)
{
	ProtectionActive = bActive && IsValid(SafeVolume);
	RefreshCombatCollision();
	if (!IsProtectionActive())
	{
		ReleaseControllerTokens();
		return;
	}

	TArray<AActor*> OverlappingPawns;
	SafeVolume->GetOverlappingActors(OverlappingPawns, APawn::StaticClass());
	for (AActor* Pawn : OverlappingPawns)
	{
		RegisterPawn(Pawn);
	}
}

void AGirlSaviorSafeArea::RefreshCombatCollision()
{
	if (!IsValid(SafeVolume))
	{
		return;
	}
	const ECollisionResponse Response = IsProtectionActive() && bUseCombatCollision ? ECR_Block : ECR_Ignore;
	SafeVolume->SetCollisionResponseToChannel(GirlSaviorCombatChannels::HeroProjectile, Response);
	SafeVolume->SetCollisionResponseToChannel(GirlSaviorCombatChannels::EnemyProjectile, Response);
	SafeVolume->SetCollisionResponseToChannel(GirlSaviorCombatChannels::Occluder, Response);
}

void AGirlSaviorSafeArea::ReleaseControllerTokens()
{
	const auto Controllers = MoveTemp(RegisteredControllers);
	RegisteredControllers.Reset();
	for (const auto& Controller : Controllers)
	{
		if (Controller.IsValid())
		{
			Controller->SetSafeAreaActive(this, false);
		}
	}
}

// Streaming or destroying a volume must release only its own permission token.
void AGirlSaviorSafeArea::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetProtectionActive(false);
	Super::EndPlay(EndPlayReason);
}

bool AGirlSaviorSafeArea::IntersectsExpandedBox(const FVector& Start, const FVector& End,
	const FVector& LocalExpansion) const
{
	const FVector Extent = SafeVolume->GetScaledBoxExtent() + LocalExpansion;
	const FBox Bounds(-Extent, Extent);
	const FTransform& Transform = SafeVolume->GetComponentTransform();
	const FVector LocalStart = Transform.InverseTransformPositionNoScale(Start);
	const FVector LocalEnd = Transform.InverseTransformPositionNoScale(End);
	return Bounds.IsInsideOrOn(LocalStart) || Bounds.IsInsideOrOn(LocalEnd)
		|| FMath::LineBoxIntersection(Bounds, LocalStart, LocalEnd, LocalEnd - LocalStart);
}

bool AGirlSaviorSafeArea::IntersectsSegment(const FVector& Start, const FVector& End, float Radius) const
{
	return IsValid(SafeVolume) && IntersectsExpandedBox(Start, End, FVector(FMath::Max(0.f, Radius)));
}

bool AGirlSaviorSafeArea::IntersectsCapsule(const AActor& Actor) const
{
	if (!IsValid(SafeVolume))
	{
		return false;
	}
	if (const auto* Capsule = Actor.FindComponentByClass<UCapsuleComponent>())
	{
		return IntersectsCapsuleAt(Capsule->GetComponentLocation(), Capsule->GetScaledCapsuleRadius(),
			Capsule->GetScaledCapsuleHalfHeight());
	}
	const FVector Center = Actor.GetActorLocation();
	return SafeVolume->IsOverlappingActor(&Actor) || IntersectsSegment(Center, Center);
}

bool AGirlSaviorSafeArea::IntersectsCapsuleAt(const FVector& Center, float Radius, float HalfHeight) const
{
	constexpr float EdgeToleranceCm = 0.1f;
	if (!IntersectsCapsuleSweep(Center, Center, Radius + EdgeToleranceCm, HalfHeight + EdgeToleranceCm))
	{
		return false;
	}
	if (SafeVolume->IsPhysicsStateCreated() && Radius > 0.f)
	{
		// Include tangency so admission also covers the frame before overlap notifications.
		return SafeVolume->OverlapComponent(Center, FQuat::Identity,
			FCollisionShape::MakeCapsule(Radius + EdgeToleranceCm, FMath::Max(Radius, HalfHeight) + EdgeToleranceCm));
	}
	return true;
}

bool AGirlSaviorSafeArea::IntersectsCapsuleSweep(const FVector& Start, const FVector& End, float Radius,
	float HalfHeight) const
{
	if (!IsValid(SafeVolume))
	{
		return false;
	}
	const FVector LocalUp = SafeVolume->GetComponentTransform().InverseTransformVectorNoScale(FVector::UpVector);
	const FVector LocalExpansion = FVector(FMath::Max(0.f, Radius))
		+ LocalUp.GetAbs() * FMath::Max(0.f, HalfHeight - Radius);
	return IntersectsExpandedBox(Start, End, LocalExpansion);
}

void AGirlSaviorSafeArea::RegisterPawn(AActor* OtherActor)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	AGirlSaviorPlayerController* Controller = Pawn ? Cast<AGirlSaviorPlayerController>(Pawn->GetController()) : nullptr;
	if (!Controller || Controller->GetPawn() != Pawn)
	{
		return;
	}
	const bool bProtected = HasPawnContact(*Pawn);
	if (bProtected)
	{
		RegisteredControllers.Add(Controller);
	}
	else
	{
		RegisteredControllers.Remove(Controller);
	}
	Controller->SetSafeAreaActive(this, bProtected);
}

bool AGirlSaviorSafeArea::HasPawnContact(const APawn& Pawn) const
{
	return IsProtectionActive() && (bUseCombatCollision
		? IntersectsCapsule(Pawn) : SafeVolume->IsOverlappingActor(&Pawn));
}

// Repeated overlaps are idempotent in the controller's area registry.
void AGirlSaviorSafeArea::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	RegisterPawn(OtherActor);
}

void AGirlSaviorSafeArea::HandleEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex)
{
	for (auto It = RegisteredControllers.CreateIterator(); It; ++It)
	{
		AGirlSaviorPlayerController* Controller = It->Get();
		if (!Controller)
		{
			It.RemoveCurrent();
		}
		else if (!Controller->GetPawn() || !HasPawnContact(*Controller->GetPawn()))
		{
			Controller->SetSafeAreaActive(this, false);
			It.RemoveCurrent();
		}
	}
}
