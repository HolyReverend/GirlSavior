#include "Expeditions/Rooms/GirlSaviorExpeditionRouteGeometry.h"

#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutPlanner.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionStandard.h"

namespace
{
using FOpeningGeometry = FGirlSaviorRoomOpeningGeometry;

bool IsGeometryTextValid(const FString& Value, int32 MaximumLength)
{
    if (Value.IsEmpty() || Value.Len() > MaximumLength)
    {
        return false;
    }
    for (const TCHAR Character : Value)
    {
        if ((Character < TEXT('0') || Character > TEXT('9'))
            && Character != TEXT('.') && Character != TEXT('-') && Character != TEXT(',') && Character != TEXT('|') && Character != TEXT('/'))
        {
            return false;
        }
    }
    return true;
}

bool TryReadPassage(const FGirlSaviorResolvedExpeditionLayout& Layout, const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorResolvedExpeditionRoom& From, FName Toward, FOpeningGeometry& OutOpening)
{
    const FGirlSaviorRoomOpeningRef* ResolvedOpening = nullptr;
    for (const auto& Connection : Layout.Connections)
    {
        if (Connection.First.RoomInstanceId == From.SlotId && Connection.Second.RoomInstanceId == Toward)
        {
            ResolvedOpening = &Connection.First;
        }
        else if (Connection.Second.RoomInstanceId == From.SlotId && Connection.First.RoomInstanceId == Toward)
        {
            ResolvedOpening = &Connection.Second;
        }
        if (ResolvedOpening)
        {
            break;
        }
    }
    const auto* Template = Catalog.Templates.FindByPredicate([&From](const auto& Entry)
    {
        return Entry.TemplateId == From.TemplateId;
    });
    const auto* Opening = Template && ResolvedOpening ? Template->Openings.FindByPredicate([ResolvedOpening](const auto& Entry)
    {
        return Entry.OpeningId == ResolvedOpening->OpeningId;
    }) : nullptr;
    return Opening && GirlSavior::RoomConnection::TryResolveOpeningGeometry(Template->FootprintInGridSteps,
        From.GridCenter, From.YawQuarterTurns, *Opening, *Catalog.Standard, OutOpening);
}

FInt64Point NormalizePoint(FInt64Point Offset, FIntPoint FirstDirection)
{
    return {Offset.X * FirstDirection.X + Offset.Y * FirstDirection.Y,
        -Offset.X * FirstDirection.Y + Offset.Y * FirstDirection.X};
}

bool TryDescribePath(const FGirlSaviorResolvedExpeditionLayout& Layout, TConstArrayView<FName> Path, double GridStepCm,
    TFunctionRef<bool(const FGirlSaviorResolvedExpeditionRoom&, FName, FOpeningGeometry&)> ReadPassage,
    FString& OutCourse, FString& OutOpening)
{
    constexpr int32 EarlyRoomCount = 3;
    if (Path.Num() < 2)
    {
        return false;
    }
    const auto FindRoom = [&Layout](FName Id)
    {
        return Layout.Rooms.FindByPredicate([Id](const auto& Room) { return Room.SlotId == Id; });
    };
    const auto* Start = FindRoom(Path[0]);
    FOpeningGeometry FirstPassage;
    if (!Start || !ReadPassage(*Start, Path[1], FirstPassage))
    {
        return false;
    }
    // Saved Step 33/34 signatures count 2 m units. Keep their exact spelling for
    // whole units and preserve the extra half-unit on the 1 m placement grid.
    const auto AppendCoordinate = [&OutCourse, bMeterGrid = GridStepCm == 100.0](int64 Steps)
    {
        if (bMeterGrid && Steps % 2 != 0)
        {
            OutCourse.Appendf(TEXT("%s%lld.5,"), Steps < 0 ? TEXT("-") : TEXT(""), FMath::Abs(Steps) / 2);
        }
        else
        {
            OutCourse.Appendf(TEXT("%lld,"), bMeterGrid ? Steps / 2 : Steps);
        }
    };
    const auto AppendPosition = [&AppendCoordinate, Start, &FirstPassage](FIntPoint Position)
    {
        const FInt64Point Offset(int64(Position.X) - Start->GridCenter.X, int64(Position.Y) - Start->GridCenter.Y);
        const FInt64Point Normalized = NormalizePoint(Offset, FirstPassage.Normal);
        AppendCoordinate(Normalized.X);
        AppendCoordinate(Normalized.Y);
    };
    for (int32 Index = 0; Index < Path.Num(); ++Index)
    {
        const auto* Room = FindRoom(Path[Index]);
        if (!Room)
        {
            return false;
        }
        AppendPosition(Room->GridCenter);
        if (Index + 1 < Path.Num())
        {
            FOpeningGeometry Exit;
            if (!ReadPassage(*Room, Path[Index + 1], Exit))
            {
                return false;
            }
            AppendPosition(Exit.Threshold);
            const FInt64Point Direction = NormalizePoint(FInt64Point(Exit.Normal.X, Exit.Normal.Y), FirstPassage.Normal);
            OutCourse += FString::Printf(TEXT("%lld,%lld"), Direction.X, Direction.Y);
        }
        OutCourse += TEXT("|");
        if (Index + 1 == FMath::Min(EarlyRoomCount, Path.Num()))
        {
            OutOpening = OutCourse;
        }
    }
    return true;
}
}

bool FGirlSaviorExpeditionRouteGeometry::IsValid() const
{
    return IsGeometryTextValid(Course, 4096) && IsGeometryTextValid(Opening, 1024);
}

bool FGirlSaviorGeneratedDepartureGeometry::IsValid() const
{
    return !MissionId.IsNone() && !RegionId.IsNone() && RunId.IsValid() && Geometry.IsValid();
}

bool GirlSavior::ExpeditionAssembly::TryDescribeExpeditionRouteGeometry(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, FGirlSaviorExpeditionRouteGeometry& OutGeometry)
{
    OutGeometry = {};
    const auto* Shape = Catalog.Shapes.FindByPredicate([&Layout](const auto& Entry) { return Entry.ShapeId == Layout.ShapeId; });
    if (!Shape || !Catalog.Standard)
    {
        return false;
    }
    return TryDescribeExpeditionItineraryGeometry(Layout, Shape->PrimaryPath, Shape->AlternatePath, Catalog.Standard->GridStepCm,
        [&Layout, &Catalog](const FGirlSaviorResolvedExpeditionRoom& From, FName Toward, FOpeningGeometry& OutOpening)
        {
            return TryReadPassage(Layout, Catalog, From, Toward, OutOpening);
        }, OutGeometry);
}

bool GirlSavior::ExpeditionAssembly::TryDescribeExpeditionItineraryGeometry(
    const FGirlSaviorResolvedExpeditionLayout& Layout, TConstArrayView<FName> PrimaryPath, TConstArrayView<FName> AlternatePath,
    double GridStepCm,
    TFunctionRef<bool(const FGirlSaviorResolvedExpeditionRoom&, FName, FOpeningGeometry&)> ReadPassage,
    FGirlSaviorExpeditionRouteGeometry& OutGeometry)
{
    OutGeometry = {};
    TArray<FString, TInlineAllocator<2>> Courses;
    TArray<FString, TInlineAllocator<2>> Openings;
    for (const TConstArrayView<FName> Path : {PrimaryPath, AlternatePath})
    {
        if (Path.IsEmpty())
        {
            continue;
        }
        FString Course;
        FString Opening;
        if (!TryDescribePath(Layout, Path, GridStepCm, ReadPassage, Course, Opening))
        {
            return false;
        }
        Courses.AddUnique(MoveTemp(Course));
        Openings.AddUnique(MoveTemp(Opening));
    }
    Courses.Sort();
    Openings.Sort();
    OutGeometry.Course = FString::Join(Courses, TEXT("/"));
    OutGeometry.Opening = FString::Join(Openings, TEXT("/"));
    return OutGeometry.IsValid();
}
