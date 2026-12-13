bool TryBuildCompactRuntimeExpedition(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionAssemblyRequest& Request, int32 RequestedPathLength,
    const FGirlSaviorExpeditionRouteGeometry* PreviousGeometry, FGirlSaviorRuntimeExpeditionPlan& OutPlan,
    FGirlSaviorRuntimeExpeditionContent& OutContent, TOptional<FGirlSaviorResolvedExpeditionPuzzle>& OutPuzzle,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics)
{
    OutPlan = {};
    OutContent = {};
    OutPuzzle.Reset();
    OutDiagnostics = {};
    const auto* Card = FindRuntimeCard(Catalog);
    FContent BaseContent;
    if (!Card || !IsCompactLength(Card->Mode, RequestedPathLength) || !TryInitializeContent(Catalog, *Card, BaseContent))
    {
        return RejectRuntimeExpedition(OutDiagnostics, EFailure::Profile, TEXT("The compact profile has no trusted catalog or requested length"), Catalog.MissionId);
    }
    const bool bLiora = Card->Mode == EMode::HeroineRescue;
    const bool bRequestPocket = bLiora && RequestedPathLength == 11
        && GirlSavior::ExpeditionSelection::MakeExpeditionSelectionStream(Request.Seed,
            EGirlSaviorExpeditionRandomPurpose::Pocket).GetFraction()
            < GirlSavior::ExpeditionSelection::ResolveExpeditionPocketChance(Request.Budget);
    const bool bPreferSmallerPassage = GirlSavior::ExpeditionSelection::MakeExpeditionSelectionStream(Request.Seed,
        EGirlSaviorExpeditionRandomPurpose::PassageFootprint).GetFraction() < 0.5;
    const bool PassageCandidates[] = {bPreferSmallerPassage, !bPreferSmallerPassage};
    const ECompactPocket PocketOrder[] = {ECompactPocket::Puzzle, ECompactPocket::Quiet, ECompactPocket::None};
    for (const auto Pocket : MakeArrayView(PocketOrder).Right(bRequestPocket ? UE_ARRAY_COUNT(PocketOrder) : 1))
    {
        for (const bool bTrySmallerPassage : PassageCandidates)
        {
            const FTableRecipe Recipe = bLiora ? MakeLioraRecipe(RequestedPathLength, Pocket, bTrySmallerPassage)
                : Card->Mode == EMode::Reconnaissance ? MakeReconRecipe(RequestedPathLength, bTrySmallerPassage)
                : MakeStandardRecipe(*Card, RequestedPathLength, bTrySmallerPassage);
            FContent Content = BaseContent;
            BuildContentModules(Catalog, Request, Recipe, Content);
            FGirlSaviorRuntimeExpeditionRequest PlanningRequest;
            PlanningRequest.RegionId = Catalog.RegionId;
            PlanningRequest.Assembly = Request;
            PlanningRequest.Profile = Recipe.Profile;
            if (PreviousGeometry)
            {
                PlanningRequest.PreviousGeometry = *PreviousGeometry;
            }
            for (int32 FitAttempt = 0; FitAttempt < 2; ++FitAttempt)
            {
                PlanningRequest.MaximumAttempts = FitAttempt == 0 ? 6 : 2;
                if (FitAttempt == 1)
                {
                    Content.ReservedPassageDirections = Recipe.ReserveDirections;
                }
                else if (Card->Mode == EMode::Hunt)
                {
                    const auto& Suffix = Recipe.Profile.Suffix;
                    Content.ReservedPassageDirections.FindOrAdd(Suffix[Suffix.Num() - 2].RoomId)
                        .Add(Suffix.Last().RoomId, FIntPoint(0, 1));
                }
                FGirlSaviorRuntimeExpeditionPlan Plan;
                FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
                const bool bBuilt = TryBuildRuntimeExpeditionPlan(PlanningRequest, Content, Plan, Diagnostics);
                OutDiagnostics.Attempts += Diagnostics.Attempts;
                OutDiagnostics.ExaminedPlacements += Diagnostics.ExaminedPlacements;
                if (!bBuilt)
                {
                    OutDiagnostics.Failure = Diagnostics.Failure;
                    OutDiagnostics.SubjectId = Diagnostics.SubjectId;
                    OutDiagnostics.Reason = MoveTemp(Diagnostics.Reason);
                    continue;
                }
                if (!HasSmallReturnModules(Plan, Content))
                {
                    RejectRuntimeExpedition(OutDiagnostics, EFailure::Dependency, TEXT("The compact route needs both 12 m return modules"));
                    continue;
                }
                if (!TryProjectPuzzle(Catalog, Recipe, Plan, OutPuzzle))
                {
                    RejectRuntimeExpedition(OutDiagnostics, EFailure::Dependency, TEXT("The selected compact puzzle failed anchor admission"));
                    continue;
                }
                OutDiagnostics.Failure = EFailure::None;
                OutDiagnostics.SubjectId = NAME_None;
                OutDiagnostics.Reason.Reset();
                OutDiagnostics.Geometry = MoveTemp(Diagnostics.Geometry);
                OutDiagnostics.bLimitedVariety = Diagnostics.bLimitedVariety;
                OutPlan = MoveTemp(Plan);
                OutContent = MoveTemp(Content);
                return true;
            }
        }
    }
    return false;
}
