#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Algo/Reverse.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyGraph.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutPlanner.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "UObject/StrongObjectPtr.h"

using namespace GirlSavior::ExpeditionAssembly;
using namespace GirlSavior::ExpeditionSelection;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorAcceptanceConditionalDraw, "GirlSavior.ExpeditionRoomSelection.Acceptance.ConditionalDraw",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FGirlSaviorAcceptanceSeedSweep, "GirlSavior.ExpeditionRoomSelection.Acceptance.SeedSweep",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorAcceptanceRestrictedCatalogs, "GirlSavior.ExpeditionRoomSelection.Acceptance.RestrictedCatalogs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorAcceptancePurchasedRanksReplay, "GirlSavior.ExpeditionRoomSelection.Acceptance.PurchasedRanksReplay",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
using EAcceptanceProfile = EGirlSaviorExpeditionSelectionProfile;
using EAcceptanceContent = EGirlSaviorExpeditionRoomContentType;
using EAcceptanceInsert = EGirlSaviorRoomInsert;

constexpr int32 AcceptanceSeedCount = 1024;
constexpr int32 AcceptanceAttempts = 8;
constexpr int32 AcceptancePlacementsPerAttempt = 256;
const FName AcceptanceFreeRole(TEXT("Variable"));
const FName AcceptancePocketRole(TEXT("Pocket"));
const FName AcceptanceFixtureTemplate(TEXT("Acceptance.Square"));

struct FAcceptanceProfileCase
{
    const TCHAR* Label;
    const TCHAR* Target;
    EAcceptanceProfile Profile;
    double Multiplier;
    int32 BasePathLengths[3];
};

const FAcceptanceProfileCase AcceptanceProfiles[] = {
    { TEXT("ResourceGathering"), TEXT("Fixture.ResourceCache"), EAcceptanceProfile::ResourceGathering, 1.00, {9, 9, 10} },
    { TEXT("Reconnaissance"), TEXT("Fixture.SecondLandmark"), EAcceptanceProfile::Reconnaissance, 1.25, {10, 10, 11} },
    { TEXT("Hunt"), TEXT("Fixture.HuntTarget"), EAcceptanceProfile::Hunt, 1.50, {10, 10, 11} },
    { TEXT("WeaponSearch"), TEXT("Fixture.WeaponFind"), EAcceptanceProfile::WeaponSearch, 1.75, {11, 11, 12} },
    { TEXT("Rescue"), TEXT("Liora"), EAcceptanceProfile::Rescue, 2.00, {11, 11, 12} },
};

struct FAcceptanceProgressCase
{
    const TCHAR* Label;
    FGirlSaviorExpeditionProgressInputs Inputs;
    double Fraction;
};

const FAcceptanceProgressCase AcceptanceProgress[] = {
    { TEXT("Fresh"), {}, 0.0 },
    { TEXT("Worked"), {5, 2, 1, 6, 4, 4}, 11.0 / 30.0 },
    { TEXT("Maximum"), {10, 3, 3, 18, 18, 12}, 1.0 },
};

const UGirlSaviorExpeditionAssemblyCatalog* LoadAcceptanceRescueCatalog()
{
    return LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLiora.DA_ExpeditionAssembly_RescueLiora"));
}

FGirlSaviorExpeditionAssemblyTemplate MakeAcceptanceTemplate(const UGirlSaviorRoomConnectionStandard& Standard)
{
    FGirlSaviorExpeditionAssemblyTemplate Template;
    Template.TemplateId = AcceptanceFixtureTemplate;
    Template.RegionId = TEXT("FixtureRegion");
    Template.FootprintInGridSteps = FIntPoint(12, 12);
    Template.AllowedYawQuarterTurns = {0};
    const FName OpeningIds[] = {TEXT("East"), TEXT("North"), TEXT("West"), TEXT("South")};
    for (int32 Side = 0; Side < UE_ARRAY_COUNT(OpeningIds); ++Side)
    {
        auto& Opening = Template.Openings.AddDefaulted_GetRef();
        Opening.OpeningId = OpeningIds[Side];
        Opening.FormatId = Standard.FormatId;
        Opening.Side = static_cast<EGirlSaviorRoomSide>(Side);
        Opening.AllowedInserts = {EAcceptanceInsert::Arch, EAcceptanceInsert::Gate, EAcceptanceInsert::Wall};
        const FRotator Inward(0.0, 90.0 * (Side + 2), 0.0);
        const double MarkerDepthCm = (Standard.InsertDepthPerSideCm + Standard.LandingDepthCm) * 0.5;
        const double MarkerDistanceCm = 6.0 * Standard.GridStepCm - MarkerDepthCm;
        Opening.EntryTransformLocal = FTransform(Inward, -MarkerDistanceCm * Inward.Vector() + FVector(0.0, 0.0, 88.0));
    }
    Template.AllowedActiveOpeningSets = {
        {{TEXT("East")}}, {{TEXT("West")}}, {{TEXT("South")}},
        {{TEXT("East"), TEXT("West")}}, {{TEXT("East"), TEXT("West"), TEXT("North")}},
    };
    return Template;
}

UGirlSaviorExpeditionAssemblyCatalog* MakeAcceptanceCatalog(const FAcceptanceProfileCase& ProfileCase,
    const FSoftObjectPath& OrdinaryProfile)
{
    auto* Catalog = NewObject<UGirlSaviorExpeditionAssemblyCatalog>();
    Catalog->MissionId = FName(ProfileCase.Label);
    Catalog->ObjectiveId = FName(ProfileCase.Target);
    Catalog->Profile = ProfileCase.Profile;
    Catalog->RegionId = TEXT("FixtureRegion");
    Catalog->Standard = NewObject<UGirlSaviorRoomConnectionStandard>(Catalog);
    Catalog->Templates.Add(MakeAcceptanceTemplate(*Catalog->Standard));
    auto Alternative = Catalog->Templates[0];
    Alternative.TemplateId = TEXT("Acceptance.SquareAlternative");
    Catalog->Templates.Add(MoveTemp(Alternative));

    auto& Reserved = Catalog->Variants.AddDefaulted_GetRef();
    Reserved.VariantId = TEXT("Fixture.Reserved");
    Reserved.FamilyId = Reserved.VariantId;
    Reserved.TemplateIds = {AcceptanceFixtureTemplate};
    Reserved.AllowedSlotRoles = {TEXT("Start"), TEXT("EarlyExit"), TEXT("FinalExit"), TEXT("ReconLandmark"),
        TEXT("ResourceCache"), TEXT("WeaponFind"), AcceptancePocketRole};
    const FName ReservedVariantId = Reserved.VariantId;

    const TCHAR* TypeNames[] = {TEXT("Quiet"), TEXT("Ordinary"), TEXT("Elite"), TEXT("Puzzle"), TEXT("Trap"),
        TEXT("Mixed"), TEXT("ResourceEvent")};
    for (int32 TypeIndex = 0; TypeIndex < UE_ARRAY_COUNT(TypeNames); ++TypeIndex)
    {
        const auto ContentType = static_cast<EAcceptanceContent>(TypeIndex);
        const bool bTiered = ContentType == EAcceptanceContent::Elite || ContentType == EAcceptanceContent::Puzzle
            || ContentType == EAcceptanceContent::Trap || ContentType == EAcceptanceContent::Mixed;
        for (int32 Tier = 1; Tier <= (bTiered ? 3 : 1); ++Tier)
        {
            if (ContentType == EAcceptanceContent::Puzzle && Tier == 2)
            {
                continue;
            }
            auto& Variant = Catalog->Variants.AddDefaulted_GetRef();
            Variant.FamilyId = FName(TypeNames[TypeIndex]);
            Variant.VariantId = FName(*FString::Printf(TEXT("Fixture.%s.%d"), TypeNames[TypeIndex], Tier));
            Variant.Type = ContentType;
            Variant.Tier = Tier;
            Variant.TemplateIds = {AcceptanceFixtureTemplate, Catalog->Templates[1].TemplateId};
            Variant.AllowedSlotRoles = {AcceptanceFreeRole};
            if (ContentType == EAcceptanceContent::Ordinary)
            {
                Variant.WaveProfile = TSoftObjectPtr<UGirlSaviorWaveProfile>(OrdinaryProfile);
                Variant.WaveMode = EGirlSaviorExpeditionWaveMode::Ordinary;
                Variant.UsableApproaches = 2;
            }
            if (ContentType == EAcceptanceContent::Puzzle)
            {
                Variant.PuzzleRole = EGirlSaviorExpeditionPuzzleRole::Side;
                Variant.AllowedSlotRoles = {AcceptancePocketRole};
                Variant.PuzzleId = TEXT("Fixture.MusicalPlates");
                Variant.PuzzleCacheId = TEXT("Fixture.MusicalPlates.Cache");
                Variant.PuzzleDefinition = TSoftObjectPtr<UDataAsset>(FSoftObjectPath(Tier == 1
                    ? TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_Puzzle_MusicalPlates_I.DA_Puzzle_MusicalPlates_I")
                    : TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_Puzzle_MusicalPlates_III.DA_Puzzle_MusicalPlates_III")));
                auto& Anchors = Variant.PuzzleAnchors;
                Anchors.PrimaryAction = FTransform(FVector(0, -400, 90));
                Anchors.SecondaryAction = FTransform(FVector(225, -400, 90));
                Anchors.Display = FTransform(FVector(0, -485, 0));
                Anchors.Cache = FTransform(FVector(720, 510, 0));
                Anchors.Plates = {FTransform(FVector(-225, -125, 0)), FTransform(FVector(225, -125, 0)),
                    FTransform(FVector(-225, 225, 0)), FTransform(FVector(225, 225, 0))};
            }
            Variant.bHasSafeTrapBypass = ContentType == EAcceptanceContent::Trap;
        }
    }

    if (Catalog->Profile == EAcceptanceProfile::Hunt || Catalog->Profile == EAcceptanceProfile::WeaponSearch)
    {
        const bool bHunt = Catalog->Profile == EAcceptanceProfile::Hunt;
        auto& ObjectiveVariant = Catalog->Variants.AddDefaulted_GetRef();
        ObjectiveVariant.VariantId = TEXT("Fixture.SpecialObjective");
        ObjectiveVariant.FamilyId = ObjectiveVariant.VariantId;
        ObjectiveVariant.TemplateIds = {AcceptanceFixtureTemplate};
        ObjectiveVariant.AllowedSlotRoles = {bHunt ? FName(TEXT("HuntTarget")) : FName(TEXT("RequiredEncounter"))};
        ObjectiveVariant.Type = bHunt ? EAcceptanceContent::Elite : EAcceptanceContent::Ordinary;
        ObjectiveVariant.bMissionTarget = bHunt;
        if (!bHunt)
        {
            ObjectiveVariant.WaveProfile = TSoftObjectPtr<UGirlSaviorWaveProfile>(OrdinaryProfile);
            ObjectiveVariant.UsableApproaches = 2;
            Catalog->RequiredWeaponEncounterIds = {TEXT("Fixture.WeaponEncounterFirst"), TEXT("Fixture.WeaponEncounterSecond")};
        }
    }

    for (int32 Length = 9; Length <= 12; ++Length)
    {
        auto& Shape = Catalog->Shapes.AddDefaulted_GetRef();
        Shape.ShapeId = FName(*FString::Printf(TEXT("Fixture.Length%d"), Length));
        Shape.PathLength = Length;
        for (int32 Index = 0; Index < Length; ++Index)
        {
            auto& Slot = Shape.Slots.AddDefaulted_GetRef();
            Slot.SlotId = FName(*FString::Printf(TEXT("Fixture.Room%02d"), Index));
            Slot.RoleId = AcceptanceFreeRole;
            Slot.GridCenter = FIntPoint(Index * 12, 0);
            Slot.bLateStage = Index >= Length / 2;
            if (Index == 0) { Slot.RoleId = TEXT("Start"); }
            if (Index == 2) { Slot.RoleId = TEXT("EarlyExit"); }
            if (Index == Length - 1) { Slot.RoleId = TEXT("FinalExit"); }
            if (ProfileCase.Profile == EAcceptanceProfile::ResourceGathering && Index == 2)
            {
                Slot.ObjectiveId = TEXT("Fixture.EarlyCache");
            }
            if (ProfileCase.Profile == EAcceptanceProfile::Reconnaissance && Index == 3)
            {
                Slot.RoleId = TEXT("ReconLandmark");
                Slot.ObjectiveId = TEXT("Fixture.FirstLandmark");
            }
            if (ProfileCase.Profile == EAcceptanceProfile::WeaponSearch && (Index == 3 || Index == 4))
            {
                Slot.RoleId = TEXT("RequiredEncounter");
                Slot.ObjectiveId = Catalog->RequiredWeaponEncounterIds[Index - 3];
            }
            if (Index == Length - 2)
            {
                switch (ProfileCase.Profile)
                {
                    case EAcceptanceProfile::ResourceGathering: Slot.RoleId = TEXT("ResourceCache"); break;
                    case EAcceptanceProfile::Reconnaissance: Slot.RoleId = TEXT("ReconLandmark"); break;
                    case EAcceptanceProfile::Hunt: Slot.RoleId = TEXT("HuntTarget"); break;
                    case EAcceptanceProfile::WeaponSearch: Slot.RoleId = TEXT("WeaponFind"); break;
                    default: checkNoEntry(); break;
                }
                Slot.ObjectiveId = Catalog->ObjectiveId;
            }
            if (Slot.RoleId != AcceptanceFreeRole)
            {
                Slot.RequiredVariantId = Slot.RoleId == TEXT("HuntTarget") || Slot.RoleId == TEXT("RequiredEncounter")
                    ? FName(TEXT("Fixture.SpecialObjective")) : ReservedVariantId;
            }
            if (Index > 0)
            {
                const FName LinkId(*FString::Printf(TEXT("Fixture.Link%02d"), Index));
                Shape.Links.Add({LinkId, Shape.PrimaryPath.Last(), Slot.SlotId,
                    Index == Length - 1 ? EAcceptanceInsert::Gate : EAcceptanceInsert::Arch});
            }
            Shape.PrimaryPath.Add(Slot.SlotId);
        }
        auto& Pocket = Shape.Slots.AddDefaulted_GetRef();
        Pocket.SlotId = TEXT("Fixture.Pocket");
        Pocket.RoleId = AcceptancePocketRole;
        Pocket.bAllowsSidePuzzle = true;
        Pocket.GridCenter = FIntPoint(12, 12);
        Shape.PocketSlotId = Pocket.SlotId;
        Shape.Links.Add({TEXT("Fixture.PocketLink"), Shape.PrimaryPath[1], Pocket.SlotId, EAcceptanceInsert::Arch});
    }
    return Catalog;
}

FSoftObjectPath FindAcceptanceOrdinaryWave(const UGirlSaviorExpeditionAssemblyCatalog& Rescue)
{
    const auto* Variant = Rescue.Variants.FindByPredicate([](const auto& Entry)
    {
        return Entry.AllowedSlotRoles.Contains(AcceptanceFreeRole) && Entry.Type == EAcceptanceContent::Ordinary;
    });
    return Variant ? Variant->WaveProfile.ToSoftObjectPath() : FSoftObjectPath();
}

FString DescribeAcceptanceHistogram(const TMap<int32, int32>& Counts)
{
    TArray<int32> Keys;
    Counts.GetKeys(Keys);
    Keys.Sort();
    TArray<FString> Entries;
    for (int32 Key : Keys)
    {
        Entries.Add(FString::Printf(TEXT("%d=%d"), Key, Counts.FindChecked(Key)));
    }
    return FString::Join(Entries, TEXT(","));
}

FGirlSaviorExpeditionRoomVariant ProjectAcceptanceVariant(const FGirlSaviorExpeditionAssemblyVariant& Variant)
{
    FGirlSaviorExpeditionRoomVariant Choice;
    Choice.TemplateId = Variant.TemplateIds[0];
    Choice.VariantId = Variant.VariantId;
    Choice.FamilyId = Variant.FamilyId;
    Choice.Type = Variant.Type;
    Choice.Tier = Variant.Tier;
    Choice.AllowedSlotRoles = TSet<FName>(Variant.AllowedSlotRoles);
    Choice.RequiredKnownThreatIds = TSet<FName>(Variant.RequiredKnownThreatIds);
    Choice.UsableApproachCount = Variant.UsableApproaches;
    Choice.MinimumUsableApproaches = Variant.MinimumUsableApproaches;
    Choice.bMissionTarget = Variant.bMissionTarget;
    Choice.PuzzleRole = Variant.PuzzleRole;
    Choice.bHasSafeTrapBypass = Variant.bHasSafeTrapBypass;
    return Choice;
}

FGirlSaviorResolvedWaveSettings ExpectedAcceptanceLateWave(double Difficulty, bool bRisk)
{
    const double Pressure = FMath::Min(1.0, Difficulty + (bRisk ? 0.1 : 0.0));
    const int32 Target = 6 + FMath::FloorToInt(2.0 * Pressure + 0.5);
    const int32 Tier = Pressure < 1.0 / 3.0 ? 1 : (Pressure < 2.0 / 3.0 ? 2 : 3);
    constexpr double HealthScales[] = {1.0, 1.1, 1.2};
    constexpr double DamageScales[] = {1.0, 1.05, 1.1};
    return {Target, Target - 2, FMath::FloorToInt((5.0 - 1.5 * Pressure) * 2.0 + 0.5) * 0.5,
        Pressure < 0.5 ? 3 : 4, Tier, HealthScales[Tier - 1], DamageScales[Tier - 1]};
}
}

bool FGirlSaviorAcceptanceConditionalDraw::RunTest(const FString& Parameters)
{
    constexpr int32 Samples = 16384;
    FGirlSaviorExpeditionRoomSlot Slot;
    const auto Budget = ResolveExpeditionLaunchBudget(EAcceptanceProfile::ResourceGathering, {});
    FGirlSaviorExpeditionRoomVariant Quiet;
    Quiet.TemplateId = TEXT("Quiet.A");
    Quiet.VariantId = TEXT("Quiet.A.First");
    Quiet.FamilyId = TEXT("Quiet");
    auto Ordinary = Quiet;
    Ordinary.Type = EAcceptanceContent::Ordinary;
    Ordinary.TemplateId = TEXT("Ordinary.A");
    Ordinary.VariantId = TEXT("Ordinary.A.First");
    Ordinary.FamilyId = TEXT("Ordinary");
    Ordinary.UsableApproachCount = 2;
    TArray<FGirlSaviorExpeditionRoomVariant> Options{Quiet, Ordinary};
    TSet<FName> RepeatedTemplates{Quiet.TemplateId};

    for (int32 Control = 0; Control < 4; ++Control)
    {
        if (Control == 1)
        {
            auto ExtraVariant = Quiet;
            ExtraVariant.VariantId = TEXT("Quiet.A.Second");
            Options.Add(MoveTemp(ExtraVariant));
        }
        if (Control == 2)
        {
            auto ExtraTemplate = Quiet;
            ExtraTemplate.TemplateId = TEXT("Quiet.B");
            ExtraTemplate.VariantId = TEXT("Quiet.B.First");
            Options.Add(MoveTemp(ExtraTemplate));
        }
        const TSet<FName> Empty;
        int32 QuietCount = 0;
        int32 QuietTemplateA = 0;
        for (int32 Seed = 0; Seed < Samples; ++Seed)
        {
            auto Random = MakeExpeditionSelectionStream(Seed, EGirlSaviorExpeditionRandomPurpose::Layout);
            const auto Choice = SelectExpeditionRoom(Budget, Options, Slot, Control == 3 ? RepeatedTemplates : Empty, Random);
            if (!Choice || (Choice->Type != EAcceptanceContent::Quiet && Choice->Type != EAcceptanceContent::Ordinary))
            {
                AddError(FString::Printf(TEXT("Conditional draw left Quiet/Ordinary mask at seed %d."), Seed));
                return false;
            }
            QuietCount += Choice->Type == EAcceptanceContent::Quiet;
            QuietTemplateA += Choice->TemplateId == Quiet.TemplateId;
        }
        const double QuietShare = double(QuietCount) / Samples;
        const double TemplateShare = double(QuietTemplateA) / FMath::Max(1, QuietCount);
        TestTrue(TEXT("Quiet and Ordinary shares match conditional 30/66 and 36/66 within two points"),
            FMath::Abs(QuietShare - 30.0 / 66.0) <= 0.02);
        if (Control >= 2)
        {
            TestTrue(TEXT("Same-template variants preserve template weight and repetition applies only to template choice"),
                FMath::Abs(TemplateShare - (Control == 2 ? 0.5 : 0.2)) <= 0.02);
        }
        AddInfo(FString::Printf(TEXT("14D candidate draw control=%d samples=%d quiet=%d ordinary=%d quietTemplateA=%d"),
            Control, Samples, QuietCount, Samples - QuietCount, QuietTemplateA));
    }
    return true;
}

void FGirlSaviorAcceptanceSeedSweep::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
    for (int32 ProfileIndex = 0; ProfileIndex < UE_ARRAY_COUNT(AcceptanceProfiles); ++ProfileIndex)
    {
        for (int32 ProgressIndex = 0; ProgressIndex < UE_ARRAY_COUNT(AcceptanceProgress); ++ProgressIndex)
        {
            OutNames.Add(FString::Printf(TEXT("%s.%s"), AcceptanceProfiles[ProfileIndex].Label, AcceptanceProgress[ProgressIndex].Label));
            OutCommands.Add(FString::Printf(TEXT("%d %d"), ProfileIndex, ProgressIndex));
        }
    }
}

bool FGirlSaviorAcceptanceSeedSweep::RunTest(const FString& Parameters)
{
    TArray<FString> Indices;
    Parameters.ParseIntoArrayWS(Indices);
    if (!TestEqual(TEXT("Profile and progress indices"), Indices.Num(), 2)) { return false; }
    const auto& ProfileCase = AcceptanceProfiles[FCString::Atoi(*Indices[0])];
    const int32 ProgressIndex = FCString::Atoi(*Indices[1]);
    const auto& ProgressCase = AcceptanceProgress[ProgressIndex];
    const auto* SavedCatalog = LoadAcceptanceRescueCatalog();
    if (!TestNotNull(TEXT("Saved Liora catalog supplies the playable rescue and a real ordinary wave"), SavedCatalog)) { return false; }
    const FSoftObjectPath OrdinaryProfile = FindAcceptanceOrdinaryWave(*SavedCatalog);
    if (!TestTrue(TEXT("Saved catalog has an ordinary free-slot wave profile"), OrdinaryProfile.IsValid())) { return false; }
    TStrongObjectPtr<UGirlSaviorExpeditionAssemblyCatalog> Fixture;
    const bool bRescue = ProfileCase.Profile == EAcceptanceProfile::Rescue;
    if (!bRescue)
    {
        Fixture.Reset(MakeAcceptanceCatalog(ProfileCase, OrdinaryProfile));
    }
    const auto& Catalog = bRescue ? *SavedCatalog : *Fixture.Get();
    const auto Budget = ResolveExpeditionLaunchBudget(ProfileCase.Profile, ProgressCase.Inputs);
    const double ExpectedDifficulty = ProfileCase.Multiplier * (1.0 + 0.35 * ProgressCase.Fraction);
    TestEqual(TEXT("Exact profile multiplier"), Budget.MissionMultiplier, ProfileCase.Multiplier);
    TestTrue(TEXT("Progress and once-scaled budget match the fixture"), FMath::IsNearlyEqual(Budget.ProgressFraction, ProgressCase.Fraction)
        && FMath::IsNearlyEqual(Budget.DifficultyBudget, ExpectedDifficulty));
    TestEqual(TEXT("Unfolded base length matches the regression table"), Budget.BasePathLength, ProfileCase.BasePathLengths[ProgressIndex]);

    FGirlSaviorExpeditionWaveLimits LateWave;
    LateWave.BaseTargetCount = 6;
    LateWave.BaseIntervalSeconds = 5.0;
    for (bool bRisk : {false, true})
    {
        const auto Expected = ExpectedAcceptanceLateWave((ExpectedDifficulty - 1.0) / 1.70, bRisk);
        TestTrue(TEXT("Late target, refill, interval, group and enemy scales match the design"),
            ResolveExpeditionWaveSettings(Budget, bRisk, LateWave) == Expected);
    }

    for (const auto& Shape : Catalog.Shapes)
    {
        TSet<FName> Objectives;
        for (const auto& Slot : Shape.Slots)
        {
            if (!Slot.ObjectiveId.IsNone()) { Objectives.Add(Slot.ObjectiveId); }
        }
        const int32 ExpectedObjectiveCount = bRescue || ProfileCase.Profile == EAcceptanceProfile::Hunt ? 1
            : (ProfileCase.Profile == EAcceptanceProfile::WeaponSearch ? 3 : 2);
        TestEqual(TEXT("Shape reserves its mission objectives and any weapon encounters"), Objectives.Num(), ExpectedObjectiveCount);
        TestTrue(TEXT("Final gate accepts exactly the complete objective set"),
            CanOpenAssemblyFinalGate(Shape, ProfileCase.Profile, Catalog.ObjectiveId, Objectives, Catalog.RequiredWeaponEncounterIds));
        for (FName Missing : Objectives)
        {
            auto Partial = Objectives;
            Partial.Remove(Missing);
            TestFalse(TEXT("Every reserved objective keeps the final gate shut while incomplete"),
                CanOpenAssemblyFinalGate(Shape, ProfileCase.Profile, Catalog.ObjectiveId, Partial, Catalog.RequiredWeaponEncounterIds));
        }
    }

    const int32 MinimumLength = bRescue ? 11 : 9;
    const int32 DesignBaseLength = ProfileCase.BasePathLengths[ProgressIndex];
    constexpr double DeltaProbabilities[] = {0.2, 0.6, 0.2};
    TMap<int32, double> ExpectedLengthProbabilities;
    for (int32 Delta = -1; Delta <= 1; ++Delta)
    {
        ExpectedLengthProbabilities.FindOrAdd(FMath::Clamp(DesignBaseLength + Delta, MinimumLength, 12)) += DeltaProbabilities[Delta + 1];
    }
    TMap<int32, int32> RequestedLengths;
    TMap<int32, int32> AdmittedLengths;
    TMap<int32, int32> Placements;
    TMap<int32, int32> TypeCounts;
    TMap<int32, int32> PoolMasks;
    TMap<int32, int32> TierCounts;
    TMap<int32, int32> Attempts;
    TMap<int32, int32> FirstSeedForLength;
    TOptional<int32> FirstLongOrdinarySeed;
    FGirlSaviorExpeditionContentCounts TotalCosts;
    int32 PocketsRequested = 0;
    int32 PocketsPlaced = 0;
    int32 RepeatedPlacements = 0;
    int32 TotalBacktracks = 0;
    int32 ExaminedPlacements = 0;
    FGirlSaviorExpeditionAssemblyRequest Request{Catalog.MissionId, Catalog.ObjectiveId, 0, Budget, {}};
    TArray<FGirlSaviorExpeditionRoomVariant> ProjectedVariants;
    TMap<FName, int32> ProjectedIndices;
    for (const auto& Variant : Catalog.Variants)
    {
        ProjectedIndices.Add(Variant.VariantId, ProjectedVariants.Add(ProjectAcceptanceVariant(Variant)));
    }

    for (int32 Seed = 0; Seed < AcceptanceSeedCount; ++Seed)
    {
        Request.Seed = Seed;
        FGirlSaviorResolvedExpeditionLayout Layout;
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        const bool bAdmitted = TryBuildExpeditionLayout(Request, Catalog, Layout, Diagnostics);
        ++RequestedLengths.FindOrAdd(Diagnostics.RequestedPathLength);
        if (!bAdmitted || Diagnostics.Attempts < 1 || Diagnostics.Attempts > AcceptanceAttempts
            || Diagnostics.ExaminedPlacements > Diagnostics.Attempts * AcceptancePlacementsPerAttempt
            || Layout.PathLength != Diagnostics.RequestedPathLength || !ExpectedLengthProbabilities.Contains(Layout.PathLength)
            || Layout.Rooms.Num() != Layout.PathLength + Layout.SecondBranchRoomCount + int32(Layout.bHasPocket)
            || Layout.SecondBranchRoomCount != (bRescue ? 2 : 0))
        {
            AddError(FString::Printf(TEXT("Unexpected admission, length or search result at seed=%d, requested=%d, admitted=%d, attempts=%d, failure=%d: %s"),
                Seed, Diagnostics.RequestedPathLength, Layout.PathLength, Diagnostics.Attempts, int32(Diagnostics.Failure), *Diagnostics.Reason));
            return false;
        }
        ++AdmittedLengths.FindOrAdd(Layout.PathLength);
        ++Placements.FindOrAdd(Layout.Rooms.Num());
        ++Attempts.FindOrAdd(Diagnostics.Attempts);
        if (!FirstSeedForLength.Contains(Layout.PathLength)) { FirstSeedForLength.Add(Layout.PathLength, Seed); }
        PocketsRequested += Layout.bPocketRequested;
        PocketsPlaced += Layout.bHasPocket;
        TotalBacktracks += Diagnostics.Backtracks;
        ExaminedPlacements += Diagnostics.ExaminedPlacements;
        TSet<FName> UsedTemplates;
        FGirlSaviorExpeditionContentCounts Costs;
        for (const auto& Room : Layout.Rooms)
        {
            const auto& Variant = ProjectedVariants[ProjectedIndices.FindChecked(Room.VariantId)];
            const auto Cost = GetExpeditionContentCost(Variant);
            Costs.ExtraElites += Cost.ExtraElites;
            Costs.Puzzles += Cost.Puzzles;
            Costs.Traps += Cost.Traps;
            Costs.Mixed += Cost.Mixed;
            RepeatedPlacements += UsedTemplates.Contains(Room.TemplateId);
            UsedTemplates.Add(Room.TemplateId);
            if (Room.RoleId == AcceptanceFreeRole)
            {
                FGirlSaviorExpeditionRoomSlot OpenSlot;
                OpenSlot.RoleId = AcceptanceFreeRole;
                OpenSlot.MaximumTier = ResolveExpeditionContentTier(Budget, Room.bRiskBranch);
                OpenSlot.bAllowsSidePuzzle = !bRescue;
                if (bRescue) { OpenSlot.Eligibility.KnownThreatIds = {TEXT("Pursuer"), TEXT("Shooter"), TEXT("Charger")}; }
                int32 TypeMask = 0;
                for (int32 Index : CollectEligibleExpeditionRoomVariants(ProjectedVariants, OpenSlot))
                {
                    TypeMask |= 1 << int32(ProjectedVariants[Index].Type);
                }
                if (!(TypeMask & (1 << int32(Variant.Type))))
                {
                    AddError(FString::Printf(TEXT("Admitted free-slot type was absent from its pre-cap candidate mask at seed %d."), Seed));
                    return false;
                }
                ++PoolMasks.FindOrAdd(TypeMask);
                ++TypeCounts.FindOrAdd(int32(Variant.Type));
                ++TierCounts.FindOrAdd(Variant.Tier);
                if (bRescue && !FirstLongOrdinarySeed.IsSet() && Layout.PathLength == 12 && Variant.Type == EAcceptanceContent::Ordinary)
                {
                    FirstLongOrdinarySeed = Seed;
                }
            }
        }
        if (Costs.ExtraElites > 1 || Costs.Puzzles > 1 || Costs.Traps > 1 || Costs.Mixed > 1)
        {
            AddError(FString::Printf(TEXT("A global content cap was exceeded at seed %d."), Seed));
            return false;
        }
        TotalCosts.ExtraElites += Costs.ExtraElites;
        TotalCosts.Puzzles += Costs.Puzzles;
        TotalCosts.Traps += Costs.Traps;
        TotalCosts.Mixed += Costs.Mixed;
    }

    for (const auto& [Length, ExpectedShare] : ExpectedLengthProbabilities)
    {
        TestTrue(TEXT("Every attainable length has an independently pinned seed"), FirstSeedForLength.Contains(Length));
        TestEqual(TEXT("Requested length equals admitted length"), RequestedLengths.FindRef(Length), AdmittedLengths.FindRef(Length));
        TestTrue(TEXT("Length frequency follows the folded and clamped reference distribution within five points"),
            FMath::Abs(double(RequestedLengths.FindRef(Length)) / AcceptanceSeedCount - ExpectedShare) <= 0.05);
    }
    TestTrue(TEXT("Optional pocket draw follows the profile with a usable catalog"), PocketsRequested == PocketsPlaced &&
        FMath::Abs(double(PocketsPlaced) / AcceptanceSeedCount - (0.2 + 0.3 * ProgressCase.Fraction)) <= 0.05);
    if (!bRescue)
    {
        TestTrue(TEXT("The synthetic profile exercises real side puzzles on optional leaves"), TotalCosts.Puzzles > 0);
    }
    if (bRescue && ExpectedLengthProbabilities.Contains(12))
    {
        TestTrue(TEXT("A pinned long rescue seed admits the shared Ordinary variant"), FirstLongOrdinarySeed.IsSet());
        AddInfo(FString::Printf(TEXT("14D shared ordinary seed=%d progress=%s"), FirstLongOrdinarySeed.Get(INDEX_NONE), ProgressCase.Label));
    }

    TStrongObjectPtr<UGirlSaviorExpeditionAssemblyCatalog> Reshuffled(
        DuplicateObject(&Catalog, GetTransientPackage()));
    Algo::Reverse(Reshuffled->Templates);
    Algo::Reverse(Reshuffled->Variants);
    Algo::Reverse(Reshuffled->Shapes);
    for (auto& Shape : Reshuffled->Shapes)
    {
        Algo::Reverse(Shape.Slots);
        Algo::Reverse(Shape.Links);
    }
    for (const auto& [Length, Seed] : FirstSeedForLength)
    {
        Request.Seed = Seed;
        FGirlSaviorResolvedExpeditionLayout First;
        FGirlSaviorResolvedExpeditionLayout Reordered;
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        TestTrue(TEXT("Pinned seed reruns against an equivalent reshuffled catalog"),
            TryBuildExpeditionLayout(Request, Catalog, First, Diagnostics)
            && TryBuildExpeditionLayout(Request, *Reshuffled.Get(), Reordered, Diagnostics)
            && First.ShapeId == Reordered.ShapeId && First.Rooms == Reordered.Rooms
            && First.Connections == Reordered.Connections && First.WallCaps == Reordered.WallCaps
            && First.bHasPocket == Reordered.bHasPocket);
    }

    AddInfo(FString::Printf(TEXT("14D sweep profile=%s progress=%s source=%s seeds=%d requested=%s admitted=%s placements=%s firstSeed=%s attempts=%s"),
        ProfileCase.Label, ProgressCase.Label, bRescue ? TEXT("saved") : TEXT("fixture"), AcceptanceSeedCount,
        *DescribeAcceptanceHistogram(RequestedLengths), *DescribeAcceptanceHistogram(AdmittedLengths),
        *DescribeAcceptanceHistogram(Placements), *DescribeAcceptanceHistogram(FirstSeedForLength), *DescribeAcceptanceHistogram(Attempts)));
    AddInfo(FString::Printf(TEXT("14D sweep content types=0 Quiet,1 Ordinary,2 Elite,3 Puzzle,4 Trap,5 Mixed,6 ResourceEvent; pre-cap mask=%s types=%s variantTiers=%s capUse=%d/%d/%d/%d repeatPlacements=%d pocketDraws=%d pocketPlacements=%d examined=%d backtracks=%d rejections=0 plannerFallback=not-applicable"),
        *DescribeAcceptanceHistogram(PoolMasks), *DescribeAcceptanceHistogram(TypeCounts), *DescribeAcceptanceHistogram(TierCounts),
        TotalCosts.ExtraElites, TotalCosts.Puzzles, TotalCosts.Traps, TotalCosts.Mixed, RepeatedPlacements, PocketsRequested, PocketsPlaced,
        ExaminedPlacements, TotalBacktracks));
    return true;
}

bool FGirlSaviorAcceptanceRestrictedCatalogs::RunTest(const FString& Parameters)
{
    const auto* SavedCatalog = LoadAcceptanceRescueCatalog();
    if (!TestNotNull(TEXT("Saved entry provides the ordinary wave profile"), SavedCatalog)) { return false; }
    const FSoftObjectPath Wave = FindAcceptanceOrdinaryWave(*SavedCatalog);
    if (!TestTrue(TEXT("A real ordinary wave is available"), Wave.IsValid())) { return false; }
    const auto& ProfileCase = AcceptanceProfiles[0];
    TStrongObjectPtr<UGirlSaviorExpeditionAssemblyCatalog> Catalog(MakeAcceptanceCatalog(ProfileCase, Wave));
    Catalog->Variants.RemoveAll([](const auto& Entry)
    {
        return Entry.AllowedSlotRoles.Contains(AcceptanceFreeRole)
            && Entry.Type != EAcceptanceContent::Quiet && Entry.Type != EAcceptanceContent::Ordinary;
    });
    for (auto& Shape : Catalog->Shapes)
    {
        Shape.Slots.Last().RequiredVariantId = TEXT("Fixture.UnavailablePocketVariant");
    }

    const auto Budget = ResolveExpeditionLaunchBudget(ProfileCase.Profile, {});
    FGirlSaviorExpeditionAssemblyRequest Request{Catalog->MissionId, Catalog->ObjectiveId, 0, Budget, {}};
    TMap<int32, int32> ConstrainedAttempts;
    int32 DroppedPockets = 0;
    for (int32 Seed = 0; Seed < AcceptanceSeedCount; ++Seed)
    {
        Request.Seed = Seed;
        FGirlSaviorResolvedExpeditionLayout Layout;
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        if (!TryBuildExpeditionLayout(Request, *Catalog.Get(), Layout, Diagnostics) || Diagnostics.Attempts > AcceptanceAttempts
            || Layout.bHasPocket || Layout.PathLength != Diagnostics.RequestedPathLength)
        {
            AddError(FString::Printf(TEXT("Constrained fixture should admit its main path without an unavailable pocket at seed=%d: %s"),
                Seed, *Diagnostics.Reason));
            return false;
        }
        ++ConstrainedAttempts.FindOrAdd(Diagnostics.Attempts);
        DroppedPockets += Layout.bPocketRequested;
    }
    TestTrue(TEXT("The constrained catalog discarded unavailable pockets"), DroppedPockets > 0);
    AddInfo(FString::Printf(TEXT("14D constrained seeds=%d admitted=%d candidateMask=3 droppedPockets=%d attempts=%s rejections=0"),
        AcceptanceSeedCount, AcceptanceSeedCount, DroppedPockets, *DescribeAcceptanceHistogram(ConstrainedAttempts)));

    // The metadata remains valid while the geometry cannot supply reciprocal passages.
    for (auto& Template : Catalog->Templates)
    {
        for (auto& Opening : Template.Openings) { Opening.bAllowsExit = false; }
    }
    TMap<int32, int32> RejectionReasons;
    FString Reason;
    for (int32 Seed = 0; Seed < AcceptanceSeedCount; ++Seed)
    {
        Request.Seed = Seed;
        FGirlSaviorResolvedExpeditionLayout Layout;
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        if (TryBuildExpeditionLayout(Request, *Catalog.Get(), Layout, Diagnostics) || !Layout.Rooms.IsEmpty()
            || Diagnostics.Attempts != AcceptanceAttempts || Diagnostics.ExaminedPlacements > AcceptanceAttempts * AcceptancePlacementsPerAttempt
            || Diagnostics.Failure != EGirlSaviorExpeditionAssemblyFailure::NoCompatiblePlacement)
        {
            AddError(FString::Printf(TEXT("Impossible geometry must exhaust attempts and publish no placements at seed=%d: %s"),
                Seed, *Diagnostics.Reason));
            return false;
        }
        ++RejectionReasons.FindOrAdd(int32(Diagnostics.Failure));
        Reason = Diagnostics.Reason;
    }
    AddInfo(FString::Printf(TEXT("14D impossible seeds=%d admitted=0 attemptsPerSeed=%d rejectionsByReason=%s NoCompatiblePlacement=%d diagnostic=%s"),
        AcceptanceSeedCount, AcceptanceAttempts, *DescribeAcceptanceHistogram(RejectionReasons),
        int32(EGirlSaviorExpeditionAssemblyFailure::NoCompatiblePlacement), *Reason));
    return true;
}

bool FGirlSaviorAcceptancePurchasedRanksReplay::RunTest(const FString& Parameters)
{
    const auto* Rescue = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora.DA_Expedition_RescueLiora"));
    if (!TestNotNull(TEXT("Saved Liora expedition"), Rescue))
    {
        return false;
    }

    FGirlSaviorCampaignState Campaign;
    const FGirlSaviorExperienceRules Rules;
    Campaign.Progression.BankedExperience = Rules.ExperiencePerLevel;
    Campaign.UnlockedWeaponIds.Add(TEXT("Shotgun"));
    Campaign.ConfirmedLoadout.Slot1 = TEXT("Shotgun");
    const auto MakeLaunch = [&Campaign, Rescue, &Rules]()
    {
        FGirlSaviorExpeditionLaunch Launch;
        Launch.RunId = FGuid::NewGuid();
        Launch.MissionSpec = Rescue->MakeSpec();
        Launch.MissionId = Launch.MissionSpec.MissionId;
        Launch.ExpeditionMap = Launch.MissionSpec.DestinationMap;
        Launch.WeaponLoadout = Campaign.ConfirmedLoadout;
        Launch.PermanentBuild.ExperienceRules = Rules;
        return Launch;
    };
    using EFault = EGirlSaviorGeneratedLaunchFault;
    constexpr int32 Seed = 0;
    FText Error;
    auto Before = MakeLaunch();
    if (!TestTrue(TEXT("Prepare the saved puzzle catalog before purchases"),
        TryPrepareGeneratedExpeditionLaunch(Campaign, Seed, {}, EFault::None, Before, Error, true))
        || !TestTrue(TEXT("Original seed admits a generated layout without a realized puzzle"),
            Before.AssemblyRecord.IsValid() && !Before.AssemblyRecord->bAuthoredFallback && !Before.AssemblyRecord->Layout.Puzzle.IsSet()))
    {
        AddInfo(Error.ToString());
        return false;
    }
    const auto& Original = *Before.AssemblyRecord;
    const auto& OriginalRequest = Original.Layout.Request;
    TestEqual(TEXT("Original level comes from banked XP"), OriginalRequest.Budget.Progress.HeroLevel, 2);
    TestEqual(TEXT("Original raw weapon rank"), OriginalRequest.Budget.Progress.WeaponRankSum, 0);
    TestEqual(TEXT("Original raw passive rank"), OriginalRequest.Budget.Progress.PassiveRankSum, 0);
    TestTrue(TEXT("Eligibility retains the acquired weapon"), OriginalRequest.Eligibility.UnlockIds.Contains(TEXT("Shotgun")));
    const FString RecordPath = GetDevelopmentLayoutRecordPath(Original.RunId);
    IFileManager& FileManager = IFileManager::Get();
    const FString RecordDirectory = FPaths::GetPath(RecordPath);
    ON_SCOPE_EXIT { FileManager.Delete(*RecordPath); };
    FString OriginalJson;
    FString RecordError;
    if (!TestTrue(TEXT("Serialize the pre-purchase record"), TrySerializeLayoutRecord(Original, OriginalJson, RecordError))
        || !TestTrue(TEXT("Save the isolated replay record"),
            (FileManager.DirectoryExists(*RecordDirectory) || FileManager.MakeDirectory(*RecordDirectory, true))
                && FFileHelper::SaveStringToFile(OriginalJson, *RecordPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)))
    {
        AddInfo(RecordError);
        return false;
    }

    Campaign.Progression.WeaponRanks.FindOrAdd(GirlSavior::Weapons::GetStarterWeaponId()).DamageRank = 1;
    Campaign.Progression.PassiveRanks.Add(EGirlSaviorHeroPassiveProgressionLine::MaximumHealth, 1);
    auto After = MakeLaunch();
    if (!TestTrue(TEXT("Same seed prepares a fresh layout after purchases"),
        TryPrepareGeneratedExpeditionLaunch(Campaign, Seed, {}, EFault::None, After, Error, true))
        || !TestTrue(TEXT("Fresh launch still admits generation"), After.AssemblyRecord.IsValid() && !After.AssemblyRecord->bAuthoredFallback))
    {
        AddInfo(Error.ToString());
        return false;
    }
    const auto& CurrentRequest = After.AssemblyRecord->Layout.Request;
    TestEqual(TEXT("Fresh launch retains the same seed"), CurrentRequest.Seed, OriginalRequest.Seed);
    TestEqual(TEXT("Fresh launch retains the same hero level"), CurrentRequest.Budget.Progress.HeroLevel, OriginalRequest.Budget.Progress.HeroLevel);
    TestEqual(TEXT("Fresh launch retains the same ownership"),
        CurrentRequest.Budget.Progress.UnlockedWeaponCount, OriginalRequest.Budget.Progress.UnlockedWeaponCount);
    TestEqual(TEXT("Fresh launch records Pistol I"), CurrentRequest.Budget.Progress.WeaponRankSum, 1);
    TestEqual(TEXT("Fresh launch records Health I"), CurrentRequest.Budget.Progress.PassiveRankSum, 1);
    TestTrue(TEXT("Fresh launch reflects both purchases in the full budget"),
        FMath::IsNearlyEqual(CurrentRequest.Budget.DifficultyBudget - OriginalRequest.Budget.DifficultyBudget, 0.7 * 8.0 / 360.0, 1.e-12));

    auto Replayed = MakeLaunch();
    if (!TestTrue(TEXT("Replay pre-purchase record after purchases"),
        TryPrepareGeneratedExpeditionLaunch(Campaign, Seed, Original.RunId, EFault::None, Replayed, Error, true))
        || !TestTrue(TEXT("Replay prepares a layout record"), Replayed.AssemblyRecord.IsValid()))
    {
        AddInfo(Error.ToString());
        return false;
    }
    auto ReplayRecord = *Replayed.AssemblyRecord;
    TestEqual(TEXT("Replay is published under the new RunId"), ReplayRecord.RunId, Replayed.RunId);
    TestNotEqual(TEXT("Replay does not reuse the original RunId"), ReplayRecord.RunId, Original.RunId);
    ReplayRecord.RunId = Original.RunId;
    FString ReplayJson;
    if (TestTrue(TEXT("Serialize the replay record"), TrySerializeLayoutRecord(ReplayRecord, ReplayJson, RecordError)))
    {
        TestTrue(TEXT("Replay preserves every recorded layout field"), ReplayJson == OriginalJson);
    }
    else
    {
        AddInfo(RecordError);
    }

    auto WrongCatalog = MakeLaunch();
    AddExpectedMessage(TEXT("Generated replay rejected"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
    TestFalse(TEXT("The standard catalog cannot replay a puzzle catalog record"),
        TryPrepareGeneratedExpeditionLaunch(Campaign, Seed, Original.RunId, EFault::None, WrongCatalog, Error));
    TestFalse(TEXT("Wrong catalog publishes no layout record"), WrongCatalog.AssemblyRecord.IsValid());
    return true;
}

#endif
