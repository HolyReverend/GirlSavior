struct FCompactCardRoomCounts
{
    int32 PathRooms;
    int32 GatheringMapRooms;
    int32 GatheringCoreLegRooms;
};

// Keep the supported ordinary card lengths. Module footprints are selected separately.
constexpr FCompactCardRoomCounts CompactCardRoomCounts[] = {
    {14, 15, 1},
    {15, 17, 1},
    {17, 20, 2},
    {18, 21, 2},
};

const FCompactCardRoomCounts& GetCompactCardRoomCounts(int32 RequestedPathLength)
{
    return CompactCardRoomCounts[RequestedPathLength - 9];
}
