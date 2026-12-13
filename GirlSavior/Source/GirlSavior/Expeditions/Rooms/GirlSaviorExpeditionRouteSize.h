#pragma once

#include "CoreMinimal.h"
#include "GirlSaviorExpeditionRouteSize.generated.h"

enum class EGirlSaviorExpeditionMode : uint8;

namespace GirlSavior::ExpeditionAssembly
{
inline constexpr int32 MaximumRuntimeExpeditionRooms = 50;
}

USTRUCT(BlueprintType)
struct FGirlSaviorExpeditionSizeSettings
{
    GENERATED_BODY()

    // Число комнат самой длинной вылазки на первом уровне до ограничений карточки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Size", meta=(ClampMin="1", ClampMax="50"))
    int32 StartingRoomCount = 16;

    // Общий потолок комнат с учётом всех веток, тупиков и выходов.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Size", meta=(ClampMin="1", ClampMax="50"))
    int32 SharedRoomLimit = 50;

    // Отношение длины Спасения к длине Сбора ресурсов в процентах. При 150 Сбор получает две трети.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Size", meta=(ClampMin="100"))
    int32 LengthRatioPercent = 150;

    bool IsValid() const;
};

struct FGirlSaviorExpeditionRouteSizePolicy
{
    FGirlSaviorExpeditionSizeSettings Scale;
    int32 CardRoomLimit = GirlSavior::ExpeditionAssembly::MaximumRuntimeExpeditionRooms;
    bool bScalable = false;
    TArray<int32> CompatibleRoomCounts;
};

struct FGirlSaviorScalableExpeditionSections
{
    int32 QuietLegRoomCount = 0;
    int32 RiskLegRoomCount = 0;
    TArray<int32> SpurRoomCounts;
};

namespace GirlSavior::ExpeditionAssembly
{
int32 ResolveRuntimeExpeditionRoomCount(const FGirlSaviorExpeditionRouteSizePolicy& Policy,
    EGirlSaviorExpeditionMode Mode, int32 FirstHeroLevel, int32 HeroLevel, int32 MaxHeroLevel);

int32 ResolveScalableExpeditionDeadEndCount(int32 PhysicalRoomCount);
int32 ResolveScalableExpeditionCampfireCount(int32 PhysicalRoomCount);
FIntPoint ResolveScalableExpeditionSpurRoomRange(int32 PhysicalRoomCount);
bool TryAllocateScalableExpeditionSections(int32 PhysicalRoomCount, int32 SharedRoomCount,
    FIntPoint QuietLegRoomRange, int32 Seed, FGirlSaviorScalableExpeditionSections& OutSections);
}
