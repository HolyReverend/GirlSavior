static bool TryPrepareGeneratedExpeditionLaunch(UGirlSaviorExpeditionAssemblyCatalog* Catalog,
    const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed, FGirlSaviorExpeditionLaunch& Launch, FText& OutError,
    bool bRequireRuntimeTablePlan = false
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    , FGuid ReplayRunId = {}, EGirlSaviorGeneratedLaunchFault Fault = EGirlSaviorGeneratedLaunchFault::None,
    bool bUsePuzzleCatalog = false, bool bRaisePuzzleBudget = false, FName SmallRoomComparisonShapeId = NAME_None
#endif
)
{
    const double PreflightStartSeconds = FPlatformTime::Seconds();
    if (!Catalog || Launch.MissionSpec.MissionId != Launch.MissionId
        || !MatchesGeneratedCatalog(*Catalog, Launch.MissionSpec))
    {
        OutError = LOCTEXT("CatalogUnavailable", "Подбор комнат этой вылазки недоступен.");
        return false;
    }
    const bool bHunt = Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::Hunt;
    const bool bReconnaissance = Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::Reconnaissance;
    if (bRequireRuntimeTablePlan && !IsSupportedRuntimeTableCatalog(*Catalog, Launch.MissionSpec.Mode))
    {
        OutError = LOCTEXT("RuntimeTableCatalogUnavailable", "Эта карточка не поддерживает построение нового маршрута.");
        return false;
    }
    const bool bUseCompactRuntime = bRequireRuntimeTablePlan || IsSupportedCompactRuntimeCatalog(*Catalog, Launch.MissionSpec);
    if (bHunt && (!Launch.TypeSnapshot.IsValid() || Launch.TypeSnapshot.Tuning.Type != Catalog->Profile
            || (!bRequireRuntimeTablePlan && !HasSupportedHuntCatalogContent(*Catalog))))
    {
        OutError = LOCTEXT("InvalidHuntAssembly", "Каталог охоты не подтверждает обязательную арену и ворота.");
        return false;
    }
    if (bReconnaissance && (!Launch.TypeSnapshot.IsValid() || Launch.TypeSnapshot.Tuning.Type != Catalog->Profile))
    {
        OutError = LOCTEXT("InvalidReconnaissanceType", "Профиль разведки недоступен.");
        return false;
    }
    auto Record = MakeShared<FGirlSaviorExpeditionLayoutRecord>();
    Record->RunId = Launch.RunId;
    Record->Catalog = FSoftObjectPath(Catalog);
    Record->Destination = Catalog->DestinationMap.ToSoftObjectPath();
    const auto* GateFallbackVariant = Catalog->Variants.FindByPredicate([Catalog](const auto& Variant)
    {
        return Variant.VariantId == Catalog->BlockingPuzzleFallbackVariantId
            && Variant.PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Blocking;
    });

    FGirlSaviorExpeditionAssemblyRequest Request;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (!ReplayRunId.IsValid())
#endif
    {
        FGirlSaviorExpeditionProgressInputs Progress;
        if (!GirlSavior::ExpeditionSelection::TryCaptureExpeditionProgress(
            VerifiedCampaignState, Launch.PermanentBuild.ExperienceRules, Progress))
        {
            OutError = LOCTEXT("CatalogUnavailable", "Подбор комнат этой вылазки недоступен.");
            return false;
        }
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
        if (bRaisePuzzleBudget)
        {
            Progress.HeroLevel = FMath::Max(Progress.HeroLevel, 7);
        }
#endif
        Request.MissionId = Launch.MissionId;
        Request.ObjectiveId = Catalog->ObjectiveId;
        Request.Seed = Seed;
        FString TypeReason;
        if (bRequireRuntimeTablePlan && (!Launch.TypeSnapshot.IsValid() || Launch.TypeSnapshot.Tuning.Type != Catalog->Profile))
        {
            OutError = LOCTEXT("RuntimeTableTypeMismatch", "Профиль типа вылазки недоступен.");
            return false;
        }
        if (!bRequireRuntimeTablePlan && Launch.TypeSnapshot.IsSet()
            && !ValidateExpeditionTypeForAssembly(Launch.TypeSnapshot, *Catalog, TypeReason))
        {
            UE_LOG(LogGirlSaviorGeneratedExpedition, Warning, TEXT("Type profile rejected mission=%s profile=%s revision=%d: %s"),
                *Launch.MissionId.ToString(), *Launch.TypeSnapshot.ProfileId.ToString(), Launch.TypeSnapshot.Revision, *TypeReason);
            if (Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering
                && Launch.TypeSnapshot.IsValid() && Launch.TypeSnapshot.Tuning.Type == Catalog->Profile)
            {
                return TryUseGatheringFallback(*Catalog, Launch, Seed, 0, TypeReason,
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
                    Fault != EGirlSaviorGeneratedLaunchFault::RejectPreflight
                        && Fault != EGirlSaviorGeneratedLaunchFault::ImpossibleGeometryWithoutFallback,
#else
                    true,
#endif
                    OutError);
            }
            if (Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch
                && Launch.TypeSnapshot.IsValid() && Launch.TypeSnapshot.Tuning.Type == Catalog->Profile)
            {
                return TryUseWeaponFallback(*Catalog, Launch, Seed, TypeReason,
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
                    Fault != EGirlSaviorGeneratedLaunchFault::RejectPreflight
                        && Fault != EGirlSaviorGeneratedLaunchFault::ImpossibleGeometryWithoutFallback,
#else
                    true,
#endif
                    OutError);
            }
            if (bReconnaissance)
            {
                return TryUseReconnaissanceFallback(*Catalog, Launch, Seed, TypeReason,
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
                    Fault != EGirlSaviorGeneratedLaunchFault::RejectPreflight
                        && Fault != EGirlSaviorGeneratedLaunchFault::ImpossibleGeometryWithoutFallback,
#else
                    true,
#endif
                    OutError);
            }
            OutError = LOCTEXT("AssemblyTypeMismatch", "Профиль типа не подходит для каталога сборки вылазки.");
            return false;
        }
        Request.Budget = Launch.TypeSnapshot.IsSet()
            ? GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Launch.TypeSnapshot, Progress)
            : GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Catalog->Profile, Progress);
        Request.Eligibility.UnlockIds.Append(VerifiedCampaignState.UnlockedWeaponIds);
        if (Catalog->bUseFiniteEncounters && VerifiedCampaignState.CompletedExpeditionTeachingMissionIds.Contains(LioraTeachingMissionId))
        {
            // The authored Liora milestone requires all three introduction groups to have been served.
            Request.Eligibility.KnownThreatIds = { TEXT("Pursuer"), TEXT("Shooter"), TEXT("Charger") };
        }
        if (bUseCompactRuntime)
        {
            using namespace GirlSavior::ExpeditionSelection;
            const auto LengthRandom = MakeExpeditionSelectionStream(Request.Seed, EGirlSaviorExpeditionRandomPurpose::Length);
            const int32 MinimumCoreLength = Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::Rescue ? 11 : 9;
            Record->RequestedPathLength = ResolveExpeditionPathLength(Request.Budget, MinimumCoreLength,
                ResolveExpeditionLengthDelta(LengthRandom.GetFraction(), Request.Budget.GetTypeTuning()));
        }
        else
        {
            Record->RequestedPathLength = ResolveRequestedExpeditionPathLength(*Catalog, Request);
        }
    }
    auto* PlanningCatalog = Catalog;
    bool bRejectPreflight = false;
    bool bForceFallback = false;
    bool bRemoveFallback = false;
    bool bRejectRuntimePlacement = false;
    FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    bRejectPreflight = Fault == EGirlSaviorGeneratedLaunchFault::RejectPreflight;
    bForceFallback = Fault == EGirlSaviorGeneratedLaunchFault::UseFallback;
    bRemoveFallback = Fault == EGirlSaviorGeneratedLaunchFault::ImpossibleGeometryWithoutFallback;
    const bool bImpossibleFixture = Fault == EGirlSaviorGeneratedLaunchFault::ImpossibleGeometry || bRemoveFallback;
    bRejectRuntimePlacement = bImpossibleFixture || Fault == EGirlSaviorGeneratedLaunchFault::MissingShellPackage;
    if (bHunt && (SmallRoomComparisonShapeId == TEXT("Hunt18") || SmallRoomComparisonShapeId == TEXT("Hunt24")))
    {
        SmallRoomComparisonShapeId = FName(*FString::Printf(TEXT("MediumRooms35.Comparison.%s.Path%d"),
            *SmallRoomComparisonShapeId.ToString(), Record->RequestedPathLength));
    }
    if (!SmallRoomComparisonShapeId.IsNone())
    {
        const auto* Comparison = Catalog->Shapes.FindByPredicate([SmallRoomComparisonShapeId](const auto& Shape)
        {
            return Shape.ShapeId == SmallRoomComparisonShapeId && !Shape.bAllowNewDepartures;
        });
        if (!Comparison || Comparison->PathLength != Record->RequestedPathLength)
        {
            OutError = LOCTEXT("SmallRoomComparisonLength", "Для сравнения нужен seed, выбирающий короткий маршрут Лиоры.");
            return false;
        }
        PlanningCatalog = DuplicateObject(Catalog, GetTransientPackage(),
            MakeUniqueObjectName(GetTransientPackage(), Catalog->GetClass(), TEXT("SmallRoomComparisonCatalog")));
        for (auto& Shape : PlanningCatalog->Shapes)
        {
            Shape.bAllowNewDepartures = Shape.ShapeId == SmallRoomComparisonShapeId;
        }
    }
    if (!bRequireRuntimeTablePlan && (bImpossibleFixture || Fault == EGirlSaviorGeneratedLaunchFault::MissingShellPackage))
    {
        // Change only a transient candidate. The fallback and its saved world retain their original identities.
        PlanningCatalog = DuplicateObject(Catalog, GetTransientPackage(),
            MakeUniqueObjectName(GetTransientPackage(), Catalog->GetClass(), TEXT("GeneratedExpeditionFaultCatalog")));
        if (bImpossibleFixture)
        {
            for (auto& Shape : PlanningCatalog->Shapes)
            {
                const FName Start = Shape.PrimaryPath.IsEmpty() ? NAME_None : Shape.PrimaryPath[0];
                for (auto& Slot : Shape.Slots)
                {
                    if (Slot.SlotId == Start)
                    {
                        Slot.GridCenter.X -= 2;
                    }
                }
            }
        }
        else
        {
            PlanningCatalog->DestinationMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(
                TEXT("/Game/Maps/TestMaps/GirlSavior14DMissingPackage.GirlSavior14DMissingPackage")));
        }
    }
    if (ReplayRunId.IsValid())
    {
        FString Reason;
        FGirlSaviorExpeditionLayoutRecord Replay;
        bool bCanReplay = TryImportDevelopmentLayoutRecord(GetDevelopmentLayoutRecordPath(ReplayRunId), Replay, Reason)
            && Replay.RunId == ReplayRunId && Replay.Catalog == Record->Catalog
            && (!bUsePuzzleCatalog || Replay.SchemaVersion >= 2) && Replay.Layout.CatalogRevision == Catalog->Revision
            && MatchesRecordedBudget(*Catalog, Replay.Layout.Request) && MatchesRecordedPathChoice(*Catalog, Replay)
            && (Replay.FallbackReason == FixedWitnessReason
                || Replay.RequestedPathLength == ResolveRequestedExpeditionPathLength(*Catalog, Replay.Layout.Request));
        if (bCanReplay && bReconnaissance)
        {
            bCanReplay = !Replay.bAuthoredFallback && HasSupportedReconnaissanceCatalogContent(*Catalog)
                && HasRecordedLayoutSources(Replay);
        }
        if (bCanReplay && Replay.bAuthoredFallback)
        {
            FGirlSaviorExpeditionLayoutRecord Actual;
            FString ExpectedJson;
            FString ActualJson;
            bCanReplay = TryReadRecordedAuthoredFallback(*Catalog, Replay, Actual, Launch, Reason)
                && TrySerializeLayoutRecord(Actual, ActualJson, Reason) && TrySerializeLayoutRecord(Replay, ExpectedJson, Reason)
                && ActualJson == ExpectedJson;
        }
        else if (bCanReplay)
        {
            bCanReplay = Replay.Destination == Record->Destination && MatchesCanonicalEntry(Replay)
                && TryPrepareRecordedGeneratedSpec(*Catalog, Replay.Layout, Launch, Diagnostics);
        }
        if (!bCanReplay)
        {
            UE_LOG(LogGirlSaviorGeneratedExpedition, Warning, TEXT("Generated replay rejected %s: %s %s"),
                *ReplayRunId.ToString(), *Reason, *Diagnostics.Reason);
            OutError = LOCTEXT("ReplayUnavailable", "Записанный маршрут вылазки недоступен или несовместим.");
            return false;
        }
        Replay.RunId = Launch.RunId;
        Launch.TypeSnapshot = Replay.Layout.Request.Budget.TypeSnapshot;
        *Record = MoveTemp(Replay);
    }
    else
#endif
    {
        auto CatalogErrors = bUseCompactRuntime ? TArray<FString>{} : PlanningCatalog->GetAssemblyValidationErrors();
        if (!bUseCompactRuntime && bReconnaissance && !HasSupportedReconnaissanceCatalogContent(*Catalog))
        {
            CatalogErrors.Add(TEXT("The Reconnaissance catalog does not preserve the ordered landmarks and final gate."));
        }
        const auto* Previous = VerifiedCampaignState.FindLatestGeneratedDeparture(Launch.MissionId, Catalog->RegionId);
        const auto PrepareCandidate = [&Catalog](FGirlSaviorExpeditionLayoutRecord& CandidateRecord,
            FGirlSaviorExpeditionLaunch& CandidateLaunch)
        {
            return ReadEntry(CandidateRecord.Layout, CandidateRecord)
                && PreparePuzzleSpec(CandidateRecord.Layout, CandidateLaunch, false)
                && PrepareGeneratedSpec(*Catalog, CandidateRecord.Layout, CandidateLaunch);
        };
        const auto IsAdmissible = [&PrepareCandidate, &Record, &Launch](const FGirlSaviorResolvedExpeditionLayout& Layout)
        {
            auto CandidateRecord = *Record;
            CandidateRecord.Layout = Layout;
            auto CandidateLaunch = Launch;
            return PrepareCandidate(CandidateRecord, CandidateLaunch);
        };
        bool bPrepared = false;
        if (!bRejectPreflight && !bForceFallback && CatalogErrors.IsEmpty())
        {
            if (bUseCompactRuntime)
            {
                auto Plan = MakeShared<FGirlSaviorRuntimeExpeditionPlan>();
                auto Content = MakeShared<FGirlSaviorRuntimeExpeditionContent>();
                TOptional<FGirlSaviorResolvedExpeditionPuzzle> Puzzle;
                FGirlSaviorRuntimeExpeditionDiagnostics RuntimeDiagnostics;
                const auto* PreviousGeometry = Previous ? &Previous->Geometry : nullptr;
                if (!bRejectRuntimePlacement && TryBuildCompactRuntimeExpedition(*Catalog, Request, Record->RequestedPathLength,
                    PreviousGeometry, *Plan, *Content, Puzzle, RuntimeDiagnostics))
                {
                    auto Candidate = Launch;
                    auto Projected = *Record;
                    Projected.Layout = Plan->Layout;
                    Projected.Layout.Puzzle = MoveTemp(Puzzle);
                    if (ReadEntry(Projected.Layout, Projected) && PreparePuzzleSpec(Projected.Layout, Candidate, false)
                        && PrepareGeneratedSpec(*Catalog, Projected.Layout, Candidate, &Plan.Get()))
                    {
                        Projected.RuntimePlan = MoveTemp(Plan);
                        Projected.RuntimeContent = MoveTemp(Content);
                        Launch = MoveTemp(Candidate);
                        *Record = MoveTemp(Projected);
                        bPrepared = true;
                    }
                    else
                    {
                        RuntimeDiagnostics.Reason = TEXT("The admitted compact route could not bind the entry and mission actors.");
                    }
                }
                Diagnostics.Attempts = RuntimeDiagnostics.Attempts;
                Diagnostics.ExaminedPlacements = RuntimeDiagnostics.ExaminedPlacements;
                Diagnostics.Reason = bRejectRuntimePlacement ? TEXT("Development fixture rejected the compact placement.") : MoveTemp(RuntimeDiagnostics.Reason);
                if (!RuntimeDiagnostics.SubjectId.IsNone())
                {
                    Diagnostics.Reason += FString::Printf(TEXT(" (%s)"), *RuntimeDiagnostics.SubjectId.ToString());
                }
                Diagnostics.Geometry = MoveTemp(RuntimeDiagnostics.Geometry);
                Diagnostics.bLimitedVariety = RuntimeDiagnostics.bLimitedVariety;
                Diagnostics.RequestedPathLength = Record->RequestedPathLength;
            }
            else
            {
                bPrepared = TryBuildExpeditionLayout(Request, *PlanningCatalog, Record->Layout, Diagnostics,
                    Previous ? &Previous->Geometry : nullptr, IsAdmissible) && PrepareCandidate(*Record, Launch);
            }
        }
        if (bPrepared)
        {
            Record->RequestedPathLength = Diagnostics.RequestedPathLength;
            Launch.bRememberGeneratedDeparture = true;
            UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
                TEXT("Generated course run=%s mission=%s region=%s profile=%s profileRevision=%d catalogRevision=%d seed=%d shape=%s attempts=%d limitedVariety=%d previous=%s course=%s"),
                *Launch.RunId.ToString(), *Launch.MissionId.ToString(), *Catalog->RegionId.ToString(),
                *Launch.TypeSnapshot.ProfileId.ToString(), Launch.TypeSnapshot.Revision, Catalog->Revision, Seed,
                *Record->Layout.ShapeId.ToString(), Diagnostics.Attempts, Diagnostics.bLimitedVariety,
                Previous ? *Previous->Geometry.Course : TEXT("<none>"), *Diagnostics.Geometry.Course);
            if (Record->RuntimePlan)
            {
                UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
                    TEXT("Runtime compact departure admitted run=%s mission=%s profile=%s revision=%d primary=%d alternate=%d rooms=%d"),
                    *Launch.RunId.ToString(), *Launch.MissionId.ToString(), *Record->RuntimePlan->ProfileId.ToString(),
                    Record->RuntimePlan->ProfileRevision, Record->RuntimePlan->PrimaryPath.Num(),
                    Record->RuntimePlan->AlternatePath.Num(), Record->Layout.Rooms.Num());
            }
        }
        else
        {
            Launch.AssemblyDependencies.Reset();
            if (bRequireRuntimeTablePlan)
            {
                UE_LOG(LogGirlSaviorGeneratedExpedition, Warning, TEXT("Runtime Table departure rejected mission=%s seed=%d attempts=%d reason=%s"),
                    *Launch.MissionId.ToString(), Seed, Diagnostics.Attempts, *Diagnostics.Reason);
                OutError = LOCTEXT("RuntimeTableAssemblyUnavailable", "Не удалось собрать маршрут вылазки. Попробуйте ещё раз со Стола.");
                return false;
            }
            if (Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering)
            {
                const FString GenerationError = !Diagnostics.Reason.IsEmpty() ? Diagnostics.Reason
                    : CatalogErrors.IsEmpty() ? TEXT("Generated placement or required assets unavailable.")
                    : FString::Join(CatalogErrors, TEXT(" "));
                return TryUseGatheringFallback(*Catalog, Launch, Seed, Diagnostics.Attempts, GenerationError,
                    !bRejectPreflight && !bRemoveFallback, OutError);
            }
            if (Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch)
            {
                const FString GenerationError = !Diagnostics.Reason.IsEmpty() ? Diagnostics.Reason
                    : CatalogErrors.IsEmpty() ? TEXT("Generated placement or required assets unavailable.")
                    : FString::Join(CatalogErrors, TEXT(" "));
                return TryUseWeaponFallback(*Catalog, Launch, Seed, GenerationError, !bRejectPreflight && !bRemoveFallback, OutError);
            }
            if (bHunt)
            {
                const FString GenerationError = !Diagnostics.Reason.IsEmpty() ? Diagnostics.Reason
                    : CatalogErrors.IsEmpty() ? TEXT("Generated placement or required assets unavailable.")
                    : FString::Join(CatalogErrors, TEXT(" "));
                return TryUseHuntFallback(*Catalog, Launch, Seed, GenerationError, !bRejectPreflight && !bRemoveFallback, OutError);
            }
            if (bReconnaissance)
            {
                const FString GenerationError = !Diagnostics.Reason.IsEmpty() ? Diagnostics.Reason
                    : CatalogErrors.IsEmpty() ? TEXT("Generated placement or required assets unavailable.")
                    : FString::Join(CatalogErrors, TEXT(" "));
                return TryUseReconnaissanceFallback(*Catalog, Launch, Seed, GenerationError, !bRejectPreflight && !bRemoveFallback, OutError);
            }
            Launch.MissionSpec.FixedPuzzleId = NAME_None;
            Launch.MissionSpec.FixedPuzzleAwards.Reset();
            Launch.MissionSpec.FixedPlatesDefinition = nullptr;
            Launch.MissionSpec.DestinationMap = Launch.ExpeditionMap;
            Record->FallbackReason = bForceFallback ? TEXT("Development fixture requested authored fallback.") : Diagnostics.Reason;
            if (Record->FallbackReason.IsEmpty())
            {
                Record->FallbackReason = CatalogErrors.IsEmpty() ? TEXT("Generated placement or required assets unavailable.")
                    : FString::Join(CatalogErrors, TEXT(" "));
            }
            const auto* FallbackCatalog = Catalog;
            if (bRemoveFallback)
            {
                PlanningCatalog->FallbackDefinition.Reset();
                FallbackCatalog = PlanningCatalog;
            }
            const bool bRequiresGate = bUseCompactRuntime ? Record->RequestedPathLength == 12
                : RequiresGateForLength(*Catalog, Record->RequestedPathLength);
            const auto* RequiredWitness = bRequiresGate && !bRemoveFallback
                ? Catalog->BlockingPuzzleFallbackDefinition.LoadSynchronous() : nullptr;
            FString Reason;
            const bool bCanReadFallbackPath = !bUseCompactRuntime || (Catalog->Shapes.ContainsByPredicate([&Record](const auto& Shape)
                { return Shape.PathLength == Record->RequestedPathLength; })
                && RequiresGateForLength(*Catalog, Record->RequestedPathLength) == bRequiresGate);
            if (!bCanReadFallbackPath)
            {
                Reason = TEXT("The authored fallback has no compatible path for legacy checkpoint replay.");
            }
            if (bRejectPreflight
                || !bCanReadFallbackPath
                || (bRequiresGate && (!RequiredWitness || !GateFallbackVariant))
                || !ReadVerifiedAuthoredFallback(*FallbackCatalog, Launch.MissionSpec, Request, *Record, Reason,
                    RequiredWitness, bRequiresGate ? GateFallbackVariant : nullptr)
                || (bUseCompactRuntime && !MatchesRecordedPathChoice(*Catalog, *Record))
                || !PreparePuzzleSpec(Record->Layout, Launch, false))
            {
                UE_LOG(LogGirlSaviorGeneratedExpedition, Warning, TEXT("Preflight rejected mission=%s seed=%d shape=%s slot=%s attempts=%d reason=%s fallback=%s"),
                    *Launch.MissionId.ToString(), Seed, *Diagnostics.ShapeId.ToString(), *Diagnostics.SlotId.ToString(), Diagnostics.Attempts,
                    *Record->FallbackReason, *Reason);
                OutError = LOCTEXT("AssemblyUnavailable", "Не удалось собрать маршрут вылазки. Попробуйте ещё раз со Стола.");
                return false;
            }
            if (RequiredWitness)
            {
                Launch.MissionSpec.Rooms = RequiredWitness->Rooms;
                Launch.MissionSpec.DestinationMap = Launch.ExpeditionMap = RequiredWitness->DestinationMap;
            }
        }
    }
    Launch.AssemblyCatalog = Catalog;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (Fault == EGirlSaviorGeneratedLaunchFault::FailReadiness)
    {
        Launch.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::Fail;
    }
    else if (Fault == EGirlSaviorGeneratedLaunchFault::TimeoutReadiness)
    {
        Launch.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::RemainPending;
    }
    else if (Fault == EGirlSaviorGeneratedLaunchFault::MissingGateRegistration)
    {
        Launch.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::RemoveGeneratedGate;
    }
#endif
    Launch.AssemblyRecord = MoveTemp(Record);
    UE_LOG(LogGirlSaviorGeneratedExpedition, Display,
        TEXT("Assembly prepared run=%s seed=%d length=%d rooms=%d fallback=%d catalog=%s coreLength=%d examinedPlacements=%d preflightMs=%.3f reason=%s"),
        *Launch.RunId.ToString(), Launch.AssemblyRecord->Layout.Request.Seed, Launch.AssemblyRecord->Layout.PathLength,
        Launch.AssemblyRecord->Layout.Rooms.Num(), Launch.AssemblyRecord->bAuthoredFallback,
        *Launch.AssemblyRecord->Catalog.ToString(), Launch.AssemblyRecord->RequestedPathLength, Diagnostics.ExaminedPlacements,
        (FPlatformTime::Seconds() - PreflightStartSeconds) * 1000.0, *Launch.AssemblyRecord->FallbackReason);
    return true;
}

bool TryPrepareGeneratedExpeditionLaunch(const TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog>& Catalog,
    const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed, FGirlSaviorExpeditionLaunch& Launch, FText& OutError)
{
    if (!IsSupportedGeneratedCatalogPath(Launch.MissionSpec, Catalog.ToSoftObjectPath()))
    {
        OutError = LOCTEXT("CatalogNotRegistered", "Карта вылазки не поддерживает выбранный каталог комнат.");
        return false;
    }
    return TryPrepareGeneratedExpeditionLaunch(Catalog.LoadSynchronous(), VerifiedCampaignState, Seed, Launch, OutError);
}

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
bool TryPrepareCompactRuntimeExpeditionLaunchForTests(const TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog>& Catalog,
    const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed, EGirlSaviorGeneratedLaunchFault Fault,
    FGirlSaviorExpeditionLaunch& Launch, FText& OutError)
{
    auto* Loaded = IsSupportedGeneratedCatalogPath(Launch.MissionSpec, Catalog.ToSoftObjectPath()) ? Catalog.LoadSynchronous() : nullptr;
    if (!Loaded || !IsSupportedCompactRuntimeCatalog(*Loaded, Launch.MissionSpec))
    {
        OutError = LOCTEXT("CompactFixtureUnavailable", "Эта карточка не поддерживает тест компактного маршрута.");
        return false;
    }
    return TryPrepareGeneratedExpeditionLaunch(Loaded, VerifiedCampaignState, Seed, Launch, OutError, false, {}, Fault);
}

bool TryPrepareGeneratedExpeditionLaunch(const FGirlSaviorCampaignState& VerifiedCampaignState, int32 Seed,
    FGuid ReplayRunId, EGirlSaviorGeneratedLaunchFault Fault, FGirlSaviorExpeditionLaunch& Launch, FText& OutError,
    bool bUsePuzzleCatalog, bool bRaisePuzzleBudget, FName SmallRoomComparisonShapeId)
{
    const bool bHunt = IsSupportedHuntSpec(Launch.MissionSpec);
    const bool bUseMediumRoomCatalog = (bHunt && !SmallRoomComparisonShapeId.IsNone())
        || SmallRoomComparisonShapeId == TEXT("MediumRooms35.Comparison.EastArcLargeJunctions")
        || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorMediumRooms"));
    const TCHAR* SelectedCatalogPath = bUseMediumRoomCatalog ? (bHunt ? HuntMediumRoomCatalogPath : LioraMediumRoomCatalogPath)
        : !SmallRoomComparisonShapeId.IsNone() ? SmallRoomCatalogPath
        : IsSupportedReconnaissanceSpec(Launch.MissionSpec) ? ReconnaissanceCatalogPath
        : bHunt ? HuntCatalogPath : bUsePuzzleCatalog ? PuzzleCatalogPath : CatalogPath;
    return TryPrepareGeneratedExpeditionLaunch(
        LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr, SelectedCatalogPath),
        VerifiedCampaignState, Seed, Launch, OutError, false, ReplayRunId, Fault, bUsePuzzleCatalog, bRaisePuzzleBudget,
        SmallRoomComparisonShapeId);
}
#endif