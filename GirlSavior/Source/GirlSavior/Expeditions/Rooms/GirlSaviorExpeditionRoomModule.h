#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorExpeditionRoomModule.generated.h"

class AGirlSaviorCombatRoom;
class UGirlSaviorRoomConnectionStandard;
struct FGirlSaviorResolvedExpeditionRoom;
struct FGirlSaviorResolvedExpeditionLayout;

UENUM(BlueprintType)
enum class EGirlSaviorRoomSide : uint8
{
    East, North, West, South
};

UENUM(BlueprintType)
enum class EGirlSaviorRoomInsert : uint8
{
    Arch, Gate, Wall
};

USTRUCT(BlueprintType)
struct FGirlSaviorRoomOpening
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening")
    FName OpeningId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening")
    EGirlSaviorRoomSide Side = EGirlSaviorRoomSide::East;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening")
    FName FormatId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening")
    TArray<EGirlSaviorRoomInsert> AllowedInserts;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening")
    bool bAllowsEntry = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening")
    bool bAllowsExit = true;

    // Capsule-center placement on the room side of the opening.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening", meta = (EditCondition = "bAllowsEntry"))
    FTransform EntryTransformLocal;
};

USTRUCT(BlueprintType)
struct FGirlSaviorRoomOpeningSet
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening Set")
    TArray<FName> OpeningIds;
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorExpeditionRoomModule : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorExpeditionRoomModule();

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room Module")
    TObjectPtr<UMaterialInterface> WallMaterial;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "Room Module")
    TObjectPtr<UMaterialInterface> ClosedPanelMaterial;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "Room Module")
    TObjectPtr<UMaterialInterface> GateMaterial;

    bool TryInstallStoneWalls(const UStaticMeshComponent& Floor, const FGirlSaviorResolvedExpeditionRoom& Placement,
        const UGirlSaviorRoomConnectionStandard& Standard, const FGirlSaviorResolvedExpeditionLayout& Layout,
        bool bOpenOppositeEntry = false);
    bool HasStoneWalls() const { return !StoneWallParts.IsEmpty(); }
    bool OwnsBoulderPocketCapCollision(FName OpeningId) const
    {
        return !OpeningId.IsNone() && OpeningId == BoulderPocketCapId;
    }

private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<UPrimitiveComponent>> StoneWallParts;
    FName BoulderPocketCapId;

public:

    bool TryConfigureStoneFloor(UStaticMeshComponent& Floor, const FGirlSaviorResolvedExpeditionRoom& Placement,
        const UGirlSaviorRoomConnectionStandard& Standard, int32 LayoutSeed) const;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room Module")
    FName TemplateId;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room Module")
    FIntPoint FootprintInGridSteps = FIntPoint::ZeroValue;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room Module")
    TArray<int32> AllowedYawQuarterTurns;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room Module", meta = (TitleProperty = "OpeningId"))
    TArray<FGirlSaviorRoomOpening> Openings;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room Module")
    TArray<FGirlSaviorRoomOpeningSet> AllowedActiveOpeningSets;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Room Placement")
    FName RoomInstanceId;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Room Placement")
    TObjectPtr<AGirlSaviorCombatRoom> CombatRoom;
};
