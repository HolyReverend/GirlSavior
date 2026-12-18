// Inspect the frozen layout independently of the materializer's live path tests.
bool CheckVisitTopology(const FGirlSaviorExpeditionCheckpoint& Point, const FGirlSaviorCampaignVisits* Book = nullptr)
{
    const auto& Route = Point.Route;
    const auto& Plan = Route.Runtime;
    const auto HasEdge = [&Route](FName A, FName B)
    {
        return Route.Connections.ContainsByPredicate([A, B](const auto& Edge)
        {
            return Edge.InsertKind != EGirlSaviorRoomInsert::Wall
                && ((Edge.First.RoomInstanceId == A && Edge.Second.RoomInstanceId == B)
                    || (Edge.First.RoomInstanceId == B && Edge.Second.RoomInstanceId == A));
        });
    };
    // Some eligible profiles have a single trunk plus spurs. A second leg
    // must exist exactly when the committed layout allocates rooms to it.
    if (Plan.PrimaryPath.Num() < 2 || Plan.PrimaryPath.Num() != Route.Assembly.PathLength
        || (Route.Assembly.SecondBranchRoomCount > 0) != !Plan.AlternatePath.IsEmpty()) return false;
    TSet<FName> Visited;
    for (const auto* Path : {&Plan.PrimaryPath, &Plan.AlternatePath})
    {
        if (Path->IsEmpty()) continue;
        if (Path->Num() < 2 || (*Path)[0] != Plan.PrimaryPath[0] || Path->Last() != Plan.PrimaryPath.Last())
            return false;
        Visited.Add((*Path)[0]);
        for (int32 Index = 1; Index < Path->Num(); ++Index)
        {
            if (!HasEdge((*Path)[Index-1], (*Path)[Index])) return false;
            Visited.Add((*Path)[Index]);
        }
    }
    for (const auto& Spur : Plan.Spurs)
    {
        FName Parent = Spur.HostRoomId;
        if (Spur.RoomIds.IsEmpty() || !Visited.Contains(Parent)) return false;
        for (const FName Room : Spur.RoomIds)
        {
            if (Visited.Contains(Room) || !HasEdge(Parent, Room)) return false;
            Visited.Add(Room);
            Parent = Room;
        }
    }
    int32 CommonHearths = 0;
    for (const auto& Fire : Point.Campfires)
        CommonHearths += Plan.PrimaryPath.Contains(Fire.RoomId) && Plan.AlternatePath.Contains(Fire.RoomId);
    UE_LOG(LogPassage60, Display, TEXT("PASSAGE62 topology run=%s route=%s seed=%d rooms=%d primary=%d alternate=%d spurs=%d hearths=%d first=%s last=%s caches=%d puzzles=%d"),
        *Point.RunId.ToString(), *(Book ? GirlSavior::Visits::VisitRouteDigest(Point, *Book) : GirlSavior::Visits::RouteDigest(Point)),
        Route.Assembly.Seed, Route.Rooms.Num(),
        Plan.PrimaryPath.Num(), Plan.AlternatePath.Num(), Plan.Spurs.Num(), CommonHearths,
        *Plan.PrimaryPath[0].ToString(), *Plan.PrimaryPath.Last().ToString(), Point.Loot.Caches.Num(), Plan.Puzzles.Num());
    if (Visited.Num() != Route.Rooms.Num()
        || Route.Rooms.ContainsByPredicate([&Visited](const auto& Room) { return !Visited.Contains(Room.RoomId); }))
        return false;
    return !FParse::Param(FCommandLine::Get(), TEXT("Passage62Long"))
        || (Route.Rooms.Num() == 50 && Plan.Spurs.Num() == 4 && CommonHearths == 2);
}

bool PublishSpurCheckpoint(UWorld& World, FGirlSaviorExpeditionCheckpoint Point)
{
    const auto& Spurs = Point.Route.Runtime.Spurs;
    if (Spurs.IsEmpty() || Spurs.Last().RoomIds.IsEmpty()) return false;
    const FName Destination = Spurs.Last().RoomIds.Last();
    auto* Room = Point.Route.Rooms.FindByPredicate([Destination](const auto& Row) { return Row.RoomId == Destination; });
    const auto* Link = Point.Route.Connections.FindByPredicate([Destination](const auto& Edge)
    {
        return Edge.InsertKind == EGirlSaviorRoomInsert::Arch
            && (Edge.First.RoomInstanceId == Destination || Edge.Second.RoomInstanceId == Destination);
    });
    if (!Room || !Link) return false;
    Room->bVisited = Room->bEntryCheckpointHandled = true;
    const auto& Receiver = Link->First.RoomInstanceId == Destination ? Link->First : Link->Second;
    const FName Key(*FString::Printf(TEXT("%s.Entry.%s"), *Destination.ToString(), *Receiver.OpeningId.ToString()));
    Point.Trigger = EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry;
    Point.OperationId = FGuid::NewGuid();
    Point.Marker = {Destination, Key, Key, Link->ConnectionId, Receiver.OpeningId};
    FText Error;
    const auto Result = World.GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>()
        ->TryCommitCheckpoint(World, Point, Error);
    UE_LOG(LogPassage60, Display, TEXT("PASSAGE62 spur=%s result=%d detail=%s"), *Key.ToString(), int32(Result), *Error.ToString());
    return Result == EGirlSaviorCampaignCommitResult::Applied;
}
