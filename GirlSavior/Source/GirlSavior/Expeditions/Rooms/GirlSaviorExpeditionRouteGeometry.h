#pragma once

#include "CoreMinimal.h"
#include "GirlSaviorExpeditionRouteGeometry.generated.h"

class UGirlSaviorExpeditionAssemblyCatalog;
struct FGirlSaviorResolvedExpeditionLayout;
struct FGirlSaviorResolvedExpeditionRoom;
struct FGirlSaviorRoomOpeningGeometry;

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionRouteGeometry
{
    GENERATED_BODY()

    // Sorted paths in start-relative grid coordinates with the first passage facing +X.
    UPROPERTY()
    FString Course;

    // Unique path prefixes, including the exit from the third room.
    UPROPERTY()
    FString Opening;

    bool IsValid() const;
    bool operator==(const FGirlSaviorExpeditionRouteGeometry&) const = default;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorGeneratedDepartureGeometry
{
    GENERATED_BODY()

    UPROPERTY()
    FName MissionId;

    UPROPERTY()
    FName RegionId;

    UPROPERTY()
    FGuid RunId;

    UPROPERTY()
    FGirlSaviorExpeditionRouteGeometry Geometry;

    bool IsValid() const;
    bool operator==(const FGirlSaviorGeneratedDepartureGeometry&) const = default;
};

namespace GirlSavior::ExpeditionAssembly
{
GIRLSAVIOR_API bool TryDescribeExpeditionRouteGeometry(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, FGirlSaviorExpeditionRouteGeometry& OutGeometry);
bool TryDescribeExpeditionItineraryGeometry(const FGirlSaviorResolvedExpeditionLayout& Layout,
    TConstArrayView<FName> PrimaryPath, TConstArrayView<FName> AlternatePath, double GridStepCm,
    TFunctionRef<bool(const FGirlSaviorResolvedExpeditionRoom&, FName, FGirlSaviorRoomOpeningGeometry&)> ReadPassage,
    FGirlSaviorExpeditionRouteGeometry& OutGeometry);
}
