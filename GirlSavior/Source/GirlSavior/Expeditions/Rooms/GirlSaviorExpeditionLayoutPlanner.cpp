#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutPlanner.h"
#include "Encounters/GirlSaviorWavePolicy.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlate.h"

#include "Algo/AllOf.h"
#include "Algo/Count.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyGraph.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Misc/Crc.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
using namespace GirlSavior::ExpeditionSelection;
using namespace GirlSavior::RoomConnection;
using EFailure = EGirlSaviorExpeditionAssemblyFailure;
using EInsert = EGirlSaviorRoomInsert;
using EPuzzleRole = EGirlSaviorExpeditionPuzzleRole;

constexpr int32 MaxAttempts = 8;
constexpr int32 MaxPlacementsPerAttempt = 256;
constexpr double MediumRoomHalfSpanCm = 900.0;

struct FSlotEnd
{
    FName ConnectionId;
    FName NeighborId;
    FIntPoint Normal;
    EInsert Kind;
    bool bConditionalPuzzleGate = false;
};

struct FOpenEnd
{
    FName OpeningId;
    FGirlSaviorRoomOpeningGeometry Geometry;
    bool bAllowsArch = false;
    bool bAllowsGate = false;
};

struct FCandidate
{
    FGirlSaviorResolvedExpeditionRoom Room;
    FGirlSaviorExpeditionRoomVariant Content;
    FIntPoint WorldFootprint;
    TMap<FName, FOpenEnd> Ends;
    TArray<FName> WallOpenings;
    TArray<FName> PursuingThreatIds;
    TOptional<FGirlSaviorResolvedExpeditionPuzzle> Puzzle;
};

struct FSlotCandidates
{
    const FGirlSaviorExpeditionAssemblySlot* Slot;
    TArray<FSlotEnd> Ends;
    FGirlSaviorExpeditionRoomSlot Eligibility;
    TArray<FCandidate> Candidates;
    bool bReservesPuzzle = false;
};

bool MatchesOpeningSet(TConstArrayView<FGirlSaviorRoomOpeningSet> Sets, TConstArrayView<FName> Active)
{
    return Sets.ContainsByPredicate([Active](const auto& Set)
    {
        return Set.OpeningIds.Num() == Active.Num()
            && TSet<FName>(Set.OpeningIds).Num() == Active.Num()
            && Algo::AllOf(Active, [&Set](FName Id) { return Set.OpeningIds.Contains(Id); });
    });
}

bool TryReadSlotEnds(const FGirlSaviorExpeditionAssemblyShape& Shape, const FGirlSaviorExpeditionAssemblySlot& Slot,
    bool bHasPocket, TArray<FSlotEnd>& OutEnds)
{
    TSet<FIntPoint> Directions;
    for (const auto& Link : Shape.Links)
    {
        if (!bHasPocket && (Shape.IsPocketSlot(Link.FirstSlotId) || Shape.IsPocketSlot(Link.SecondSlotId)))
        {
            continue;
        }
        if (Slot.SlotId != Link.FirstSlotId && Slot.SlotId != Link.SecondSlotId)
        {
            continue;
        }
        const FName NeighborId = Slot.SlotId == Link.FirstSlotId ? Link.SecondSlotId : Link.FirstSlotId;
        const auto* Neighbor = Shape.Slots.FindByPredicate([NeighborId](const auto& Other) { return Other.SlotId == NeighborId; });
        if (!Neighbor)
        {
            return false;
        }
        const FIntPoint Normal(FMath::Sign(int64(Neighbor->GridCenter.X) - Slot.GridCenter.X),
            FMath::Sign(int64(Neighbor->GridCenter.Y) - Slot.GridCenter.Y));
        if (FMath::Abs(Normal.X) + FMath::Abs(Normal.Y) != 1 || Directions.Contains(Normal))
        {
            return false;
        }
        Directions.Add(Normal);
        const bool bConditionalPuzzleGate = Link.ConnectionId == Slot.PuzzleGateConnectionId
            || Link.ConnectionId == Neighbor->PuzzleGateConnectionId;
        OutEnds.Add({ Link.ConnectionId, NeighborId, Normal, Link.InsertKind, bConditionalPuzzleGate });
    }
    return !OutEnds.IsEmpty();
}

TSet<FName> ReadThreatsBeforeSlot(const FGirlSaviorExpeditionAssemblyShape& Shape, FName SlotId,
    const FGirlSaviorExpeditionEligibilityFacts& Initial)
{
    if (SlotId == Shape.PocketSlotId)
    {
        if (const auto* Link = Shape.Links.FindByPredicate([SlotId](const auto& Entry)
            { return Entry.FirstSlotId == SlotId || Entry.SecondSlotId == SlotId; }))
        {
            SlotId = Link->FirstSlotId == SlotId ? Link->SecondSlotId : Link->FirstSlotId;
        }
    }
    TArray<TSet<FName>> LessonsByPath;
    for (const auto* Path : { &Shape.PrimaryPath, &Shape.AlternatePath })
    {
        const int32 SlotIndex = Path->IndexOfByKey(SlotId);
        if (SlotIndex == INDEX_NONE)
        {
            continue;
        }
        auto& PathLessons = LessonsByPath.AddDefaulted_GetRef();
        for (int32 Index = 0; Index < SlotIndex; ++Index)
        {
            const auto* Slot = Shape.Slots.FindByPredicate([&](const auto& Candidate) { return Candidate.SlotId == (*Path)[Index]; });
            if (Slot && !Slot->TeachingThreatId.IsNone())
            {
                PathLessons.Add(Slot->TeachingThreatId);
            }
        }
    }
    return ResolveGuaranteedExpeditionThreats(Initial.KnownThreatIds, LessonsByPath);
}

FGirlSaviorExpeditionRoomVariant ProjectVariant(FName TemplateId, const FGirlSaviorExpeditionAssemblyVariant& Variant)
{
    FGirlSaviorExpeditionRoomVariant Content;
    Content.TemplateId = TemplateId;
    Content.VariantId = Variant.VariantId;
    Content.FamilyId = Variant.FamilyId;
    Content.Type = Variant.Type;
    Content.Tier = Variant.Tier;
    Content.AllowedSlotRoles = TSet<FName>(Variant.AllowedSlotRoles);
    Content.RequiredKnownThreatIds = TSet<FName>(Variant.RequiredKnownThreatIds);
    Content.RequiredUnlockIds = TSet<FName>(Variant.RequiredUnlockIds);
    if (Variant.bLimitsIncomingPursuit)
    {
        Content.AllowedPursuitThreatIds = TSet<FName>(Variant.AllowedIncomingPursuitIds);
    }
    Content.UsableApproachCount = Variant.UsableApproaches;
    Content.MinimumUsableApproaches = Variant.MinimumUsableApproaches;
    Content.bHeavy = Variant.bHeavy;
    Content.bMissionTarget = Variant.bMissionTarget;
    Content.bBoss = Variant.bBoss;
    Content.bContainsExtraElite = Variant.bContainsExtraElite;
    Content.PuzzleRole = Variant.PuzzleRole;
    Content.bContainsTrap = Variant.bContainsTrap;
    Content.bHasSafeTrapBypass = Variant.bHasSafeTrapBypass;
    Content.ActiveTrapAreaCount = Variant.ActiveTrapAreaCount;
    return Content;
}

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

void AddProfilePursuitRoles(const UGirlSaviorWaveProfile& Profile,
    const FGirlSaviorExpeditionTypeTuning& Tuning, TArray<FName>& OutRoles)
{
    const auto AddEnemy = [&OutRoles](EGirlSaviorEnemyRole Enemy)
    {
        OutRoles.AddUnique(FName(StaticEnum<EGirlSaviorEnemyRole>()->GetNameStringByValue(static_cast<int64>(Enemy))));
    };
    for (const auto& Recipe : Profile.Recipes)
    {
        if (!Tuning.AllowsWaveRecipe(Recipe.Roles))
        {
            continue;
        }
        for (auto Enemy : Recipe.Roles)
        {
            AddEnemy(Enemy);
        }
    }
    if (Profile.bHasIntroduction)
    {
        AddEnemy(Profile.IntroductionRole);
    }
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
    Out.PursuingThreatIds = Variant.PursuingThreatIds;
    for (ERole Role : Out.Room.FiniteEncounterRoles)
    {
        Out.PursuingThreatIds.AddUnique(FName(StaticEnum<ERole>()->GetNameStringByValue(static_cast<int64>(Role))));
    }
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

    Out.PursuingThreatIds = Variant.PursuingThreatIds;
    if (ActiveRescueProfile)
    {
        AddProfilePursuitRoles(*ActiveRescueProfile, Tuning, Out.PursuingThreatIds);
    }
    if (Profile)
    {
        AddProfilePursuitRoles(*Profile, Tuning, Out.PursuingThreatIds);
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

bool TryFitOpeningSet(const UGirlSaviorRoomConnectionStandard& Standard, const FSlotCandidates& Focus,
    const FGirlSaviorExpeditionAssemblyTemplate& Template, int32 Yaw, FCandidate& Out)
{
    const auto& Slot = *Focus.Slot;
    Out.WorldFootprint = RotateFootprint(Template.FootprintInGridSteps, Yaw);
    if (Out.WorldFootprint.X > Slot.MaximumFootprint.X || Out.WorldFootprint.Y > Slot.MaximumFootprint.Y)
    {
        return false;
    }
    // Metric shapes place both seam thresholds from the authored slot sizes.
    if (Standard.GridStepCm == 100.0 && Out.WorldFootprint != Slot.MaximumFootprint)
    {
        return false;
    }
    for (const auto& Opening : Template.Openings)
    {
        FGirlSaviorRoomOpeningGeometry Geometry;
        if (!TryResolveOpeningGeometry(Template.FootprintInGridSteps, Slot.GridCenter, Yaw, Opening, Standard, Geometry))
        {
            return false;
        }
        const auto* Active = Focus.Ends.FindByPredicate([&](const auto& End) { return End.Normal == Geometry.Normal; });
        if (!Active)
        {
            if (!Opening.AllowedInserts.Contains(EInsert::Wall))
            {
                return false;
            }
            Out.WallOpenings.Add(Opening.OpeningId);
            continue;
        }
        // The shared live-room manifest requires reciprocal passage at every admitted join.
        const bool bAllowsGate = Opening.AllowedInserts.Contains(EInsert::Gate);
        if (!Opening.bAllowsEntry || !Opening.bAllowsExit
            || (!Opening.AllowedInserts.Contains(Active->Kind) && !(Active->bConditionalPuzzleGate && bAllowsGate)))
        {
            return false;
        }
        Out.Ends.Add(Active->ConnectionId, { Opening.OpeningId, Geometry, Opening.AllowedInserts.Contains(EInsert::Arch), bAllowsGate });
        Out.Room.ActiveOpeningIds.Add(Opening.OpeningId);
    }
    Out.Room.ActiveOpeningIds.Sort(FNameLexicalLess());
    Out.WallOpenings.Sort(FNameLexicalLess());
    return Out.Ends.Num() == Focus.Ends.Num() && MatchesOpeningSet(Template.AllowedActiveOpeningSets, Out.Room.ActiveOpeningIds);
}

bool FitsMediumPuzzleRoom(const FGirlSaviorExpeditionAssemblyVariant& Variant, const UGirlSaviorRoomConnectionStandard& Standard,
    const FCandidate& Candidate, FName GateConnectionId)
{
    constexpr double WallDepthCm = 40.0;
    constexpr double HeroRadiusCm = 34.0;
    constexpr double WalkGapCm = 2.0 * HeroRadiusCm;
    // These are clearance envelopes for the generated graybox props, including both puzzle states.
    const FBox2D ActionBounds(FVector2D(-65.0), FVector2D(65.0));
    const FBox2D CacheBounds(FVector2D(-64.0, -50.0), FVector2D(76.0, 50.0));
    const FBox2D DisplayBounds(FVector2D(-194.0, -41.0), FVector2D(194.0, 97.0));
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

    const FQuat RoomYaw(FVector::UpVector, FMath::DegreesToRadians(90.0 * Candidate.Room.YawQuarterTurns));
    TArray<FBox2D, TInlineAllocator<8>> Props;
    const auto AddEnvelope = [&Props, &Reserved, &RoomYaw]
        (const FTransform& Anchor, const FBox2D& PropLocalBounds, double FloorRelativeHeightCm, bool bRound = false)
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
                const FVector Corner = bRound ? RoomYaw.RotateVector(Anchor.GetLocation()) + LocalOffset
                    : RoomYaw.RotateVector(Anchor.TransformPosition(LocalOffset));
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
    const auto& Anchors = Variant.PuzzleAnchors;
    return AddEnvelope(Anchors.PrimaryAction, ActionBounds, 90.0)
        && AddEnvelope(Anchors.SecondaryAction, ActionBounds, 90.0)
        && AddEnvelope(Anchors.Cache, CacheBounds, 0.0)
        && (bBlocking || (AddEnvelope(Anchors.Display, DisplayBounds, 0.0)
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
        if (!GateEnd || !GateEnd->bAllowsGate)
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

bool PrepareSlots(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionAssemblyShape& Shape,
    const FGirlSaviorExpeditionAssemblyRequest& Request, bool bHasPocket, TArray<FSlotCandidates>& OutSlots, FName& OutFailedSlot)
{
    if (!HasValidExpandedRoomCounts(Shape, bHasPocket))
    {
        return false;
    }
    const auto* Core = Shape.CoreShapeId.IsNone() ? &Shape : Catalog.Shapes.FindByPredicate([&Shape](const auto& Entry)
    {
        return Entry.ShapeId == Shape.CoreShapeId;
    });
    if (!Core)
    {
        return false;
    }
    for (const auto& Slot : Shape.Slots)
    {
        if (bHasPocket || !Shape.IsPocketSlot(Slot.SlotId))
        {
            auto& Focus = OutSlots.AddDefaulted_GetRef();
            Focus.Slot = &Slot;
        }
    }
    OutSlots.Sort([](const auto& A, const auto& B) { return A.Slot->SlotId.LexicalLess(B.Slot->SlotId); });
    for (auto& Focus : OutSlots)
    {
        const auto& Slot = *Focus.Slot;
        if (!TryReadSlotEnds(Shape, Slot, bHasPocket, Focus.Ends))
        {
            OutFailedSlot = Slot.SlotId;
            return false;
        }
        Focus.Eligibility.RoleId = Slot.RoleId;
        Focus.Eligibility.RequiredVariantId = Slot.RequiredVariantId;
        Focus.Eligibility.MaximumTier = ResolveExpeditionContentTier(Request.Budget, Slot.bRiskBranch);
        const auto& Tuning = Request.Budget.GetTypeTuning();
        Focus.Eligibility.ContentCaps = {Tuning.ExtraEliteCap, Tuning.PuzzleCap, Tuning.TrapCap, Tuning.MixedCap};
        Focus.Eligibility.bAllowsHeavyContent = Slot.bAllowsHeavyContent;
        Focus.Eligibility.bAllowsBlockingPuzzle = Slot.bAllowsBlockingPuzzle;
        Focus.Eligibility.bAllowsSidePuzzle = Slot.bAllowsSidePuzzle && Slot.SlotId == Shape.PocketSlotId;
        Focus.bReservesPuzzle = Slot.bRequiresBlockingPuzzle || (!Slot.RequiredVariantId.IsNone()
            && Catalog.Variants.ContainsByPredicate([&Slot](const auto& Variant)
            {
                return Variant.VariantId == Slot.RequiredVariantId && Variant.PuzzleRole != EPuzzleRole::None;
            }));
        Focus.Eligibility.Eligibility.UnlockIds = Request.Eligibility.UnlockIds;
        Focus.Eligibility.Eligibility.KnownThreatIds = ReadThreatsBeforeSlot(*Core, Slot.SlotId, Request.Eligibility);
        for (const auto& Template : Catalog.Templates)
        {
            if (Template.RegionId != Catalog.RegionId)
            {
                continue;
            }
            for (int32 Yaw : TSet<int32>(Template.AllowedYawQuarterTurns))
            {
                FCandidate Base;
                Base.Room.SlotId = Slot.SlotId;
                Base.Room.TemplateId = Template.TemplateId;
                Base.Room.RoleId = Slot.RoleId;
                Base.Room.ObjectiveId = Slot.ObjectiveId;
                Base.Room.GridCenter = Slot.GridCenter;
                Base.Room.YawQuarterTurns = Yaw;
                Base.Room.bRiskBranch = Slot.bRiskBranch;
                if (!TryFitOpeningSet(*Catalog.Standard, Focus, Template, Yaw, Base))
                {
                    continue;
                }
                for (const auto& Variant : Catalog.Variants)
                {
                    if (!Variant.TemplateIds.Contains(Template.TemplateId)
                        || (!Variant.AllowedYawQuarterTurns.IsEmpty() && !Variant.AllowedYawQuarterTurns.Contains(Yaw))
                        || (!Variant.ActiveOpeningSets.IsEmpty() && !MatchesOpeningSet(Variant.ActiveOpeningSets, Base.Room.ActiveOpeningIds)))
                    {
                        continue;
                    }
                    if (Catalog.bUseFiniteEncounters
                        && Variant.bFiniteEncounter != (Slot.bFiniteEncounter && Variant.PuzzleRole == EPuzzleRole::None))
                    {
                        continue;
                    }
                    const auto Content = ProjectVariant(Template.TemplateId, Variant);
                    if (CollectEligibleExpeditionRoomVariants(MakeArrayView(&Content, 1), Focus.Eligibility).IsEmpty())
                    {
                        continue;
                    }
                    auto Candidate = Base;
                    if (TryResolveCandidatePuzzle(Slot, Variant, Template, *Catalog.Standard, Candidate)
                        && (Candidate.Puzzle.IsSet() || (Variant.bFiniteEncounter
                            ? TryResolveFiniteEncounter(Request, Slot, Variant, Variant.WaveProfile.LoadSynchronous(),
                                Focus.Eligibility.Eligibility.KnownThreatIds, Candidate)
                            : ResolveCandidateWave(Request, Slot, Variant, Candidate))))
                    {
                        Candidate.Content = Content;
                        Candidate.Room.VariantId = Variant.VariantId;
                        Candidate.Room.WaveProfile = Variant.WaveProfile.ToSoftObjectPath();
                        Candidate.Room.ActiveRescueWaveProfile = Variant.ActiveRescueWaveProfile.ToSoftObjectPath();
                        Candidate.Room.ClosedGateApproaches = Variant.ClosedGateApproaches;
                        Focus.Candidates.Add(MoveTemp(Candidate));
                    }
                }
            }
        }
        Focus.Candidates.Sort([](const auto& A, const auto& B)
        {
            if (A.Room.TemplateId != B.Room.TemplateId) { return A.Room.TemplateId.LexicalLess(B.Room.TemplateId); }
            if (A.Room.VariantId != B.Room.VariantId) { return A.Room.VariantId.LexicalLess(B.Room.VariantId); }
            return A.Room.YawQuarterTurns < B.Room.YawQuarterTurns;
        });
        if (Focus.Candidates.IsEmpty())
        {
            OutFailedSlot = Slot.SlotId;
            return false;
        }
    }
    return true;
}

bool CanAcceptPursuit(const FCandidate& Destination, const FCandidate& Source)
{
    const auto& Allowed = Destination.Content.AllowedPursuitThreatIds;
    return !Allowed.IsSet() || Algo::AllOf(Source.PursuingThreatIds, [&Allowed](FName Id) { return Allowed->Contains(Id); });
}

bool FitsAssigned(const FSlotCandidates& Focus, const FCandidate& Candidate, const TMap<FName, const FCandidate*>& Assigned)
{
    for (const auto& [SlotId, Other] : Assigned)
    {
        if (SlotId != Focus.Slot->SlotId && FootprintsOverlap(Candidate.Room.GridCenter, Candidate.WorldFootprint,
            Other->Room.GridCenter, Other->WorldFootprint))
        {
            return false;
        }
    }
    for (const auto& End : Focus.Ends)
    {
        const auto* Other = Assigned.FindRef(End.NeighborId);
        if (!Other)
        {
            continue;
        }
        const auto& FirstEnd = Candidate.Ends.FindChecked(End.ConnectionId);
        const auto& SecondEnd = Other->Ends.FindChecked(End.ConnectionId);
        const auto& First = FirstEnd.Geometry;
        const auto& Second = SecondEnd.Geometry;
        const bool bPuzzleGate = (Candidate.Puzzle.IsSet() && Candidate.Puzzle->GateConnectionId == End.ConnectionId)
            || (Other->Puzzle.IsSet() && Other->Puzzle->GateConnectionId == End.ConnectionId);
        const bool bUsesGate = bPuzzleGate || End.Kind == EInsert::Gate;
        if (First.Normal != Second.Normal * -1 || First.Threshold != Second.Threshold
            || (bUsesGate ? (!FirstEnd.bAllowsGate || !SecondEnd.bAllowsGate) : (!FirstEnd.bAllowsArch || !SecondEnd.bAllowsArch))
            || (Candidate.Content.bHeavy && Other->Content.bHeavy)
            || !CanAcceptPursuit(Candidate, *Other) || !CanAcceptPursuit(*Other, Candidate))
        {
            return false;
        }
    }
    return true;
}

void AddContent(const FCandidate& Candidate, FGirlSaviorExpeditionRoomSlot& Slot, TSet<FName>& Used)
{
    if (IsSmallTransitionRole(Candidate.Room.RoleId))
    {
        return;
    }
    const auto Cost = GetExpeditionContentCost(Candidate.Content);
    Slot.UsedContent.ExtraElites += Cost.ExtraElites;
    Slot.UsedContent.Puzzles += Cost.Puzzles;
    Slot.UsedContent.Traps += Cost.Traps;
    Slot.UsedContent.Mixed += Cost.Mixed;
    Used.Add(Candidate.Room.TemplateId);
}

bool IsAdmittedWithFinalNeighbors(const FSlotCandidates& Focus, const FCandidate& Selected,
    const TMap<FName, const FCandidate*>& Assigned)
{
    auto Eligibility = Focus.Eligibility;
    TSet<FName> UsedTemplates;
    for (const auto& [SlotId, Candidate] : Assigned)
    {
        if (SlotId != Focus.Slot->SlotId)
        {
            AddContent(*Candidate, Eligibility, UsedTemplates);
        }
    }
    TArray<FGirlSaviorExpeditionRoomVariant> Options;
    int32 SelectedIndex = INDEX_NONE;
    for (const auto& Candidate : Focus.Candidates)
    {
        if (FitsAssigned(Focus, Candidate, Assigned))
        {
            const int32 Index = Options.Add(Candidate.Content);
            if (&Candidate == &Selected)
            {
                SelectedIndex = Index;
            }
        }
    }
    return CollectEligibleExpeditionRoomVariants(Options, Eligibility).Contains(SelectedIndex);
}

struct FSearch
{
    const TArray<FSlotCandidates>& Slots;
    const FGirlSaviorExpeditionLaunchBudget& Budget;
    FRandomStream Random;
    FGirlSaviorExpeditionAssemblyDiagnostics& Diagnostics;
    TFunctionRef<bool(const TMap<FName, const FCandidate*>&)> ShouldStopAtPlacement;
    TMap<FName, const FCandidate*> Assigned = {};
    int32 Examined = 0;

    bool FindLayout()
    {
        if (Assigned.Num() == Slots.Num())
        {
            return Algo::AllOf(Slots, [this](const auto& Focus)
            {
                return IsAdmittedWithFinalNeighbors(Focus, *Assigned.FindChecked(Focus.Slot->SlotId), Assigned);
            }) && ShouldStopAtPlacement(Assigned);
        }

        const FSlotCandidates* Best = nullptr;
        TArray<const FCandidate*> Available;
        for (const auto& Focus : Slots)
        {
            if (Assigned.Contains(Focus.Slot->SlotId))
            {
                continue;
            }
            TArray<const FCandidate*> Compatible;
            for (const auto& Candidate : Focus.Candidates)
            {
                if (FitsAssigned(Focus, Candidate, Assigned))
                {
                    Compatible.Add(&Candidate);
                }
            }
            if (!Best || (Focus.bReservesPuzzle && !Best->bReservesPuzzle)
                || (Focus.bReservesPuzzle == Best->bReservesPuzzle && Compatible.Num() < Available.Num()))
            {
                Best = &Focus;
                Available = MoveTemp(Compatible);
            }
        }

        FGirlSaviorExpeditionRoomSlot Eligibility = Best->Eligibility;
        TSet<FName> UsedTemplates;
        for (const auto& Entry : Assigned)
        {
            AddContent(*Entry.Value, Eligibility, UsedTemplates);
        }
        FRandomStream TransitionRandom(0);
        FRandomStream& RoomRandom = IsSmallTransitionRole(Best->Slot->RoleId) ? TransitionRandom : Random;
        while (!Available.IsEmpty() && Examined < MaxPlacementsPerAttempt)
        {
            TArray<FGirlSaviorExpeditionRoomVariant> Options;
            Options.Reserve(Available.Num());
            for (const auto* Candidate : Available)
            {
                Options.Add(Candidate->Content);
            }
            const auto Choice = SelectExpeditionRoom(Budget, Options, Eligibility, UsedTemplates, RoomRandom);
            if (!Choice.IsSet())
            {
                break;
            }
            TArray<int32, TInlineAllocator<4>> Poses;
            for (int32 Index = 0; Index < Available.Num(); ++Index)
            {
                const FCandidate& Candidate = *Available[Index];
                if (Candidate.Room.TemplateId == Choice->TemplateId && Candidate.Room.VariantId == Choice->VariantId)
                {
                    Poses.Add(Index);
                }
            }
            const int32 Index = Poses[RoomRandom.RandHelper(Poses.Num())];
            Assigned.Add(Best->Slot->SlotId, Available[Index]);
            Available.RemoveAt(Index);
            ++Examined;
            ++Diagnostics.ExaminedPlacements;
            if (FindLayout())
            {
                return true;
            }
            Assigned.Remove(Best->Slot->SlotId);
            ++Diagnostics.Backtracks;
        }
        if (Diagnostics.SlotId.IsNone())
        {
            Diagnostics.SlotId = Best->Slot->SlotId;
        }
        return false;
    }
};

void RecordPlacements(const FGirlSaviorExpeditionAssemblyShape& Shape, const TArray<FSlotCandidates>& Slots,
    const TMap<FName, const FCandidate*>& Assigned, FGirlSaviorResolvedExpeditionLayout& Out)
{
    for (const auto& Focus : Slots)
    {
        const auto& Candidate = *Assigned.FindChecked(Focus.Slot->SlotId);
        Out.Rooms.Add(Candidate.Room);
        if (Candidate.Puzzle.IsSet())
        {
            Out.Puzzle = Candidate.Puzzle;
        }
        for (FName OpeningId : Candidate.WallOpenings)
        {
            Out.WallCaps.Add({ Candidate.Room.SlotId, OpeningId });
        }
    }
    for (const auto& Link : Shape.Links)
    {
        const auto* First = Assigned.FindRef(Link.FirstSlotId);
        const auto* Second = Assigned.FindRef(Link.SecondSlotId);
        if (First && Second)
        {
            const bool bPuzzleGate = Out.Puzzle.IsSet() && Out.Puzzle->GateConnectionId == Link.ConnectionId;
            Out.Connections.Add({ Link.ConnectionId, { Link.FirstSlotId, First->Ends.FindChecked(Link.ConnectionId).OpeningId },
                { Link.SecondSlotId, Second->Ends.FindChecked(Link.ConnectionId).OpeningId },
                bPuzzleGate ? EInsert::Gate : Link.InsertKind,
                bPuzzleGate ? EGirlSaviorExpeditionGatePurpose::Puzzle : Link.GetGatePurpose() });
        }
    }
    Out.Connections.Sort([](const auto& A, const auto& B) { return A.ConnectionId.LexicalLess(B.ConnectionId); });
}

bool MatchesCatalog(const FGirlSaviorExpeditionAssemblyRequest& Request, const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    FGirlSaviorExpeditionAssemblyDiagnostics& Out)
{
    if (Request.MissionId != Catalog.MissionId || Request.ObjectiveId != Catalog.ObjectiveId || Request.Budget.Profile != Catalog.Profile)
    {
        Out.Failure = EFailure::Catalog;
        Out.Reason = TEXT("Request does not match the catalog mission, objective and profile.");
        return false;
    }
    if (Request.Budget.TypeSnapshot.IsSet()
        && (!Request.Budget.TypeSnapshot.IsValid() || Request.Budget.TypeSnapshot.Tuning.Type != Catalog.Profile))
    {
        Out.Failure = EFailure::Catalog;
        Out.Reason = TEXT("The recorded type profile does not match the assembly catalog.");
        return false;
    }
    const auto Errors = Catalog.GetAssemblyMetadataErrors();
    if (!Errors.IsEmpty())
    {
        Out.Failure = EFailure::Catalog;
        Out.Reason = FString::Join(Errors, TEXT("\n"));
        return false;
    }
    return true;
}

template<typename T>
bool ContainsExactRecords(const TArray<T>& Actual, const TArray<T>& Expected)
{
    return Actual.Num() == Expected.Num() && Algo::AllOf(Expected, [&Actual](const T& Item) { return Actual.Contains(Item); });
}
}

namespace
{
int32 GetShortestCatalogPathLength(const UGirlSaviorExpeditionAssemblyCatalog& Catalog)
{
    int32 MinimumPathLength = 12;
    for (const auto& Shape : Catalog.Shapes)
    {
        MinimumPathLength = FMath::Min(MinimumPathLength, Shape.PathLength);
    }
    return MinimumPathLength;
}
}

bool ValidateExpeditionTypeForAssembly(const FGirlSaviorExpeditionTypeSnapshot& TypeSnapshot,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, FString& OutReason)
{
    if (!TypeSnapshot.IsValid() || TypeSnapshot.Tuning.Type != Catalog.Profile || Catalog.Shapes.IsEmpty())
    {
        OutReason = TEXT("The type profile does not match the assembly catalog.");
        return false;
    }

    const auto& Tuning = TypeSnapshot.Tuning;
    const auto MinimumBudget = ResolveExpeditionLaunchBudget(TypeSnapshot, {});
    const auto MaximumBudget = ResolveExpeditionLaunchBudget(TypeSnapshot, {10, 3, 3, 18, 18, 12});
    const int32 CatalogMinimum = GetShortestCatalogPathLength(Catalog);
    const int32 ShortestPath = ResolveExpeditionPathLength(MinimumBudget, CatalogMinimum, Tuning.ShortLengthChance > 0.0 ? -1 : 0);
    const int32 LongestPath = ResolveExpeditionPathLength(MaximumBudget, CatalogMinimum, Tuning.LongLengthThreshold < 1.0 ? 1 : 0);
    if (ShortestPath == 0 || LongestPath == 0)
    {
        OutReason = TEXT("The profile path limit is shorter than the catalog's shortest complete route.");
        return false;
    }
    for (int32 PathLength = ShortestPath; PathLength <= LongestPath; ++PathLength)
    {
        if (!Catalog.Shapes.ContainsByPredicate([PathLength](const auto& Shape) { return Shape.PathLength == PathLength; }))
        {
            OutReason = FString::Printf(TEXT("The profile can choose a path of %d rooms without a catalog shape."), PathLength);
            return false;
        }
    }
    for (const auto& Shape : Catalog.Shapes)
    {
        if (Shape.PathLength < ShortestPath || Shape.PathLength > LongestPath)
        {
            continue;
        }
        int32 MandatoryPuzzleCount = 0;
        for (const auto& Slot : Shape.Slots)
        {
            if (Slot.SlotId == Shape.PocketSlotId)
            {
                continue;
            }
            const auto* Variant = Slot.RequiredVariantId.IsNone() ? nullptr
                : Catalog.Variants.FindByPredicate([&Slot](const auto& Entry) { return Entry.VariantId == Slot.RequiredVariantId; });
            MandatoryPuzzleCount += Slot.bRequiresBlockingPuzzle || (Variant && Variant->PuzzleRole != EGirlSaviorExpeditionPuzzleRole::None);
            if (!Slot.TeachingThreatId.IsNone() && !Tuning.AllowedWaveRoles.ContainsByPredicate([&Slot](EGirlSaviorEnemyRole Role)
                { return FName(StaticEnum<EGirlSaviorEnemyRole>()->GetNameStringByValue(static_cast<int64>(Role))) == Slot.TeachingThreatId; }))
            {
                OutReason = FString::Printf(TEXT("Wave policy forbids the required lesson in slot %s."), *Slot.SlotId.ToString());
                return false;
            }
            if (Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::Rescue
                && (Slot.RoleId == TEXT("RepeatShooter") || Slot.RoleId == TEXT("RepeatCharger")))
            {
                FGirlSaviorExpeditionWaveLimits Limits;
                Limits.BaseTargetCount = Slot.bLateStage ? Tuning.LateWaveTargetCount : Tuning.EarlyWaveTargetCount;
                const auto WeakestWave = ResolveExpeditionWaveSettings(MinimumBudget, Slot.bRiskBranch, Limits);
                if (!Tuning.bAllowMixedWaveRecipes || WeakestWave.MaximumGroupSize < 2)
                {
                    OutReason = FString::Printf(TEXT("Wave limits exclude the required mixed wave in slot %s."), *Slot.SlotId.ToString());
                    return false;
                }
            }
        }
        if (MandatoryPuzzleCount > Tuning.PuzzleCap)
        {
            OutReason = FString::Printf(TEXT("The puzzle cap excludes a required slot in shape %s."), *Shape.ShapeId.ToString());
            return false;
        }
    }
    return true;
}

int32 ResolveRequestedExpeditionPathLength(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionAssemblyRequest& Request)
{
    const auto LengthRandom = MakeExpeditionSelectionStream(Request.Seed, EGirlSaviorExpeditionRandomPurpose::Length);
    return ResolveExpeditionPathLength(Request.Budget, GetShortestCatalogPathLength(Catalog),
        ResolveExpeditionLengthDelta(LengthRandom.GetFraction(), Request.Budget.GetTypeTuning()));
}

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

bool ValidateResolvedExpeditionLayout(const FGirlSaviorResolvedExpeditionLayout& Layout, const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    FGirlSaviorExpeditionAssemblyDiagnostics& OutDiagnostics)
{
    OutDiagnostics = {};
    OutDiagnostics.ShapeId = Layout.ShapeId;
    if (!MatchesCatalog(Layout.Request, Catalog, OutDiagnostics))
    {
        return false;
    }
    const auto* Shape = Catalog.Shapes.FindByPredicate([&](const auto& Candidate) { return Candidate.ShapeId == Layout.ShapeId; });
    const auto Reject = [&OutDiagnostics](FString Reason, FName SlotId = NAME_None)
    {
        OutDiagnostics.Failure = EFailure::ResolvedRecord;
        OutDiagnostics.Reason = MoveTemp(Reason);
        OutDiagnostics.SlotId = SlotId;
        return false;
    };
    const int32 ExpectedAlgorithm = Catalog.bUseFiniteEncounters ? FGirlSaviorResolvedExpeditionLayout::FiniteEncounterAlgorithmRevision : 1;
    if (!Shape || Layout.CatalogRevision != Catalog.Revision || Layout.AlgorithmRevision != ExpectedAlgorithm
        || Layout.GridStepCm != Catalog.Standard->GridStepCm || Shape->GetPhysicalPathLength() != Layout.PathLength
        || (Layout.bHasPocket && (Shape->PocketSlotId.IsNone() || !Layout.bPocketRequested)))
    {
        return Reject(TEXT("Layout shape, revision or grid is incompatible with the current catalog."));
    }
    TArray<FSlotCandidates> Slots;
    FName FailedSlot;
    if (!PrepareSlots(Catalog, *Shape, Layout.Request, Layout.bHasPocket, Slots, FailedSlot)
        || Layout.Rooms.Num() != Slots.Num() || Layout.SecondBranchRoomCount != Slots.Num() - Layout.PathLength - int32(Layout.bHasPocket))
    {
        return Reject(TEXT("Resolved layout has an invalid placement count or unavailable slot."), FailedSlot);
    }

    TMap<FName, const FCandidate*> Assigned;
    for (const auto& Focus : Slots)
    {
        const FName SlotId = Focus.Slot->SlotId;
        const auto* Room = Layout.Rooms.FindByPredicate([SlotId](const auto& Row) { return Row.SlotId == SlotId; });
        const auto* Candidate = Room ? Focus.Candidates.FindByPredicate([Room](const auto& Option) { return Option.Room == *Room; }) : nullptr;
        if (!Candidate || !FitsAssigned(Focus, *Candidate, Assigned))
        {
            return Reject(TEXT("Resolved module, variant, transform, settings or neighbor is incompatible."), SlotId);
        }
        Assigned.Add(SlotId, Candidate);
    }
    for (const auto& Focus : Slots)
    {
        const FName SlotId = Focus.Slot->SlotId;
        if (!IsAdmittedWithFinalNeighbors(Focus, *Assigned.FindChecked(SlotId), Assigned))
        {
            return Reject(TEXT("Resolved room exceeds a cap or no longer has the applicable eligible tier."), SlotId);
        }
    }
    FGirlSaviorResolvedExpeditionLayout Expected;
    RecordPlacements(*Shape, Slots, Assigned, Expected);
    if (!ContainsExactRecords(Layout.Connections, Expected.Connections) || !ContainsExactRecords(Layout.WallCaps, Expected.WallCaps))
    {
        return Reject(TEXT("Connection pairs, shared gate or wall caps do not match the admitted placements."));
    }
    if (Layout.Puzzle.IsSet() && Expected.Puzzle.IsSet())
    {
        // The launch validates stable input IDs and the exact reward after admitting the placement.
        Expected.Puzzle->InputOrder = Layout.Puzzle->InputOrder;
        Expected.Puzzle->Awards = Layout.Puzzle->Awards;
    }
    if (Layout.Puzzle != Expected.Puzzle)
    {
        return Reject(TEXT("Puzzle definition or binding does not match the admitted placement."));
    }
    return true;
}
}
