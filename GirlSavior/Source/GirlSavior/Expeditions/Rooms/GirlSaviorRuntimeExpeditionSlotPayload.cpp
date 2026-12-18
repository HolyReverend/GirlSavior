#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"
#include "Expeditions/Rooms/GirlSaviorSlimeLayout.h"
#include "Encounters/GirlSaviorWavePolicy.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlate.h"
#include "Expeditions/Puzzles/RunawayKeyLayout.h"

#include "Algo/AllOf.h"
#include "Algo/Count.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Misc/Crc.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
using namespace GirlSavior::ExpeditionSelection;
using namespace GirlSavior::RoomConnection;
using EInsert = EGirlSaviorRoomInsert;
using EPuzzleRole = EGirlSaviorExpeditionPuzzleRole;

constexpr double MediumRoomHalfSpanCm = 900.0;

struct FOpenEnd
{
    FGirlSaviorRoomOpeningGeometry Geometry;
    bool bAllowsGate = false;
};

struct FCandidate
{
    FGirlSaviorResolvedExpeditionRoom Room;
    TMap<FName, FOpenEnd> Ends;
    TOptional<FGirlSaviorResolvedExpeditionPuzzle> Puzzle;
};

bool UsesOnlyPursuerAnd(const UGirlSaviorWaveProfile& Profile, EGirlSaviorEnemyRole Other)
{
    return Algo::AllOf(Profile.Recipes, [Other](const auto& Recipe)
    {
        return Algo::AllOf(Recipe.Roles, [Other](EGirlSaviorEnemyRole Enemy)
        {
            return Enemy == EGirlSaviorEnemyRole::Pursuer || Enemy == Other;
        });
    });
}

bool TryResolveFiniteEncounter(const FGirlSaviorExpeditionAssemblyRequest& Request,
    const FGirlSaviorExpeditionAssemblySlot& Slot, const FGirlSaviorExpeditionAssemblyVariant& Variant,
    const UGirlSaviorWaveProfile* Profile, const TSet<FName>& KnownThreats, FCandidate& Out)
{
    using ERole = EGirlSaviorEnemyRole;
    if (!Profile || Profile->bHasIntroduction || !Variant.ActiveRescueWaveProfile.IsNull()
        || !Profile->IsConfigurationValid() || Out.Room.ActiveOpeningIds.Num() > 3)
    {
        return false;
    }
    auto Wave = ResolveFiniteEncounterWaveSettings(Request.Budget, Slot.bRiskBranch, Slot.bReinforcedEncounter, Profile->Interval);
    const bool bTrap = GirlSavior::ExpeditionAssembly::IsRuntimeTrapRole(Slot.RoleId);
    const bool bBoulderPair = Slot.RoleId == TEXT("RollingBoulder");
    if (bBoulderPair)
    {
        Wave.TargetCount = 2;
        Wave.RefillThreshold = FMath::Min(Wave.RefillThreshold, Wave.TargetCount - 1);
    }
    else if (bTrap) { Wave.TargetCount = FMath::Clamp(Wave.TargetCount, 3, 4); }
    Wave.MaximumGroupSize = FMath::Min3(Wave.TargetCount, Variant.RoomCapacity, Variant.ApproachCapacity);
    if (Wave.MaximumGroupSize <= 0)
    {
        return false;
    }

    const bool bRepeatShooter = Slot.RoleId == TEXT("RepeatShooter");
    const bool bRepeatCharger = Slot.RoleId == TEXT("RepeatCharger");
    const bool bShooterKnown = KnownThreats.Contains(TEXT("Shooter"));
    const bool bChargerKnown = KnownThreats.Contains(TEXT("Charger"));
    const bool bAllowsBothSpecialists = Slot.bLateStage || Slot.bReinforcedEncounter;
    const auto& Tuning = Request.Budget.GetTypeTuning();
    TArray<TArray<ERole>> EligibleRecipes;
    for (const auto& Entry : Profile->Recipes)
    {
        const auto& Roles = Entry.Roles;
        const int32 Shooters = Algo::Count(Roles, ERole::Shooter);
        const int32 Chargers = Algo::Count(Roles, ERole::Charger);
        if (bTrap && Algo::Count(Roles, ERole::Pursuer) != Roles.Num()) { continue; }
        if (bBoulderPair && Roles.Num() >= Wave.TargetCount)
        {
            const TArray<ERole> Pair = {ERole::Pursuer, ERole::Pursuer};
            if (Tuning.AllowsWaveRecipe(Pair)) { EligibleRecipes.AddUnique(Pair); }
            continue;
        }
        if (Roles.Num() == Wave.TargetCount && Roles.Contains(ERole::Pursuer) && Tuning.AllowsWaveRecipe(Roles)
            && Shooters <= 2 && Chargers <= 1 && (Shooters == 0 || bShooterKnown) && (Chargers == 0 || bChargerKnown)
            && (!bRepeatShooter || (Shooters > 0 && Chargers == 0))
            && (!bRepeatCharger || (Chargers > 0 && Shooters == 0))
            && (bAllowsBothSpecialists || Shooters == 0 || Chargers == 0))
        {
            EligibleRecipes.AddUnique(Roles);
        }
    }
    if (EligibleRecipes.IsEmpty())
    {
        return false;
    }
    EligibleRecipes.Sort([](const auto& First, const auto& Second)
    {
        for (int32 Index = 0; Index < First.Num(); ++Index)
        {
            if (First[Index] != Second[Index])
            {
                return First[Index] < Second[Index];
            }
        }
        return false;
    });
    const auto Random = MakeExpeditionSelectionStream(Request.Seed, EGirlSaviorExpeditionRandomPurpose::EncounterRecipe,
        FCrc::StrCrc32(*Slot.SlotId.ToString()));
    Out.Room.FiniteEncounterRoles = EligibleRecipes[Random.RandHelper(EligibleRecipes.Num())];
    Out.Room.WaveSettings = Wave;
    return true;
}

bool ResolveCandidateWave(const FGirlSaviorExpeditionAssemblyRequest& Request, const FGirlSaviorExpeditionAssemblySlot& Slot,
    const FGirlSaviorExpeditionAssemblyVariant& Variant, FCandidate& Out)
{
    using EEnemy = EGirlSaviorEnemyRole;
    using EWaveMode = EGirlSaviorExpeditionWaveMode;
    FGirlSaviorExpeditionWaveLimits Limits;
    Limits.Mode = Variant.WaveMode;
    Limits.RoomCapacity = Variant.RoomCapacity;
    Limits.ApproachCapacity = Variant.ApproachCapacity;
    const auto* Profile = Variant.WaveProfile.LoadSynchronous();
    const auto* ActiveRescueProfile = Variant.ActiveRescueWaveProfile.LoadSynchronous();
    const auto& Tuning = Request.Budget.GetTypeTuning();
    const auto MatchesType = [&Tuning, &Request](const UGirlSaviorWaveProfile& Wave)
    {
        return !Request.Budget.TypeSnapshot.IsSet()
            || ((!Wave.bHasIntroduction || Tuning.AllowedWaveRoles.Contains(Wave.IntroductionRole))
                && Wave.Recipes.ContainsByPredicate([&Tuning](const auto& Recipe) { return Tuning.AllowsWaveRecipe(Recipe.Roles); }));
    };
    if ((!Variant.ActiveRescueWaveProfile.IsNull() && (!ActiveRescueProfile || !ActiveRescueProfile->IsConfigurationValid()))
        || (!Variant.WaveProfile.IsNull() && (!Profile || !Profile->IsConfigurationValid()))
        || (Profile && !MatchesType(*Profile)) || (ActiveRescueProfile && !MatchesType(*ActiveRescueProfile))
        || (!Profile && (Limits.Mode != EWaveMode::Authored || Variant.Type == EGirlSaviorExpeditionRoomContentType::Ordinary)))
    {
        return false;
    }

    if (Request.Budget.Profile == EGirlSaviorExpeditionSelectionProfile::Rescue)
    {
        struct FLesson
        {
            FName RoleId;
            FName ThreatId;
            EEnemy Enemy;
        };
        static const FLesson Lessons[] = {
            { TEXT("TeachPursuer"), TEXT("Pursuer"), EEnemy::Pursuer },
            { TEXT("TeachShooter"), TEXT("Shooter"), EEnemy::Shooter },
            { TEXT("TeachCharger"), TEXT("Charger"), EEnemy::Charger },
        };
        for (const auto& Lesson : Lessons)
        {
            if (Slot.RoleId == Lesson.RoleId && (!Profile || !Profile->bHasIntroduction
                || Profile->IntroductionRole != Lesson.Enemy || Slot.TeachingThreatId != Lesson.ThreatId
                || Limits.Mode != EWaveMode::Authored || Variant.UsableApproaches < 2 || !UsesOnlyPursuerAnd(*Profile, Lesson.Enemy)))
            {
                return false;
            }
        }
        if (Slot.RoleId == TEXT("RepeatShooter") || Slot.RoleId == TEXT("RepeatCharger"))
        {
            const EEnemy Required = Slot.RoleId == TEXT("RepeatShooter") ? EEnemy::Shooter : EEnemy::Charger;
            if (!Profile || Profile->bHasIntroduction || Limits.Mode != EWaveMode::Ordinary || Variant.UsableApproaches < 2
                || !Profile->Recipes.ContainsByPredicate([Required, &Tuning, &Request](const auto& Recipe)
                {
                    return Recipe.Roles.Contains(Required)
                        && (!Request.Budget.TypeSnapshot.IsSet() || Tuning.AllowsWaveRecipe(Recipe.Roles));
                })
                || !UsesOnlyPursuerAnd(*Profile, Required))
            {
                return false;
            }
        }
        const bool bWaveFreeMerge = !Profile && !ActiveRescueProfile && Out.Room.ActiveOpeningIds.Num() == 3
            && Limits.Mode == EWaveMode::Authored;
        if (Slot.RoleId == TEXT("QuietApproach") && Limits.Mode != EWaveMode::Quiet && !bWaveFreeMerge)
        {
            return false;
        }
        if (Slot.RoleId == TEXT("Start") || Slot.RoleId == TEXT("EarlyExit") || Slot.RoleId == TEXT("Fork")
            || Slot.RoleId == TEXT("QuietApproach") || Slot.RoleId == TEXT("FinalExit"))
        {
            if (Variant.Type != EGirlSaviorExpeditionRoomContentType::Quiet || (Slot.RoleId == TEXT("Start") && Profile))
            {
                return false;
            }
        }
        if (Slot.RoleId == TEXT("RescueArena") && (!Profile || !ActiveRescueProfile || ActiveRescueProfile->bHasIntroduction
            || Variant.ClosedGateApproaches < 1))
        {
            return false;
        }
    }

    if (Profile)
    {
        Limits.BaseTargetCount = Profile->TargetCount;
        Limits.BaseIntervalSeconds = Profile->Interval;
        Limits.BaseRefillThreshold = Profile->RefillThreshold;
    }
    else
    {
        Out.Room.WaveSettings = {};
        return true;
    }
    if (Limits.Mode == EGirlSaviorExpeditionWaveMode::Ordinary)
    {
        Limits.BaseTargetCount = Slot.bLateStage ? Tuning.LateWaveTargetCount : Tuning.EarlyWaveTargetCount;
        Limits.BaseIntervalSeconds = Slot.bLateStage ? Tuning.LateWaveIntervalSeconds : Tuning.EarlyWaveIntervalSeconds;
    }
    Out.Room.WaveSettings = ResolveExpeditionWaveSettings(Request.Budget, Slot.bRiskBranch, Limits);
    if (Request.Budget.TypeSnapshot.IsSet() && Profile)
    {
        const auto* SharedSettings = GetDefault<UGirlSaviorWaveSettings>();
        const int32 AvailablePlaces = FMath::Min3(Out.Room.WaveSettings.TargetCount, Out.Room.WaveSettings.MaximumGroupSize,
            Tuning.MaximumGroupSize);
        const int32 RequiredGroupSize = FMath::Min(Tuning.MinimumGroupSize, AvailablePlaces);
        const TOptional<EEnemy> RequiredRepeatRole = Slot.RoleId == TEXT("RepeatShooter") ? TOptional<EEnemy>(EEnemy::Shooter)
            : (Slot.RoleId == TEXT("RepeatCharger") ? TOptional<EEnemy>(EEnemy::Charger) : TOptional<EEnemy>());
        if (AvailablePlaces <= 0 || !Profile->Recipes.ContainsByPredicate([&](const auto& Recipe)
        {
            if (!Tuning.AllowsWaveRecipe(Recipe.Roles))
            {
                return false;
            }
            const auto Roles = GirlSaviorWavePolicy::SelectRepeatRoles(*SharedSettings, Recipe.Roles, AvailablePlaces, {});
            return Roles.Num() >= RequiredGroupSize && (!RequiredRepeatRole.IsSet() || Roles.Contains(*RequiredRepeatRole));
        }))
        {
            return false;
        }
    }
    return true;
}

bool FitsMediumPuzzleRoom(const FGirlSaviorExpeditionAssemblyVariant& Variant, const UGirlSaviorRoomConnectionStandard& Standard,
    const FCandidate& Candidate, FName GateConnectionId)
{
    constexpr double WallDepthCm = 40.0;
    constexpr double HeroRadiusCm = 34.0;
    constexpr double WalkGapCm = 2.0 * HeroRadiusCm;
    // These are clearance envelopes for the generated graybox props, including both puzzle states.
    const FBox2D ActionBounds(FVector2D(-65.0), FVector2D(65.0));
    const auto& Anchors = Variant.PuzzleAnchors;
    const bool bChoir = Anchors.bKeepWorldOrientation;
    const FBox2D CacheBounds = bChoir ? FBox2D(FVector2D(-90.), FVector2D(183.))
        : FBox2D(FVector2D(-64.0, -50.0), FVector2D(76.0, 50.0));
    // World-space projections include the rear pipes and the right-hand hint pedestal.
    const FBox2D DisplayBounds = !bChoir ? FBox2D(FVector2D(-194., -41.), FVector2D(194., 97.))
        : Variant.Tier == 3 ? FBox2D(FVector2D(-183., -168.), FVector2D(216.))
        : FBox2D(FVector2D(-146.), FVector2D(146.));
    const FBox2D PlateBounds(FVector2D(-82.0), FVector2D(82.0));
    const double ClearHalfWidthCm = Standard.ClearWidthCm * 0.5;
    const bool bBlocking = !GateConnectionId.IsNone();
    const auto* Gate = Candidate.Ends.Find(GateConnectionId);
    if (Candidate.Ends.Num() != (bBlocking ? 2 : 1) || (bBlocking && !Gate))
    {
        return false;
    }

    TArray<FBox2D, TInlineAllocator<4>> Reserved;
    const auto ReservePassage = [&Reserved](FIntPoint Normal, double FromCenterCm, double ToCenterCm, double HalfWidthCm)
    {
        const FVector2D Outward(Normal.X, Normal.Y);
        const FVector2D Lateral(-Normal.Y, Normal.X);
        FBox2D Bounds(ForceInit);
        Bounds += Outward * FromCenterCm - Lateral * HalfWidthCm;
        Bounds += Outward * ToCenterCm + Lateral * HalfWidthCm;
        Reserved.Add(Bounds);
    };
    for (const auto& End : Candidate.Ends)
    {
        const FIntPoint Normal = End.Value.Geometry.Normal;
        if (Gate && End.Key != GateConnectionId && Normal != Gate->Geometry.Normal * -1)
        {
            return false;
        }
        ReservePassage(Normal, MediumRoomHalfSpanCm - Standard.LandingDepthCm, MediumRoomHalfSpanCm, ClearHalfWidthCm);
    }
    if (Gate)
    {
        ReservePassage(Gate->Geometry.Normal, -MediumRoomHalfSpanCm, MediumRoomHalfSpanCm, ClearHalfWidthCm);
        ReservePassage(Gate->Geometry.Normal, MediumRoomHalfSpanCm - Standard.InsertDepthPerSideCm, MediumRoomHalfSpanCm,
            ClearHalfWidthCm + Standard.InsertJambReserveCm);
    }

    const FQuat AnchorRotation = Anchors.ResolveAnchorRotation(
        FQuat(FVector::UpVector, FMath::DegreesToRadians(90.0 * Candidate.Room.YawQuarterTurns)));
    TArray<FBox2D, TInlineAllocator<8>> Props;
    const auto AddEnvelope = [&Props, &Reserved, &AnchorRotation]
        (const FTransform& Anchor, const FBox2D& PropLocalBounds, double FloorRelativeHeightCm, bool bAxisAligned = false)
    {
        if (Anchor.ContainsNaN() || !Anchor.GetRotation().IsNormalized()
            || !Anchor.GetScale3D().Equals(FVector::OneVector)
            || !Anchor.GetUnitAxis(EAxis::Z).Equals(FVector::UpVector)
            || !FMath::IsNearlyEqual(Anchor.GetLocation().Z, FloorRelativeHeightCm, 1.0))
        {
            return false;
        }
        FBox2D Bounds(ForceInit);
        for (const double X : {PropLocalBounds.Min.X, PropLocalBounds.Max.X})
        {
            for (const double Y : {PropLocalBounds.Min.Y, PropLocalBounds.Max.Y})
            {
                const FVector LocalOffset(X, Y, 0.0);
                const FVector Corner = bAxisAligned ? AnchorRotation.RotateVector(Anchor.GetLocation()) + LocalOffset
                    : AnchorRotation.RotateVector(Anchor.TransformPosition(LocalOffset));
                Bounds += FVector2D(Corner.X, Corner.Y);
            }
        }
        const double InteriorHalfSpanCm = MediumRoomHalfSpanCm - WallDepthCm - HeroRadiusCm;
        const FBox2D WalkEnvelope(Bounds.Min - FVector2D(WalkGapCm), Bounds.Max + FVector2D(WalkGapCm));
        if (Bounds.Min.GetMin() < -InteriorHalfSpanCm || Bounds.Max.GetMax() > InteriorHalfSpanCm
            || Reserved.ContainsByPredicate([&Bounds](const FBox2D& Space) { return Bounds.Intersect(Space); })
            || Props.ContainsByPredicate([&WalkEnvelope](const FBox2D& Prop) { return WalkEnvelope.Intersect(Prop); }))
        {
            return false;
        }
        Props.Add(Bounds);
        return true;
    };
    return AddEnvelope(Anchors.PrimaryAction, ActionBounds, 90.0)
        && AddEnvelope(Anchors.SecondaryAction, ActionBounds, 90.0)
        && AddEnvelope(Anchors.Cache, CacheBounds, 0.0, bChoir)
        && (bBlocking || (AddEnvelope(Anchors.Display, DisplayBounds, 0.0, bChoir)
            && Algo::AllOf(Anchors.Plates, [&](const FTransform& Plate) { return AddEnvelope(Plate, PlateBounds, 0.0, true); })));
}

bool TryResolveCandidatePuzzle(const FGirlSaviorExpeditionAssemblySlot& Slot, const FGirlSaviorExpeditionAssemblyVariant& Variant,
    const FGirlSaviorExpeditionAssemblyTemplate& Module, const UGirlSaviorRoomConnectionStandard& Standard, FCandidate& Out)
{
    if (Variant.PuzzleRole == EPuzzleRole::None)
    {
        return !Slot.bRequiresBlockingPuzzle;
    }
    if ((Slot.bRequiresBlockingPuzzle && Variant.PuzzleRole != EPuzzleRole::Blocking) || !Variant.HasValidPuzzleDefinition())
    {
        return false;
    }
    const auto& Anchors = Variant.PuzzleAnchors;
    const FVector2D HalfRoomCm(Module.FootprintInGridSteps.X * Standard.GridStepCm * 0.5,
        Module.FootprintInGridSteps.Y * Standard.GridStepCm * 0.5);
    const auto IsInsideModule = [HalfRoomCm](const FTransform& Anchor)
    {
        const FVector Center = Anchor.GetLocation();
        return FMath::Abs(Center.X) < HalfRoomCm.X && FMath::Abs(Center.Y) < HalfRoomCm.Y;
    };
    if (!IsInsideModule(Anchors.PrimaryAction) || !IsInsideModule(Anchors.SecondaryAction) || !IsInsideModule(Anchors.Cache))
    {
        return false;
    }
    FName GateConnectionId;
    if (Variant.PuzzleRole == EPuzzleRole::Blocking)
    {
        const auto* GateEnd = Out.Ends.Find(Slot.PuzzleGateConnectionId);
        if (!GateEnd || !GateEnd->bAllowsGate
            || (Variant.FamilyId == GirlSavior::RunawayKey::FamilyId
                && (Out.Room.YawQuarterTurns != 0 || GateEnd->Geometry.Normal != FIntPoint(1, 0))))
        {
            return false;
        }
        GateConnectionId = Slot.PuzzleGateConnectionId;
    }
    else
    {
        if (!IsInsideModule(Anchors.Display) || !Algo::AllOf(Anchors.Plates, IsInsideModule))
        {
            return false;
        }
        for (int32 Index = 1; Index < Anchors.Plates.Num(); ++Index)
        {
            for (int32 Previous = 0; Previous < Index; ++Previous)
            {
                if (AGirlSaviorMusicalPlate::DoFootprintsOverlap(
                    Anchors.Plates[Index].GetLocation(), Anchors.Plates[Previous].GetLocation()))
                {
                    return false;
                }
            }
        }
    }

    // The existing 24 m catalogs retain their original admission rules on replay.
    if (HalfRoomCm == FVector2D(MediumRoomHalfSpanCm) && !FitsMediumPuzzleRoom(Variant, Standard, Out, GateConnectionId))
    {
        return false;
    }

    Out.Puzzle = FGirlSaviorResolvedExpeditionPuzzle{ Slot.SlotId, Variant.PuzzleId, Variant.FamilyId, Variant.VariantId,
        GateConnectionId, Variant.PuzzleCacheId, Variant.PuzzleRole, Variant.Tier, Variant.PuzzleDefinition.ToSoftObjectPath(), {}, {} };
    return true;
}

}

bool TryResolveRuntimeSlotPayload(const FGirlSaviorExpeditionAssemblyRequest& Request,
    const FGirlSaviorExpeditionAssemblySlot& Slot, const FGirlSaviorExpeditionAssemblyVariant& Variant,
    const FGirlSaviorExpeditionAssemblyTemplate& Module, FGirlSaviorResolvedExpeditionRoom& OutRoom)
{
    if (Module.TemplateId.IsNone() || !Variant.TemplateIds.Contains(Module.TemplateId)
        || Variant.bFiniteEncounter != (Slot.bFiniteEncounter && Variant.PuzzleRole == EPuzzleRole::None)
        || Slot.bRequiresBlockingPuzzle != (Variant.PuzzleRole == EPuzzleRole::Blocking))
    {
        return false;
    }

    FGirlSaviorExpeditionRoomSlot Eligibility;
    Eligibility.RoleId = Slot.RoleId;
    Eligibility.RequiredVariantId = Slot.RequiredVariantId;
    Eligibility.MaximumTier = ResolveExpeditionContentTier(Request.Budget, Slot.bRiskBranch);
    const auto& Tuning = Request.Budget.GetTypeTuning();
    Eligibility.ContentCaps = {Tuning.ExtraEliteCap, Tuning.PuzzleCap, Tuning.TrapCap, Tuning.MixedCap};
    if (GirlSavior::ExpeditionAssembly::IsRuntimeTrapRole(Slot.RoleId)) { Eligibility.ContentCaps.Traps = 1; }
    Eligibility.bAllowsHeavyContent = Slot.bAllowsHeavyContent;
    Eligibility.bAllowsBlockingPuzzle = Slot.bAllowsBlockingPuzzle;
    Eligibility.bAllowsSidePuzzle = Slot.bAllowsSidePuzzle;
    Eligibility.Eligibility = Request.Eligibility;

    if (!IsRoomVariantEligible(Variant, Eligibility)) { return false; }

    FCandidate Candidate;
    auto& Room = Candidate.Room;
    Room.SlotId = Slot.SlotId;
    Room.TemplateId = Module.TemplateId;
    Room.VariantId = Variant.VariantId;
    Room.RoleId = Slot.RoleId;
    Room.ObjectiveId = Slot.ObjectiveId;
    Room.bRiskBranch = Slot.bRiskBranch;
    Room.WaveProfile = Variant.WaveProfile.ToSoftObjectPath();
    Room.ActiveRescueWaveProfile = Variant.ActiveRescueWaveProfile.ToSoftObjectPath();
    Room.ClosedGateApproaches = Variant.ClosedGateApproaches;
    if (Module.AllowedActiveOpeningSets.Num() == 1)
    {
        Room.ActiveOpeningIds = Module.AllowedActiveOpeningSets[0].OpeningIds;
    }
    const bool bAdmitted = Variant.PuzzleRole != EPuzzleRole::None ? Variant.HasValidPuzzleDefinition()
        : Variant.bFiniteEncounter
            ? TryResolveFiniteEncounter(Request, Slot, Variant, Variant.WaveProfile.LoadSynchronous(),
                Request.Eligibility.KnownThreatIds, Candidate)
            : ResolveCandidateWave(Request, Slot, Variant, Candidate);
    if (bAdmitted)
    {
        Room.ActiveOpeningIds.Reset();
        OutRoom = MoveTemp(Room);
    }
    return bAdmitted;
}

bool TryResolveRuntimeSlotPuzzle(const UGirlSaviorRoomConnectionStandard& Standard,
    const FGirlSaviorExpeditionAssemblySlot& Slot, const FGirlSaviorExpeditionAssemblyVariant& Variant,
    const FGirlSaviorExpeditionAssemblyTemplate& Module, const FGirlSaviorResolvedExpeditionRoom& Room,
    TConstArrayView<FGirlSaviorResolvedExpeditionConnection> Links, FGirlSaviorResolvedExpeditionPuzzle& OutPuzzle)
{
    FCandidate Candidate;
    Candidate.Room = Room;
    for (const auto& Link : Links)
    {
        const auto* Endpoint = Link.First.RoomInstanceId == Room.SlotId ? &Link.First
            : Link.Second.RoomInstanceId == Room.SlotId ? &Link.Second : nullptr;
        if (!Endpoint)
        {
            continue;
        }
        const auto* Opening = Module.Openings.FindByPredicate([Endpoint](const auto& Entry)
        {
            return Entry.OpeningId == Endpoint->OpeningId;
        });
        FGirlSaviorRoomOpeningGeometry Geometry;
        if (!Opening || !TryResolveOpeningGeometry(Module.FootprintInGridSteps, Room.GridCenter,
            Room.YawQuarterTurns, *Opening, Standard, Geometry))
        {
            return false;
        }
        Candidate.Ends.Add(Link.ConnectionId, {Geometry, Opening->AllowedInserts.Contains(EInsert::Gate)});
    }
    if (!TryResolveCandidatePuzzle(Slot, Variant, Module, Standard, Candidate) || !Candidate.Puzzle.IsSet())
    {
        return false;
    }
    OutPuzzle = MoveTemp(Candidate.Puzzle.GetValue());
    return true;
}

}
