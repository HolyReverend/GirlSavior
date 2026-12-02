#pragma once

#include "CoreMinimal.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRoomModule.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionStandard.h"
#include "GirlSaviorRoomConnectionLayout.generated.h"

USTRUCT(BlueprintType)
struct FGirlSaviorRoomOpeningRef
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening Reference")
    FName RoomInstanceId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening Reference")
    FName OpeningId;

    bool operator==(const FGirlSaviorRoomOpeningRef& Other) const = default;

    friend uint32 GetTypeHash(const FGirlSaviorRoomOpeningRef& Ref)
    {
        return HashCombine(GetTypeHash(Ref.RoomInstanceId), GetTypeHash(Ref.OpeningId));
    }
};

USTRUCT(BlueprintType)
struct FGirlSaviorRoomConnection
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room Connection")
    FName ConnectionId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room Connection")
    FGirlSaviorRoomOpeningRef First;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room Connection")
    FGirlSaviorRoomOpeningRef Second;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room Connection")
    EGirlSaviorRoomInsert InsertKind = EGirlSaviorRoomInsert::Arch;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room Connection")
    TObjectPtr<AActor> InsertActor;
};

USTRUCT(BlueprintType)
struct FGirlSaviorRoomWallCap
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall Cap")
    FGirlSaviorRoomOpeningRef Opening;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall Cap")
    TObjectPtr<AActor> WallActor;
};

UCLASS()
class GIRLSAVIOR_API AGirlSaviorRoomConnectionLayout : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorRoomConnectionLayout();

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Room Layout")
    TObjectPtr<UGirlSaviorRoomConnectionStandard> Standard;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Room Layout")
    TArray<TObjectPtr<AGirlSaviorExpeditionRoomModule>> Rooms;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Room Layout", meta = (TitleProperty = "ConnectionId"))
    TArray<FGirlSaviorRoomConnection> Connections;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Room Layout")
    TArray<FGirlSaviorRoomWallCap> WallCaps;

    UFUNCTION(BlueprintCallable, Category = "Room Layout")
    TArray<FString> GetLayoutValidationErrors() const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
