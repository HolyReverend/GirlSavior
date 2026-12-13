#include "Expeditions/Rooms/GirlSaviorExpeditionRoomModule.h"

#include "Components/StaticMeshComponent.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"

bool AGirlSaviorExpeditionRoomModule::TryConfigureStoneFloor(UStaticMeshComponent& Floor,
    const FGirlSaviorResolvedExpeditionRoom& Placement, const UGirlSaviorRoomConnectionStandard& Standard,
    int32 LayoutSeed) const
{
    using namespace GirlSavior::RoomConnection;
    uint32 ActiveWorldSides = 0;
    for (const FName OpeningId : Placement.ActiveOpeningIds)
    {
        const auto* Opening = Openings.FindByPredicate([OpeningId](const FGirlSaviorRoomOpening& Candidate)
        {
            return Candidate.OpeningId == OpeningId;
        });
        FGirlSaviorRoomOpeningGeometry Geometry;
        if (!Opening || !TryResolveOpeningGeometry(FootprintInGridSteps, Placement.GridCenter,
            Placement.YawQuarterTurns, *Opening, Standard, Geometry))
        {
            return false;
        }
        // The shader chooses the closest side in world XY, including on rotated modules.
        const FIntPoint Normal = Geometry.Normal;
        ActiveWorldSides |= Normal.X > 0 ? 1u : Normal.Y > 0 ? 2u : Normal.X < 0 ? 4u : 8u;
    }

    const FIntPoint Span = RotateFootprint(FootprintInGridSteps, Placement.YawQuarterTurns);
    const double HalfStepCm = Standard.GridStepCm * 0.5;
    const uint32 SeedBits = static_cast<uint32>(LayoutSeed);
    // M_AbyssFloor reads RoomSize and Route as two vector parameters. Split for lossless float transport.
    Floor.SetCustomPrimitiveDataVector3(0, FVector(Span.X * HalfStepCm, Span.Y * HalfStepCm, Standard.ClearWidthCm * 0.5));
    Floor.SetCustomPrimitiveDataVector3(4, FVector(ActiveWorldSides, SeedBits & 0xffffu, SeedBits >> 16));
    return true;
}
