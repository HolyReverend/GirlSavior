bool TryBuildExpeditionLayout(const FGirlSaviorExpeditionAssemblyRequest& Request, const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    FGirlSaviorResolvedExpeditionLayout& OutLayout, FGirlSaviorExpeditionAssemblyDiagnostics& OutDiagnostics)
{
    return TryBuildExpeditionLayout(Request, Catalog, OutLayout, OutDiagnostics, nullptr,
        [](const FGirlSaviorResolvedExpeditionLayout&) { return true; });
}

bool TryBuildExpeditionLayout(const FGirlSaviorExpeditionAssemblyRequest& Request, const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    FGirlSaviorResolvedExpeditionLayout& OutLayout, FGirlSaviorExpeditionAssemblyDiagnostics& OutDiagnostics,
    const FGirlSaviorExpeditionRouteGeometry* PreviousGeometry,
    TFunctionRef<bool(const FGirlSaviorResolvedExpeditionLayout&)> IsAdmissible)
{
    OutLayout = {};
    OutDiagnostics = {};
    if (!MatchesCatalog(Request, Catalog, OutDiagnostics))
    {
        return false;
    }

    const int32 PathLength = ResolveRequestedExpeditionPathLength(Catalog, Request);
    OutDiagnostics.RequestedPathLength = PathLength;
    TArray<const FGirlSaviorExpeditionAssemblyShape*> Shapes;
    for (const auto& Shape : Catalog.Shapes)
    {
        if (Shape.PathLength == PathLength && Shape.bAllowNewDepartures)
        {
            Shapes.Add(&Shape);
        }
    }
    if (Shapes.IsEmpty())
    {
        OutDiagnostics.Failure = EFailure::NoShapeForLength;
        OutDiagnostics.Reason = TEXT("No verified shape for the requested path length.");
        return false;
    }
    Shapes.Sort([](const auto& A, const auto& B) { return A.ShapeId.LexicalLess(B.ShapeId); });
    const auto ShapeRandom = MakeExpeditionSelectionStream(Request.Seed, EGirlSaviorExpeditionRandomPurpose::Shape);
    const int32 FirstShapeIndex = ShapeRandom.RandHelper(Shapes.Num());
    const auto PocketRandom = MakeExpeditionSelectionStream(Request.Seed, EGirlSaviorExpeditionRandomPurpose::Pocket);
    const bool bPocketRequested = Shapes.ContainsByPredicate([](const auto* Shape) { return !Shape->PocketSlotId.IsNone(); })
        && PocketRandom.GetFraction() < ResolveExpeditionPocketChance(Request.Budget);
    enum class ECoursePreference : uint8 { Rejected, Repeated, DifferentCourse, DifferentOpening };
    ECoursePreference BestCoursePreference = ECoursePreference::Rejected;
    const bool bHasPreviousGeometry = PreviousGeometry && PreviousGeometry->IsValid();
    for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
    {
        const auto& Shape = *Shapes[(FirstShapeIndex + Attempt) % Shapes.Num()];
        const bool bHasPocket = bPocketRequested && !Shape.PocketSlotId.IsNone() && Attempt < MaxAttempts / 2;
        ++OutDiagnostics.Attempts;
        OutDiagnostics.ShapeId = Shape.ShapeId;
        OutDiagnostics.SlotId = NAME_None;
        TArray<FSlotCandidates> Slots;
        if (!PrepareSlots(Catalog, Shape, Request, bHasPocket, Slots, OutDiagnostics.SlotId))
        {
            continue;
        }
        const auto ConsiderPlacement = [&](const TMap<FName, const FCandidate*>& Assigned)
        {
            FGirlSaviorResolvedExpeditionLayout Candidate;
            Candidate.CatalogRevision = Catalog.Revision;
            Candidate.AlgorithmRevision = Catalog.bUseFiniteEncounters
                ? FGirlSaviorResolvedExpeditionLayout::FiniteEncounterAlgorithmRevision : 1;
            Candidate.Request = Request;
            Candidate.ShapeId = Shape.ShapeId;
            Candidate.GridStepCm = Catalog.Standard->GridStepCm;
            Candidate.PathLength = Shape.GetPhysicalPathLength();
            Candidate.SecondBranchRoomCount = Slots.Num() - Candidate.PathLength - int32(bHasPocket);
            Candidate.bPocketRequested = bPocketRequested;
            Candidate.bHasPocket = bHasPocket;
            RecordPlacements(Shape, Slots, Assigned, Candidate);
            FGirlSaviorExpeditionAssemblyDiagnostics RecordDiagnostics;
            if (!ValidateResolvedExpeditionLayout(Candidate, Catalog, RecordDiagnostics))
            {
                OutDiagnostics.Failure = RecordDiagnostics.Failure;
                OutDiagnostics.SlotId = RecordDiagnostics.SlotId;
                OutDiagnostics.Reason = MoveTemp(RecordDiagnostics.Reason);
                return false;
            }
            FGirlSaviorExpeditionRouteGeometry Geometry;
            if (!TryDescribeExpeditionRouteGeometry(Candidate, Catalog, Geometry))
            {
                OutDiagnostics.Failure = EFailure::ResolvedRecord;
                OutDiagnostics.Reason = TEXT("Could not read the walkable geometry of the resolved route.");
                return false;
            }
            auto Preference = ECoursePreference::DifferentOpening;
            if (bHasPreviousGeometry)
            {
                if (Geometry.Course == PreviousGeometry->Course)
                {
                    Preference = ECoursePreference::Repeated;
                }
                else if (Geometry.Opening == PreviousGeometry->Opening)
                {
                    Preference = ECoursePreference::DifferentCourse;
                }
            }
            if (Preference <= BestCoursePreference)
            {
                return false;
            }
            if (!IsAdmissible(Candidate))
            {
                OutDiagnostics.Failure = EFailure::ResolvedRecord;
                OutDiagnostics.Reason = TEXT("Resolved route did not pass launch preflight.");
                return false;
            }
            BestCoursePreference = Preference;
            OutLayout = MoveTemp(Candidate);
            OutDiagnostics.Geometry = MoveTemp(Geometry);
            return Preference == ECoursePreference::DifferentOpening;
        };
        FSearch Search{ Slots, Request.Budget,
            MakeExpeditionSelectionStream(Request.Seed, EGirlSaviorExpeditionRandomPurpose::Layout, Attempt), OutDiagnostics,
            ConsiderPlacement };
        if (Search.FindLayout())
        {
            break;
        }
        if (Search.Examined >= MaxPlacementsPerAttempt)
        {
            OutDiagnostics.Failure = EFailure::AttemptLimit;
        }
    }
    if (BestCoursePreference != ECoursePreference::Rejected)
    {
        OutDiagnostics.Failure = EFailure::None;
        OutDiagnostics.ShapeId = OutLayout.ShapeId;
        OutDiagnostics.SlotId = NAME_None;
        OutDiagnostics.Reason.Reset();
        OutDiagnostics.bLimitedVariety = BestCoursePreference == ECoursePreference::Repeated;
        return true;
    }
    if (OutDiagnostics.Failure == EFailure::None)
    {
        OutDiagnostics.Failure = EFailure::NoCompatiblePlacement;
    }
    if (OutDiagnostics.Reason.IsEmpty())
    {
        OutDiagnostics.Reason = TEXT("No complete legal layout within the attempt and placement limits.");
    }
    return false;
}
