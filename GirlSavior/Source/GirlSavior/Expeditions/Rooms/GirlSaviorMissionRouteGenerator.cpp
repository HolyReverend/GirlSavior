#include "Expeditions/Rooms/GirlSaviorMissionRouteGenerator.h"
#include "Expeditions/Passages/GirlSaviorEntranceRoster.h"
#include "Expeditions/Passages/GirlSaviorPassagePath.h"
#include "Expeditions/Rooms/GirlSaviorSlimeLayout.h"
#include "Expeditions/Traps/GirlSaviorStickySlime.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"
#include "Expeditions/Traps/GirlSaviorDuckCurse.h"
#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "Async/Async.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/Puzzles/MagicMirrors.h"
#include "Expeditions/Puzzles/MagicShootingGallery.h"
#include "Misc/PackageName.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionCardSettings.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionChallengeRules.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionStandard.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionAdmission.h"
#include "Save/GirlSaviorRuntimeExpeditionCheckpoint.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
using EMode = EGirlSaviorExpeditionMode;
using EPuzzle = EGirlSaviorExpeditionPuzzleRole;
using EFailure = EGirlSaviorRuntimeExpeditionFailure;
using FSlot = FGirlSaviorExpeditionAssemblySlot;
using FVariant = FGirlSaviorExpeditionAssemblyVariant;
using FProfile = FGirlSaviorRuntimeExpeditionProfile;
using FContent = FGirlSaviorRuntimeExpeditionContent;

const FName LioraProfileId(TEXT("Runtime.Compact.Liora"));
const FName ReconProfileId(TEXT("Runtime.Compact.BorderlandReconnaissance"));
const TCHAR* ReconPrefix = TEXT("Reconnaissance.Borderland.Generated.");
constexpr int32 CompactRevision = 3;
constexpr int32 FirstTableRevision = 4;
constexpr int32 TableRevision = 5;
const FName QuietPassageRole(TEXT("QuietPassage"));
const FName QuietPassageVariant(TEXT("Runtime.QuietPassage"));
const FName HearthVariant(TEXT("Runtime.Compact.QuietPassage"));
const FName EarlyReturnVariant(TEXT("Runtime.Return.Early"));
const FName FinalReturnVariant(TEXT("Runtime.Return.Final"));

struct FRuntimeCardRegistration
{
    EMode Mode;
    EGirlSaviorExpeditionSelectionProfile SelectionProfile;
    const TCHAR* Mission;
    const TCHAR* Region;
    const TCHAR* Objective;
    const TCHAR* CatalogStem;
    const TCHAR* ShellPackage;
    const TCHAR* RoomPrefix;
};

using ESelection = EGirlSaviorExpeditionSelectionProfile;
const FRuntimeCardRegistration RuntimeCards[] = {
    {EMode::HeroineRescue, ESelection::Rescue, TEXT("Rescue.Liora"), TEXT("Abyss"), TEXT("Liora"),
        TEXT("RescueLioraEncounterRebalancePacing"), TEXT("/Game/Maps/TestMaps/RescueLioraGenerated"), TEXT("Rescue.Liora.")},
    // The shared rescue kit uses the original room and intro milestone IDs. Run and objective IDs remain distinct.
    {EMode::HeroineRescue, ESelection::Rescue, TEXT("Rescue.Ida"), TEXT("Abyss.Start"), TEXT("Ida"),
        TEXT("RescueIda"), TEXT("/Game/Maps/TestMaps/RescueIdaGenerated"), TEXT("Rescue.Liora.")},
    {EMode::HeroineRescue, ESelection::Rescue, TEXT("Rescue.Saira"), TEXT("Abyss.Start"), TEXT("Saira"),
        TEXT("RescueSaira"), TEXT("/Game/Maps/TestMaps/RescueSairaGenerated"), TEXT("Rescue.Liora.")},
    {EMode::Reconnaissance, ESelection::Reconnaissance, TEXT("Reconnaissance.Borderland"), TEXT("Abyss.Start"),
        TEXT("Reconnaissance.Borderland.Survey"), TEXT("ReconnaissanceBorderlandEncounterRebalance"),
        TEXT("/Game/Maps/TestMaps/ReconnaissanceBorderlandGenerated"), ReconPrefix},
    {EMode::ResourceGathering, ESelection::ResourceGathering, TEXT("ResourceGathering.Weapon"), TEXT("Abyss.Start"),
        TEXT("ResourceGathering.OpenMarkedCaches"), TEXT("ResourceGatheringEncounterRebalancePacing"),
        TEXT("/Game/Maps/TestMaps/ResourceGatheringGenerated"), TEXT("ResourceGathering.Generated.")},
    {EMode::ResourceGathering, ESelection::ResourceGathering, TEXT("ResourceGathering.Borderland"), TEXT("Abyss.Borderland"),
        TEXT("ResourceGathering.OpenMarkedCaches"), TEXT("ResourceGatheringBorderlandEncounterRebalance"),
        TEXT("/Game/Maps/TestMaps/ResourceGatheringBorderlandGenerated"), TEXT("ResourceGathering.Generated.")},
    {EMode::WeaponSearch, ESelection::WeaponSearch, TEXT("WeaponSearch.Shotgun"), TEXT("Abyss.Start"), TEXT("Shotgun"),
        TEXT("SupplyVaultEncounterRebalance"), TEXT("/Game/Maps/TestMaps/SupplyVaultGenerated"), TEXT("SupplyVault.Generated.")},
    {EMode::WeaponSearch, ESelection::WeaponSearch, TEXT("WeaponSearch.AssaultRifle"), TEXT("Abyss.Start"), TEXT("AssaultRifle"),
        TEXT("AbandonedGuardroomEncounterRebalance"), TEXT("/Game/Maps/TestMaps/AbandonedGuardroomGenerated"), TEXT("AbandonedGuardroom.Generated.")},
    {EMode::Hunt, ESelection::Hunt, TEXT("Hunt.Stonebreaker"), TEXT("Abyss.Start"), TEXT("Hunt.Stonebreaker.Target"),
        TEXT("HuntStonebreakerEncounterRebalance"), TEXT("/Game/Maps/TestMaps/HuntStonebreakerGenerated"), TEXT("Hunt.Stonebreaker.Generated.")},
};

const FRuntimeCardRegistration* FindRuntimeCard(const UGirlSaviorExpeditionAssemblyCatalog& Catalog)
{
    for (const auto& Card : RuntimeCards)
    {
        if (Catalog.MissionId == Card.Mission && Catalog.Profile == Card.SelectionProfile)
        {
            return &Card;
        }
    }
    return nullptr;
}

FName GetEarlierProceduralProfileId(const FRuntimeCardRegistration& Card)
{
    if (Card.Mode == EMode::HeroineRescue)
    {
        return LioraProfileId;
    }
    if (Card.Mode == EMode::Reconnaissance)
    {
        return ReconProfileId;
    }
    return FName(*FString::Printf(TEXT("Runtime.Compact.%s"), Card.Mission));
}

struct FSlotRecipe
{
    FSlot Slot;
    FName SourceId;
    TArray<FName> VariantIds;
    TArray<FName> TemplateIds;
};

struct FTableRecipe
{
    FProfile Profile;
    FName FightRole;
    FName FightVariant;
    FName ForkVariant;
    int32 MinimumSupplyDepth = 3;
    bool bExtendedIntro = false;
    bool bSupportsReinforcement = false;
    bool bNorthArenaExit = false;

    void AddFight(TArray<FGirlSaviorRuntimeExpeditionSlotRule>& Section, FName Id, bool bRisk = false);
    TArray<FSlotRecipe> Slots;
    TMap<FName, TMap<FName, FIntPoint>> ReserveDirections;
};

void ConfigureMusicalPocket(FSlotRecipe& Row)
{
    Row.VariantIds = {TEXT("Runtime.Compact.ChoirI"), TEXT("Runtime.Compact.MusicalPlatesII"),
        TEXT("Runtime.Compact.ChoirIII")};
    Row.Slot.bAllowsSidePuzzle = true;
}

FName AppendName(const TCHAR* Prefix, const TCHAR* Suffix)
{
    return FName(*(FString(Prefix) + Suffix));
}

bool IsTieredSideFamily(FName Role)
{
    return Role == TEXT("MagicMirrors") || Role == TEXT("MagicShootingGallery");
}

int32 GetTieredSideVariantTier(FName Role, FName VariantId)
{
    return Role == TEXT("MagicMirrors") ? Mirrors::TierForVariant(VariantId) : Gallery::TierForVariant(VariantId);
}

TArray<FName> GetTieredSideVariantIds(FName BaseVariantId)
{
    const FString Base = BaseVariantId.ToString();
    return {BaseVariantId, AppendName(*Base, TEXT("II")), AppendName(*Base, TEXT("III"))};
}

FGirlSaviorRuntimeExpeditionMilestones GetLioraMilestones()
{
    return {{TEXT("Rescue.Liora.IntroPursuer"), TEXT("Rescue.Liora.IntroShooter"),
        TEXT("Rescue.Liora.IntroCharger"), TEXT("Supply.Storage")},
        TEXT("Supply.Entry"), TEXT("Rescue.Liora.EarlyExit"), TEXT("Supply.Storage"),
        TEXT("Supply.Cache"), TEXT("Rescue.Liora.Connection.FinalGate")};
}

FGirlSaviorRuntimeExpeditionMilestones GetReconMilestones()
{
    const FName First = TEXT("Reconnaissance.Borderland.Marker.First");
    const FName Second = TEXT("Reconnaissance.Borderland.Marker.Second");
    return {{First, Second}, AppendName(ReconPrefix, TEXT("Start")), AppendName(ReconPrefix, TEXT("EarlyExit")),
        Second, AppendName(ReconPrefix, TEXT("FinalExit")), TEXT("Reconnaissance.Borderland.Gate.Final")};
}

FSlotRecipe& AddSlot(FTableRecipe& Recipe, TArray<FGirlSaviorRuntimeExpeditionSlotRule>& Section,
    FName RoomId, FName RoleId, FName VariantId, FName ObjectiveId = NAME_None, bool bSkipCheckpoint = false,
    FName SourceId = NAME_None)
{
    if (SourceId.IsNone())
    {
        SourceId = bSkipCheckpoint ? AppendName(*RoomId.ToString(), TEXT(".SkipEntryCheckpoint")) : RoomId;
    }
    Section.Add({RoleId, SourceId, RoomId, ObjectiveId});
    FSlotRecipe& Row = Recipe.Slots.AddDefaulted_GetRef();
    Row.SourceId = SourceId;
    Row.Slot.SlotId = RoomId;
    Row.Slot.RoleId = RoleId;
    Row.Slot.ObjectiveId = ObjectiveId;
    if (!VariantId.IsNone())
    {
        Row.VariantIds.Add(VariantId);
    }
    return Row;
}

FGirlSaviorRuntimeExpeditionMilestones GetCardMilestones(const FRuntimeCardRegistration& Card)
{
    if (Card.Mode == EMode::HeroineRescue)
    {
        return GetLioraMilestones();
    }
    if (Card.Mode == EMode::Reconnaissance)
    {
        return GetReconMilestones();
    }
    const auto Room = [&Card](const TCHAR* Name) { return AppendName(Card.RoomPrefix, Name); };
    if (Card.Mode == EMode::ResourceGathering)
    {
        const FName Early(TEXT("ResourceGathering.Cache.Early"));
        const FName Shared(TEXT("ResourceGathering.Cache.Shared"));
        return {{Early, Shared}, Room(TEXT("Entry")), Early, Shared, Room(TEXT("Final")), Room(TEXT("Gate.Final"))};
    }
    if (Card.Mode == EMode::WeaponSearch)
    {
        const FName Find = Room(TEXT("WeaponFind"));
        return {{Find}, Room(TEXT("Start")), Room(TEXT("EarlyExit")), Find, Room(TEXT("FinalExit")), Room(TEXT("Gate.Find"))};
    }
    const FName Target(Card.Objective);
    return {{Target}, Room(TEXT("Start")), Room(TEXT("EarlyExit")), Target, Room(TEXT("FinalExit")), Room(TEXT("Gate.Final"))};
}

// A long route needs clear lanes for the dead ends and a closed fork before fitting modules.
// The solver still chooses concrete rooms, orientations, seams and payloads.
void ReserveTablePassages(FTableRecipe& Recipe, FRandomStream& Random, bool bReserve)
{
    const auto& Profile = Recipe.Profile;
    const auto& Main = Profile.Prefix;
    const auto& End = Profile.Suffix;
    const FIntPoint East(1, 0);
    // The entry can be south of the shell center. Leave the wider northern margin for
    // the two transverse runs and the longest (six-room) branches on reserve attempts.
    const FIntPoint Side(0, bReserve || Random.RandHelper(2) ? 1 : -1);
    const auto Link = [&](FName From, FName To, FIntPoint Delta)
    {
        Recipe.ReserveDirections.FindOrAdd(From).Add(To, Delta);
    };
    const bool bCornerEntry = !bReserve && Random.RandHelper(2) != 0;
    const bool bRiskHost = !Profile.RiskLeg.IsEmpty() && Profile.RiskLeg.Last().RoleId == TEXT("SpurHost");
    const int32 MainHosts = Profile.Spurs.Num() - int32(bRiskHost);
    // Turn the common route at paired junctions so the fork still starts facing east.
    // The unused arm of each T points away from the next stretch of the route.
    int32 HostIndex = 0;
    FIntPoint Heading = East;
    TMap<FName, FIntPoint> SpurDirections;
    for (int32 Index = 1; Index < Main.Num(); ++Index)
    {
        const auto& Previous = Main[Index - 1];
        if (Previous.RoleId == TEXT("SpurHost"))
        {
            if (HostIndex < MainHosts - MainHosts % 2)
            {
                const FIntPoint Lateral = HostIndex < 2 ? Side : Side * -1;
                Heading = HostIndex % 2 == 0 ? Lateral : East;
                const FIntPoint Outward = HostIndex == 0 ? East : HostIndex == 3 ? Lateral : Heading * -1;
                SpurDirections.Add(Previous.SourceId, Outward);
            }
            else
            {
                SpurDirections.Add(Previous.SourceId, Side);
            }
            ++HostIndex;
        }
        const bool bTurn = Recipe.bExtendedIntro
            ? (bCornerEntry ? Index == 2 || Index == 4 : Index == 3)
            : bCornerEntry && Index == 2;
        // Past the last junction a linear mission has no loop left to close.
        // Leave the tail free to turn, retaining a fully guided last resort.
        if (bReserve || !Profile.QuietLeg.IsEmpty() || HostIndex < MainHosts || Previous.RoleId == TEXT("SpurHost"))
        {
            Link(Previous.RoomId, Main[Index].RoomId, bTurn ? Side : Heading);
        }
    }
    for (int32 Index = 0; Index < Profile.Spurs.Num(); ++Index)
    {
        const auto& Spur = Profile.Spurs[Index];
        const FIntPoint Outward = SpurDirections.FindRef(Spur.HostSourceId, Index == MainHosts ? East : Side);
        const FIntPoint Bend = Outward.X == 0 ? East * -1 : Outward.X > 0 ? Side * -1 : Side;
        const bool bTurn = Index < (Profile.Spurs.Num() + 1) / 2 || (Index == MainHosts && Random.RandHelper(2));
        FName Previous = Spur.HostSourceId;
        for (const auto& Room : Spur.Rooms)
        {
            Link(Previous, Room.RoomId, bTurn && Previous != Spur.HostSourceId ? Bend : Outward);
            Previous = Room.RoomId;
        }
    }
    if (Profile.QuietLeg.IsEmpty())
    {
        if (bReserve) { Link(Main.Last().RoomId, End[0].RoomId, East); }
    }
    else
    {
        const int32 OutwardSteps = (Profile.RiskLeg.Num() - Profile.QuietLeg.Num()) / 2;
        for (const auto* Leg : {&Profile.QuietLeg, &Profile.RiskLeg})
        {
            const bool bQuiet = Leg == &Profile.QuietLeg;
            FName Previous = Main.Last().RoomId;
            for (int32 Step = 0; Step <= Leg->Num(); ++Step)
            {
                const FName Next = Step == Leg->Num() ? End[0].RoomId : (*Leg)[Step].RoomId;
                FIntPoint Direction = East;
                if (bQuiet && Step == 0) { Direction = Side; }
                if (!bQuiet && Step < OutwardSteps) { Direction = Side * -1; }
                if (!bQuiet && Step >= Leg->Num() - OutwardSteps) { Direction = Side; }
                Link(Previous, Next, Direction);
                Previous = Next;
            }
        }
    }
    for (int32 Index = 1; Index < End.Num(); ++Index)
    {
        const bool bArena = Recipe.bNorthArenaExit && Index >= End.Num() - 2;
        Link(End[Index - 1].RoomId, End[Index].RoomId, bArena ? FIntPoint(0, 1) : East);
    }
}

void FTableRecipe::AddFight(TArray<FGirlSaviorRuntimeExpeditionSlotRule>& Section, FName Id, bool bRisk)
{
    auto& Slot = AddSlot(*this, Section, Id, FightRole, FightVariant).Slot;
    Slot.bFiniteEncounter = true;
    Slot.bRiskBranch = bRisk;
}

// Only the mandatory mission beats and compatible module roles depend on the objective.
FTableRecipe MakeMissionRequirements(const FRuntimeCardRegistration& Card, int32 RoomCount, FName RequiredEncounterId)
{
    FTableRecipe Recipe;
    auto& Profile = Recipe.Profile;
    Profile.ProfileId = AppendName(TEXT("Runtime.Table."), Card.Mission);
    Profile.Revision = TableRevision;
    Profile.Mode = Card.Mode;
    Profile.Milestones = GetCardMilestones(Card);
    Profile.Size.bScalable = true;
    Profile.Size.CompatibleRoomCounts = {RoomCount};
    const bool bRescue = Card.Mode == EMode::HeroineRescue;
    const bool bGathering = Card.Mode == EMode::ResourceGathering;
    const bool bRecon = Card.Mode == EMode::Reconnaissance;
    const bool bWeapon = Card.Mode == EMode::WeaponSearch;
    const auto Room = [&Card](const TCHAR* Name) { return AppendName(Card.RoomPrefix, Name); };
    const auto& Mission = Profile.Milestones;
    using FSection = TArray<FGirlSaviorRuntimeExpeditionSlotRule>;
    auto& Main = Profile.Prefix;
    auto& End = Profile.Suffix;
    Recipe.FightRole = bGathering ? TEXT("Approach") : TEXT("Passage");
    Recipe.MinimumSupplyDepth = bRescue || bGathering || bRecon ? 3 : 5;
    Recipe.bExtendedIntro = bRescue;
    Recipe.bSupportsReinforcement = !bWeapon;
    Recipe.bNorthArenaExit = Card.Mode == EMode::Hunt;
    if (bRescue)
    {
        Recipe.FightVariant = TEXT("Runtime.Combat.Liora");
        Recipe.ForkVariant = TEXT("Rescue.Liora.Variant.WaveFreeFork");
    }
    AddSlot(Recipe, Main, Mission.StartSourceId, TEXT("Start"), NAME_None);
    if (bRescue)
    {
        for (const TCHAR* Threat : {TEXT("Pursuer"), TEXT("Shooter"), TEXT("Charger")})
        {
            auto& Intro = AddSlot(Recipe, Main, Room(*(FString(TEXT("Intro")) + Threat)),
                AppendName(TEXT("Teach"), Threat), NAME_None);
            Intro.Slot.TeachingThreatId = FName(Threat);
        }
    }
    else if (bWeapon)
    {
        AddSlot(Recipe, Main, Room(TEXT("Intro")), TEXT("WeaponIntroduction"), NAME_None);
    }
    else
    {
        const TCHAR* Approach = bGathering || bRecon ? TEXT("Approach") : TEXT("HuntApproach");
        AddSlot(Recipe, Main, Room(Approach), FName(Approach), NAME_None).Slot.bFiniteEncounter = true;
    }
    AddSlot(Recipe, Main, Room(TEXT("Hearth")), QuietPassageRole, HearthVariant);
    const FName Early = Mission.EarlyExitSourceId;
    AddSlot(Recipe, Main, bGathering ? Room(TEXT("EarlyHub")) : Early, TEXT("EarlyExit"),
        EarlyReturnVariant, bGathering ? Early : NAME_None, false, Early);

    if (bRecon)
    {
        const FName First = Mission.OrderedMilestoneSourceIds[0];
        AddSlot(Recipe, Main, Room(TEXT("First")), TEXT("ReconLandmark"), NAME_None, First, false, First);
        AddSlot(Recipe, Main, Room(TEXT("Traverse")), TEXT("Traverse"), NAME_None).Slot.bFiniteEncounter = true;
        AddSlot(Recipe, End, Room(TEXT("Second")), TEXT("ReconLandmark"), NAME_None,
            Mission.ObjectiveSourceId, false, Mission.ObjectiveSourceId);
    }
    else if (bWeapon)
    {
        Recipe.AddFight(Main, Room(TEXT("Passage2")));
        AddSlot(Recipe, End, Room(TEXT("RequiredEncounter")), TEXT("RequiredEncounter"), NAME_None, RequiredEncounterId, false, RequiredEncounterId);
        AddSlot(Recipe, End, Mission.ObjectiveSourceId, TEXT("WeaponFind"), NAME_None, FName(Card.Objective));
    }
    else if (Card.Mode == EMode::Hunt)
    {
        AddSlot(Recipe, End, Room(TEXT("QuietApproach")), TEXT("QuietApproach"), NAME_None);
        AddSlot(Recipe, End, Room(TEXT("HuntTarget")), TEXT("HuntTarget"), NAME_None,
            Mission.ObjectiveSourceId, false, Mission.ObjectiveSourceId);
    }
    else if (bGathering)
    {
        Recipe.AddFight(Profile.QuietLeg, Room(TEXT("Quiet1")));
        auto& Risk = AddSlot(Recipe, Profile.RiskLeg, Room(TEXT("Risk1")), TEXT("Risk"), NAME_None).Slot;
        Risk.bRiskBranch = Risk.bFiniteEncounter = Risk.bReinforcedEncounter = Risk.bLateStage = true;
        AddSlot(Recipe, End, Room(TEXT("Merge")), TEXT("Merge"), NAME_None).TemplateIds = {TEXT("Rescue.Room.Junction")};
        AddSlot(Recipe, End, Room(TEXT("SharedCache")), TEXT("ResourceCache"), NAME_None,
            Mission.ObjectiveSourceId, false, Mission.ObjectiveSourceId);
    }
    else
    {
        for (FSection* Leg : {&Profile.QuietLeg, &Profile.RiskLeg})
        {
            const bool bRisk = Leg == &Profile.RiskLeg;
            const bool bSingleRoomLeg = RoomCount < 18 || RoomCount == 21 || RoomCount == 22
                || RoomCount == 31 || RoomCount == 32;
            if (!bSingleRoomLeg || !bRisk)
            {
                auto& Shooter = AddSlot(Recipe, *Leg, Room(bRisk ? TEXT("RiskShooter") : TEXT("QuietShooter")),
                    TEXT("RepeatShooter"), TEXT("Finite37.Rescue.Liora.Variant.RepeatShooter")).Slot;
                Shooter.bFiniteEncounter = true;
                Shooter.bRiskBranch = bRisk;
            }
            if (bSingleRoomLeg && !bRisk) { continue; }
            auto& Charger = AddSlot(Recipe, *Leg, Room(bRisk ? TEXT("RiskCharger") : TEXT("QuietCharger")),
                TEXT("RepeatCharger"), TEXT("Finite37.Rescue.Liora.Variant.RepeatCharger")).Slot;
            Charger.bFiniteEncounter = true;
            Charger.bRiskBranch = Charger.bReinforcedEncounter = bRisk;
        }
        AddSlot(Recipe, End, Room(TEXT("Approach")), TEXT("QuietApproach"),
            TEXT("Rescue.Liora.Variant.WaveFreeQuietApproach")).TemplateIds = {TEXT("Rescue.Room.Junction")};
        AddSlot(Recipe, End, Mission.ObjectiveSourceId, TEXT("RescueArena"),
            TEXT("Rescue.Liora.Variant.RescueArena"), Card.Objective);
    }
    AddSlot(Recipe, End, Mission.FinalExitSourceId, TEXT("FinalExit"), FinalReturnVariant);

    return Recipe;
}

using ERoomType = EGirlSaviorExpeditionRoomContentType;

struct FFreeRoomPool
{
    bool bCombat = false;
    bool bRiskCombat = false;
    bool bSupplies = false;
    bool bRiskSupplies = false;
    bool bFloor = false;
    bool bSlime = false;
    bool bSlimeTrial = false;
    bool bSlipperyFloor = false;
    bool bSlipperyFloorTrial = false;
    bool bDuckCurse = false;
    bool bDuckCurseTrial = false;
    bool bRollingBoulder = false;
    bool bRollingBoulderTrial = false;
    TArray<FName> TerminalFamilies;
    TArray<FName> TransitPuzzles;
};

// Probe the same payload contract used by the fitter before assigning any probability.
// Mission targets and dead-end guardians cannot be borrowed as free elite encounters.
FFreeRoomPool ResolveFreeRoomPool(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    FGirlSaviorExpeditionAssemblyRequest Request, const FTableRecipe& Requirements)
{
    for (const auto& Row : Requirements.Slots)
    {
        if (!Row.Slot.TeachingThreatId.IsNone()) { Request.Eligibility.KnownThreatIds.Add(Row.Slot.TeachingThreatId); }
    }
    const auto Supports = [&](FName Role, FName VariantId, bool bRisk = false, int32 OpeningCount = 2)
    {
        FSlot Slot;
        Slot.SlotId = Role;
        Slot.RoleId = Role;
        Slot.bAllowsSidePuzzle = Role == TEXT("SpurPuzzle");
        Slot.RequiredVariantId = VariantId;
        Slot.bRiskBranch = bRisk;
        Slot.bFiniteEncounter = Role == Requirements.FightRole;
        for (const auto& Variant : Catalog.Variants)
        {
            if ((!VariantId.IsNone() && Variant.VariantId != VariantId) || !Variant.AllowedSlotRoles.Contains(Role)
                || Variant.bMissionTarget || Variant.bBoss
                || (IsTieredSideFamily(Role) && GetTieredSideVariantTier(Role, Variant.VariantId) != Variant.Tier))
            {
                continue;
            }
            for (const auto& Module : Catalog.Templates)
            {
                if (Module.RegionId != Catalog.RegionId || Module.ModuleClass.IsNull()
                    || !Module.AllowedActiveOpeningSets.ContainsByPredicate([OpeningCount](const auto& Set) { return Set.OpeningIds.Num() == OpeningCount; }))
                {
                    continue;
                }
                FGirlSaviorResolvedExpeditionRoom Payload;
                if (TryResolveRuntimeSlotPayload(Request, Slot, Variant, Module, Payload)) { return true; }
            }
        }
        return false;
    };
    FFreeRoomPool Pool;
    Pool.bCombat = Supports(Requirements.FightRole, Requirements.FightVariant);
    Pool.bRiskCombat = Supports(Requirements.FightRole, Requirements.FightVariant, true);
    Pool.bSupplies = Supports(TEXT("Supplies"), TEXT("Runtime.Compact.Supplies"));
    Pool.bRiskSupplies = Supports(TEXT("Supplies"), TEXT("Runtime.Compact.Supplies"), true);
    Pool.bFloor = Supports(TEXT("BetrayingFloor"), TEXT("Runtime.BetrayingFloor.I.Trial"));
    Pool.bSlime = Supports(TEXT("StickySlime"), TEXT("Runtime.StickySlime.I"));
    Pool.bSlimeTrial = Supports(TEXT("StickySlime"), TEXT("Runtime.StickySlime.I.Trial"));
    Pool.bSlipperyFloor = Supports(TEXT("SlipperyFloor"), TEXT("Runtime.SlipperyFloor.I"));
    Pool.bSlipperyFloorTrial = Supports(TEXT("SlipperyFloor"), TEXT("Runtime.SlipperyFloor.I.Trial"));
    Pool.bDuckCurse = Supports(TEXT("DuckCurse"), TEXT("Runtime.DuckCurse.I"));
    Pool.bDuckCurseTrial = Supports(TEXT("DuckCurse"), TEXT("Runtime.DuckCurse.I.Trial"));
    Pool.bRollingBoulder = Supports(TEXT("RollingBoulder"), TEXT("Runtime.RollingBoulder.I"));
    Pool.bRollingBoulderTrial = Supports(TEXT("RollingBoulder"), TEXT("Runtime.RollingBoulder.I.Trial"));
    FSlotRecipe Music;
    ConfigureMusicalPocket(Music);
    if (Music.VariantIds.ContainsByPredicate([&](FName Id) { return Supports(TEXT("SpurPuzzle"), Id, false, 1); }))
    {
        Pool.TerminalFamilies.Add(TEXT("MusicalPlates"));
    }
    for (const TCHAR* Family : {TEXT("MagicMirrors"), TEXT("ThreeChests"), TEXT("MagicShootingGallery")})
    {
        const FName Terminal = AppendName(TEXT("Runtime."), Family);
        const auto TerminalIds = IsTieredSideFamily(Family) ? GetTieredSideVariantIds(Terminal) : TArray<FName>{Terminal};
        if (TerminalIds.ContainsByPredicate([&](FName Id) { return Supports(Family, Id, false, 1); }))
        {
            Pool.TerminalFamilies.Add(Family);
        }
        const FName TransitVariant = AppendName(TEXT("Runtime.Transit."), Family);
        const TArray<FName> VariantIds = IsTieredSideFamily(Family)
            ? GetTieredSideVariantIds(TransitVariant) : TArray<FName>{TransitVariant};
        if (VariantIds.ContainsByPredicate([&](FName VariantId) { return Supports(Family, VariantId); }))
        {
            Pool.TransitPuzzles.Add(Family);
        }
    }
    return Pool;
}

// Every Table card spends the same physical budget on both paths, hearths and optional branches.
FTableRecipe MakeTableRecipe(FTableRecipe Recipe, const TCHAR* RoomPrefix, int32 RoomCount, int32 Seed,
    const FGirlSaviorTableCardSettings& Settings, const FGirlSaviorExpeditionLaunchBudget& Budget,
    const FFreeRoomPool& Pool, bool bFullSize, bool bReserve, FName BlockingVariant)
{
    auto& Profile = Recipe.Profile;
    auto& Main = Profile.Prefix;
    auto& End = Profile.Suffix;
    const auto Room = [RoomPrefix](const TCHAR* Name) { return AppendName(RoomPrefix, Name); };
    const bool bSplit = !Profile.QuietLeg.IsEmpty();
    const int32 BranchCount = ResolveScalableExpeditionDeadEndCount(RoomCount);
    const auto Range = ResolveScalableExpeditionSpurRoomRange(RoomCount);
    const bool bBlocking = !BlockingVariant.IsNone();
    if (bBlocking)
    {
        const FName PuzzleRoomId = Room(TEXT("BlockingPuzzle"));
        AddSlot(Recipe, End, PuzzleRoomId, TEXT("Passage"), BlockingVariant).TemplateIds = {TEXT("Rescue.Room.MediumStraight")};
        // The merge needs three openings. Place the straight gate just beyond it.
        End.Insert(End.Pop(), bSplit ? 1 : 0);
        auto& Slot = Recipe.Slots.Last().Slot;
        Slot.bAllowsBlockingPuzzle = Slot.bRequiresBlockingPuzzle = true;
        Slot.PuzzleGateConnectionId = Room(TEXT("Gate.Puzzle"));
        Profile.PuzzleGateRoomSourceId = PuzzleRoomId;
        Profile.PuzzleGateId = Slot.PuzzleGateConnectionId;
    }
    FRandomStream Random(Seed);
    int32 Supplies = 0;
    const auto DrawType = [&](TSet<ERoomType> Eligible, bool bAllowSupply, bool bRisk)
    {
        if (bRisk ? Pool.bRiskCombat : Pool.bCombat) { Eligible.Add(ERoomType::Ordinary); }
        if (bAllowSupply && Supplies < Settings.SupplyLimit && (bRisk ? Pool.bRiskSupplies : Pool.bSupplies))
        {
            Eligible.Add(ERoomType::ResourceEvent);
        }
        const auto Weights = GirlSavior::ExpeditionSelection::ResolveExpeditionRoomTypeWeights(Budget, Eligible);
        if (Weights.IsEmpty()) { return TOptional<ERoomType>(); }
        double Roll = Random.GetFraction();
        for (const auto& Weight : Weights)
        {
            Roll -= Weight.Probability;
            if (Roll <= 0.0) { return TOptional<ERoomType>(Weight.Type); }
        }
        return TOptional<ERoomType>(Weights.Last().Type);
    };
    const auto AddPassage = [&](auto& Section, FName Id, bool bRisk, bool bAllowSupply)
    {
        const auto Type = DrawType({}, bAllowSupply, bRisk);
        if (!Type) { return false; }
        if (*Type == ERoomType::ResourceEvent)
        {
            ++Supplies;
            AddSlot(Recipe, Section, Id, TEXT("Supplies"), TEXT("Runtime.Compact.Supplies")).Slot.bRiskBranch = bRisk;
        }
        else { Recipe.AddFight(Section, Id, bRisk); }
        return true;
    };
    if (bSplit && RoomCount >= 44)
    {
        Recipe.AddFight(Profile.RiskLeg, Room(TEXT("RiskExtension1")), true);
        Recipe.AddFight(Profile.RiskLeg, Room(TEXT("RiskExtension2")), true);
    }
    if (ResolveScalableExpeditionCampfireCount(RoomCount) == 2)
    {
        const int32 BeforeGoal = int32(bSplit) + int32(bBlocking);
        AddSlot(Recipe, End, Room(TEXT("LateHearth")), QuietPassageRole, HearthVariant);
        End.Insert(End.Pop(), BeforeGoal);
    }

    else if (bBlocking && Recipe.bExtendedIntro)
    {
        // The rescue merge doubles as the old quiet approach. Keep a breather beyond the new gate.
        AddSlot(Recipe, End, Room(TEXT("PostGateRest")), TEXT("Rest"), TEXT("Runtime.Rest"));
        End.Insert(End.Pop(), 2);
    }

    // Reserve a distinct host and one intervening room before spending surplus rooms on depth.
    int32 Surplus = RoomCount - Recipe.Slots.Num() - int32(bSplit) - BranchCount * (Range.X + 2) + 1;
    if (Surplus < 0)
    {
        return {};
    }
    // Spend only the surplus left after reserving every terminal, host and separation.
    const bool bRiskHost = bSplit && !bReserve && Surplus >= 1 && Random.RandHelper(100) < Settings.RiskSpurPercent;
    if (bRiskHost)
    {
        if (!AddPassage(Profile.QuietLeg, Room(TEXT("QuietOuter")), false, true)) { return {}; }
        --Surplus;
    }
    const int32 Pairs = bSplit && !bReserve ? Random.RandRange(0, FMath::Min(Settings.ExtraLegPairs, Surplus / 2)) : 0;
    for (int32 Pair = 0; Pair < Pairs; ++Pair)
    {
        if (!AddPassage(Profile.QuietLeg, Room(*FString::Printf(TEXT("QuietWing.%d"), Pair)), false, true)
            || !AddPassage(Profile.RiskLeg, Room(*FString::Printf(TEXT("RiskWing.%d"), Pair)), true, true)) { return {}; }
        Surplus -= 2;
    }
    if (bSplit && RoomCount >= 44 && !bReserve && Surplus > 0)
    {
        const int32 Extra = Random.RandRange(0, FMath::Min(2, Surplus));
        if (Extra == 2)
        {
            Recipe.AddFight(Profile.RiskLeg, Room(TEXT("RiskExtension3")), true);
            Recipe.AddFight(Profile.RiskLeg, Room(TEXT("RiskExtension4")), true);
            Surplus -= 2;
        }
        else if (Extra == 1 && Profile.QuietLeg.Num() >= 3)
        {
            // Two separated 12 m connectors replace one 24 m span. Keep the two
            // corners full-sized so the longer itinerary can still meet the merge.
            auto& Risk = Profile.RiskLeg;
            const FName Replaced = Risk[2].RoomId;
            Recipe.Slots.RemoveAll([Replaced](const auto& Row) { return Row.Slot.SlotId == Replaced; });
            Risk.RemoveAt(2);
            for (const int32 Position : {1, 3})
            {
                const FName Id = Room(Position == 1 ? TEXT("RiskIn") : TEXT("RiskOut"));
                AddSlot(Recipe, Risk, Id, TEXT("Connector"), TEXT("Runtime.Connector"), NAME_None, true).Slot.bRiskBranch = true;
                Risk.Insert(Risk.Pop(), Position);
            }
            --Surplus;
        }
    }
    TArray<int32> Depths;
    TArray<FGirlSaviorRuntimeExpeditionSideEndpoint> Endpoints;
    for (int32 Index = 0; Index < BranchCount; ++Index)
    {
        const int32 Extra = Random.RandRange(0, FMath::Min(Surplus, Range.Y - Range.X));
        Depths.Add(Range.X + Extra);
        Surplus -= Extra;
        Endpoints.Add({Room(*FString::Printf(TEXT("Detour.%d.End"), Index)), Pool.TerminalFamilies, true, true});
    }
    TArray<FGirlSaviorRuntimeExpeditionSideAssignment> Assignments;
    if (!TryAssignRuntimeExpeditionSideContent(Endpoints, Seed, [](auto) { return true; }, Assignments, Settings.MiniBossPercent))
    {
        return {};
    }
    TArray<int32> Gaps;
    Gaps.Init(0, BranchCount + 1);
    for (int32 Index = 1; Index < BranchCount; ++Index)
    {
        Gaps[Index] = 1;
    }
    for (int32 Index = 0; Index < Surplus; ++Index)
    {
        // Keep the reserve inside the shell by spending surplus along its long axis.
        const int32 Gap = Random.RandHelper(Gaps.Num());
        ++Gaps[bReserve && Gap % 2 == 1 ? Gap - 1 : Gap];
    }
    TArray<FName> TransitPuzzles = Pool.TransitPuzzles;
    int32 PuzzleCount = int32(bBlocking);
    for (const auto& Assignment : Assignments)
    {
        if (!Assignment.PuzzleFamilyId.IsNone())
        {
            TransitPuzzles.Remove(Assignment.PuzzleFamilyId);
            ++PuzzleCount;
        }
    }
    const auto Quotas = GetRuntimeExpeditionChallengeQuotas(RoomCount, PuzzleCount);
    const int32 PassageCount = Surplus + BranchCount - 1;
    const int32 ConnectorIndex = !bReserve && Pool.bSupplies && RoomCount <= 20 && PassageCount && Random.RandHelper(2)
        ? Random.RandHelper(PassageCount) : INDEX_NONE;
    int32 Passage = 0;
    int32 LastChallenge = -3;
    int32 OrdinarySinceRest = 0;
    TArray<FName> TrapFamilies;
    if (Settings.bAllowFloor && Pool.bFloor) { TrapFamilies.Add(TEXT("BetrayingFloor")); }
    if (Settings.bAllowFloor && Pool.bSlime) { TrapFamilies.Add(TEXT("StickySlime")); }
    if (Settings.bAllowFloor && Pool.bSlipperyFloor) { TrapFamilies.Add(TEXT("SlipperyFloor")); }
    if (Settings.bAllowFloor && Pool.bDuckCurse) { TrapFamilies.Add(TEXT("DuckCurse")); }
    if (Settings.bAllowFloor && Pool.bRollingBoulder) { TrapFamilies.Add(TEXT("RollingBoulder")); }
    int32 TrapCount = 0;
    // Assign the single trap reward after the draw so a later pit always has priority.
    int32 RewardSlot = INDEX_NONE;
    const bool bAllowOptionalTrial = (uint32(Seed) & 1u) && !Assignments.ContainsByPredicate([](const auto& Assignment)
        { return Assignment.Role == EGirlSaviorRuntimeExpeditionSideRole::Elite; });
    for (int32 Index = 0; Index <= BranchCount; ++Index)
    {
        for (int32 Gap = 0; Gap < Gaps[Index]; ++Gap)
        {
            const FName Id = Room(*FString::Printf(TEXT("Course.%02d"), Passage));
            if (Passage == ConnectorIndex || OrdinarySinceRest >= 3)
            {
                const bool bSmall = Passage == ConnectorIndex;
                AddSlot(Recipe, Main, Id, bSmall ? TEXT("Connector") : TEXT("Rest"),
                    bSmall ? TEXT("Runtime.Connector") : TEXT("Runtime.Rest"), NAME_None, bSmall);
                OrdinarySinceRest = 0;
                ++Passage;
                continue;
            }

            // Roll once per eligible type. Extra modules and rotations must not multiply its probability.
            TSet<ERoomType> Eligible;
            if (Main.Num() - LastChallenge >= 3 && PassageCount >= 3
                && (!bBlocking || Passage + 2 < PassageCount))
            {
                if (TrapCount < Quotas.Traps && !TrapFamilies.IsEmpty()) { Eligible.Add(ERoomType::Trap); }
                if (Settings.bAllowTransitPuzzle && PuzzleCount < Quotas.Puzzles && !TransitPuzzles.IsEmpty())
                {
                    Eligible.Add(ERoomType::Puzzle);
                }
            }
            const auto Draw = DrawType(MoveTemp(Eligible), true, false);
            if (!Draw) { return {}; }
            const ERoomType Choice = *Draw;
            if (Choice == ERoomType::Trap)
            {
                LastChallenge = Main.Num();
                ++TrapCount;
                const int32 Pick = TrapFamilies.Num() == 1 ? 0 : Random.RandHelper(TrapFamilies.Num());
                const FName Role = TrapFamilies[Pick];
                TrapFamilies.RemoveAt(Pick);
                const bool bOptionalTrial = (Role == TEXT("StickySlime") && Pool.bSlimeTrial)
                    || (Role == TEXT("SlipperyFloor") && Pool.bSlipperyFloorTrial)
                    || (Role == TEXT("DuckCurse") && Pool.bDuckCurseTrial)
                    || (Role == TEXT("RollingBoulder") && Pool.bRollingBoulderTrial);
                if (Role == TEXT("BetrayingFloor") || (bOptionalTrial && bAllowOptionalTrial && RewardSlot == INDEX_NONE))
                {
                    RewardSlot = Recipe.Slots.Num();
                }
                AddSlot(Recipe, Main, Id, Role, NAME_None);
            }
            else if (Choice == ERoomType::Puzzle)
            {
                LastChallenge = Main.Num();
                ++PuzzleCount;
                const int32 Pick = Random.RandHelper(TransitPuzzles.Num());
                const FName Role = TransitPuzzles[Pick];
                TransitPuzzles.RemoveAt(Pick);
                const FName VariantId = AppendName(TEXT("Runtime.Transit."), *Role.ToString());
                auto& Row = AddSlot(Recipe, Main, Id, Role, VariantId);
                if (IsTieredSideFamily(Role)) { Row.VariantIds = GetTieredSideVariantIds(VariantId); }
            }
            else if (Choice == ERoomType::ResourceEvent)
            {
                ++Supplies;
                AddSlot(Recipe, Main, Id, TEXT("Supplies"), TEXT("Runtime.Compact.Supplies"));
            }
            else
            {
                Recipe.AddFight(Main, Id);
                auto& Fight = Recipe.Slots.Last().Slot;
                Fight.bLateStage = Passage * 2 >= PassageCount;
                // Reinforced groups need a breather and a catalog with five/six-member recipes.
                Fight.bReinforcedEncounter = Fight.bLateStage && Recipe.bSupportsReinforcement
                    && Main.Num() >= 2 && Main[Main.Num() - 2].RoleId == TEXT("Rest");
            }
            OrdinarySinceRest = Choice == ERoomType::Ordinary ? OrdinarySinceRest + 1 : 0;
            ++Passage;
        }
        if (Index == BranchCount)
        {
            break;
        }
        auto& Spur = Profile.Spurs.AddDefaulted_GetRef();
        Spur.HostSourceId = Room(*FString::Printf(TEXT("SpurHost.%d"), Index));
        const bool bOnRiskLeg = bRiskHost && Index == BranchCount - 1;
        AddSlot(Recipe, bOnRiskLeg ? Profile.RiskLeg : Main, Spur.HostSourceId,
            TEXT("SpurHost"), bOnRiskLeg || bFullSize ? TEXT("Runtime.SpurHost") : TEXT("Runtime.Compact.SpurHost")).Slot.bRiskBranch = bOnRiskLeg;
        const auto Detour = [&](int32 Step) { return Room(*FString::Printf(TEXT("Detour.%d.%d"), Index, Step)); };
        for (int32 Step = 0; Step < Depths[Index] - 2; ++Step)
        {
            if (Step == 1)
            {
                AddSlot(Recipe, Spur.Rooms, Detour(Step), TEXT("Rest"), TEXT("Runtime.Rest"));
            }
            else
            {
                const bool bCanFindSupplies = Depths[Index] >= Recipe.MinimumSupplyDepth;
                if (!AddPassage(Spur.Rooms, Detour(Step), false, bCanFindSupplies)) { return {}; }
            }
        }
        AddSlot(Recipe, Spur.Rooms, Detour(Depths[Index] - 2), TEXT("Connector"), TEXT("Runtime.Connector"));
        const auto& Choice = Assignments[Index];
        using ERuntimeSideRole = EGirlSaviorRuntimeExpeditionSideRole;
        if (Choice.PuzzleFamilyId == TEXT("MusicalPlates"))
        {
            ConfigureMusicalPocket(AddSlot(Recipe, Spur.Rooms, Choice.RoomId, TEXT("SpurPuzzle"), NAME_None));
        }
        else
        {
            const FName Role = Choice.Role == ERuntimeSideRole::Puzzle ? Choice.PuzzleFamilyId
                : Choice.Role == ERuntimeSideRole::Elite ? FName(TEXT("SpurElite")) : FName(TEXT("SpurMiniBoss"));
            const FName VariantId = AppendName(TEXT("Runtime."), *Role.ToString());
            auto& Row = AddSlot(Recipe, Spur.Rooms, Choice.RoomId, Role, VariantId);
            if (IsTieredSideFamily(Role)) { Row.VariantIds = GetTieredSideVariantIds(VariantId); }
        }
    }
    if (bSplit)
    {
        AddSlot(Recipe, Main, Room(TEXT("Fork")), TEXT("Fork"),
            Recipe.ForkVariant).TemplateIds = {TEXT("Rescue.Room.Junction")};
    }
    for (auto& Trap : Recipe.Slots)
    {
        const FName Role = Trap.Slot.RoleId;
        if (!GirlSavior::ExpeditionAssembly::IsRuntimeTrapRole(Role)) { continue; }
        const bool bTrial = RewardSlot != INDEX_NONE && &Trap == &Recipe.Slots[RewardSlot];
        const FString Prefix = FString(TEXT("Runtime.")) + Role.ToString();
        Trap.VariantIds = {AppendName(*Prefix, bTrial ? TEXT(".I.Trial") : TEXT(".I"))};
        if (Role == TEXT("DuckCurse") || (Role == TEXT("RollingBoulder") && bTrial)) { continue; }
        Trap.VariantIds.Add(AppendName(*Prefix, bTrial ? TEXT(".II.Trial") : TEXT(".II")));
        if (!bTrial || Role == TEXT("BetrayingFloor"))
        {
            Trap.VariantIds.Add(AppendName(*Prefix, bTrial ? TEXT(".III.Trial") : TEXT(".III")));
        }
    }
    Profile.PrimaryPathRoomCount = Main.Num() + Profile.QuietLeg.Num() + End.Num();
    Profile.AlternatePathRoomCount = bSplit ? Main.Num() + Profile.RiskLeg.Num() + End.Num() : 0;
    // Full-size alternatives keep the guided path on the 24 m grid when a compact
    // junction would overlap the two inside corners of the split or a bent spur.
    for (auto& Row : Recipe.Slots)
    {
        if (!bFullSize && (Row.Slot.RoleId == TEXT("ResourceCache") || Row.Slot.RoleId == TEXT("ReconLandmark")))
        {
            Row.TemplateIds = {TEXT("Rescue.Room.MediumStraight")};
        }
        if (bFullSize && Row.Slot.RoleId == TEXT("Supplies")) { Row.VariantIds = {TEXT("Runtime.Transit.Supplies")}; }
        if (bFullSize && Row.Slot.RoleId == QuietPassageRole) { Row.VariantIds = {QuietPassageVariant}; }
    }
    if (RoomCount > 20)
    {
        ReserveTablePassages(Recipe, Random, bReserve);
    }
    return Recipe;
}

bool TryInitializeContent(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FRuntimeCardRegistration& Card, FContent& Content)
{
    const FSoftObjectPath CatalogPath = GetCatalogSaveKey(&Catalog);
    const FSoftObjectPath ExpectedCatalog = GetMissionCatalogSaveKey(Catalog.MissionId);
    const FSoftObjectPath ExpectedShell(FString::Printf(TEXT("%s.%s"), Card.ShellPackage, *FPackageName::GetShortName(Card.ShellPackage)));
    if (CatalogPath != ExpectedCatalog || Catalog.DestinationMap.ToSoftObjectPath() != ExpectedShell
        || Catalog.RegionId != Card.Region || Catalog.ObjectiveId != Card.Objective
        || !Catalog.bUseFiniteEncounters || !Catalog.Standard || Catalog.Standard->GridStepCm != 100.0)
    {
        return false;
    }
    const bool bLiora = Card.Mode == EMode::HeroineRescue;
    Content = {};
    Content.MissionId = Catalog.MissionId;
    Content.RegionId = Catalog.RegionId;
    Content.ObjectiveId = Catalog.ObjectiveId;
    Content.Mode = Card.Mode;
    Content.Catalog = CatalogPath;
    Content.Revision = Catalog.Revision;
    Content.ConnectionRules = FGirlSaviorRoomConnectionRules::FromStandard(*Catalog.Standard);
    // Historical checkpoints use the original envelope. Fresh departures narrow it per shell below.
    Content.MinimumGridCorner = FIntPoint(-162, -230);
    Content.MaximumGridCorner = FIntPoint(900, 240);
    Content.EntryCenterInGridSteps = bLiora ? FIntPoint(-72, -48) : FIntPoint::ZeroValue;
    Content.bRequireEastEntryPassage = true;
    Content.ArchClass = FSoftClassPath(TEXT("/Script/Engine.TargetPoint"));
    Content.GateClass = FSoftClassPath(TEXT("/Script/GirlSavior.GirlSaviorCombatDoor"));
    Content.WallCapClass = FSoftClassPath(TEXT("/Script/Engine.StaticMeshActor"));
    return true;
}
bool IsRecipeVariant(const FSlotRecipe& Recipe, const FVariant& Variant)
{
    if (!Recipe.VariantIds.IsEmpty())
    {
        return Recipe.VariantIds.Contains(Variant.VariantId);
    }
    return Variant.AllowedSlotRoles.Contains(Recipe.Slot.RoleId)
        && (Recipe.Slot.RoleId != TEXT("ReconLandmark")
            || Variant.VariantId.ToString().StartsWith(TEXT("RoomFormation36."))
            || Variant.TemplateIds.Contains(TEXT("Rescue.Room.Turn")));
}

const AGirlSaviorExpeditionRoomModule* ReadModuleDefaults(const FGirlSaviorExpeditionAssemblyTemplate& Module)
{
    UClass* ModuleClass = Module.ModuleClass.LoadSynchronous();
    const auto* Defaults = ModuleClass ? ModuleClass->GetDefaultObject<AGirlSaviorExpeditionRoomModule>() : nullptr;
    return Defaults && Defaults->TemplateId == Module.TemplateId && Defaults->FootprintInGridSteps == Module.FootprintInGridSteps
        ? Defaults : nullptr;
}

FGirlSaviorRuntimeExpeditionModule MakeModuleSnapshot(const FGirlSaviorExpeditionAssemblyTemplate& Module,
    const AGirlSaviorExpeditionRoomModule& Defaults, const FVariant& Variant, FName SourceId,
    FGirlSaviorResolvedExpeditionRoom Payload)
{
    FGirlSaviorRuntimeExpeditionModule Snapshot;
    Snapshot.ModuleClass = FSoftClassPath(Module.ModuleClass.ToSoftObjectPath().ToString());
    Snapshot.SourceId = SourceId;
    Snapshot.Payload = MoveTemp(Payload);
    Snapshot.FootprintInGridSteps = Defaults.FootprintInGridSteps;
    Snapshot.AllowedYawQuarterTurns = Defaults.AllowedYawQuarterTurns;
    Snapshot.Openings = Defaults.Openings;
    Snapshot.AllowedActiveOpeningSets = Defaults.AllowedActiveOpeningSets;
    Snapshot.EligibleYawQuarterTurns = Variant.AllowedYawQuarterTurns;
    Snapshot.EligibleActiveOpeningSets = Variant.ActiveOpeningSets;
    if (Variant.PuzzleRole == EPuzzle::Blocking)
    {
        // The gate's activation point is authored immediately inside its local wall.
        const double ActionCenterXCm = Variant.PuzzleAnchors.PrimaryAction.GetLocation().X;
        Snapshot.RequiredPuzzleGateOpeningId = ActionCenterXCm < 0.0 ? TEXT("West") : TEXT("East");
    }
    return Snapshot;
}

void BuildContentModules(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionAssemblyRequest& Request, const FTableRecipe& Recipe, FContent& Content)
{
    Content.Modules.Reserve(Recipe.Slots.Num() * 2);
    Content.Milestones = Recipe.Profile.Milestones;
    auto SlotRequest = Request;
    for (const auto& Row : Recipe.Slots)
    {
        // The slot has already drawn one family. Keep only its highest admitted tier
        // before the spatial planner shuffles the matching modules.
        const int32 FirstModule = Content.Modules.Num();
        const int32 FirstPayload = Content.CompatiblePayloads.Num();
        const bool bTieredSideFamily = IsTieredSideFamily(Row.Slot.RoleId);
        const bool bTrap = GirlSavior::ExpeditionAssembly::IsRuntimeTrapRole(Row.Slot.RoleId);
        const bool bSelectHighestTier = Row.Slot.bAllowsSidePuzzle || bTieredSideFamily || bTrap;
        int32 BestSideTier = 0;
        for (const auto& Variant : Catalog.Variants)
        {
            // A guided prefix reserves straight lanes between its junctions. A turn
            // cannot win the tier draw when neither opening can turn.
            if (bTrap && Variant.Tier == 2 && Row.Slot.RoleId != TEXT("RollingBoulder")
                && Recipe.ReserveDirections.Contains(Row.Slot.SlotId)) { continue; }
            if (!IsRecipeVariant(Row, Variant) || (bSelectHighestTier && Variant.Tier < BestSideTier)
                || (bTieredSideFamily && GetTieredSideVariantTier(Row.Slot.RoleId, Variant.VariantId) != Variant.Tier))
            {
                continue;
            }
            FSlot Slot = Row.Slot;
            if (bTrap) { Slot.bFiniteEncounter = Variant.bFiniteEncounter; }
            Slot.RequiredVariantId = Row.VariantIds.IsEmpty() && !Variant.bMissionTarget && !Variant.bBoss ? NAME_None : Variant.VariantId;
            for (const auto& Module : Catalog.Templates)
            {
                FGirlSaviorResolvedExpeditionRoom Payload;
                if (Module.RegionId != Catalog.RegionId || Module.ModuleClass.IsNull()
                    || (!Row.TemplateIds.IsEmpty() && !Row.TemplateIds.Contains(Module.TemplateId))
                    || !TryResolveRuntimeSlotPayload(SlotRequest, Slot, Variant, Module, Payload))
                {
                    continue;
                }
                const auto* Defaults = ReadModuleDefaults(Module);
                if (!Defaults)
                {
                    continue;
                }
                if (bSelectHighestTier && Variant.Tier > BestSideTier)
                {
                    BestSideTier = Variant.Tier;
                    Content.Modules.SetNum(FirstModule, EAllowShrinking::No);
                    Content.CompatiblePayloads.SetNum(FirstPayload, EAllowShrinking::No);
                }
                Content.Modules.Add(MakeModuleSnapshot(Module, *Defaults, Variant, Row.SourceId, MoveTemp(Payload)));
                if (FGirlSaviorSideChallenge::IsChallenge(Slot.RoleId) || GirlSavior::ExpeditionAssembly::IsRuntimeTrapRole(Slot.RoleId))
                {
                    Content.CompatiblePayloads.AddUnique({Slot.SlotId, FGirlSaviorSideChallenge::Source(Slot.SlotId),
                        Slot.RoleId, Variant.VariantId, FGirlSaviorSideChallenge::Definition(Slot.RoleId)});
                }
                if (Variant.PuzzleRole != EPuzzle::None)
                {
                    Content.CompatiblePayloads.AddUnique({Row.Slot.SlotId, Variant.PuzzleId, Variant.FamilyId,
                        Variant.VariantId, Variant.PuzzleDefinition.ToSoftObjectPath()});
                }
            }
        }
        if (!Row.Slot.TeachingThreatId.IsNone())
        {
            // All teaching rooms precede the fork on both itineraries.
            SlotRequest.Eligibility.KnownThreatIds.Add(Row.Slot.TeachingThreatId);
        }
    }
}

bool HasSmallReturnModules(const FGirlSaviorRuntimeExpeditionPlan& Plan, const FContent& Content)
{
    for (const FName SourceId : {Plan.Milestones.EarlyExitSourceId, Plan.Milestones.FinalExitSourceId})
    {
        const auto* Binding = Plan.RoomBindings.FindByPredicate([SourceId](const auto& Entry) { return Entry.SourceId == SourceId; });
        const auto* Room = Binding ? Plan.Layout.Rooms.FindByPredicate([Binding](const auto& Entry) { return Entry.SlotId == Binding->RoomId; }) : nullptr;
        const auto* Module = Room ? Content.Modules.FindByPredicate([Room](const auto& Entry)
        {
            return Entry.Payload.SlotId == Room->SlotId && Entry.Payload.TemplateId == Room->TemplateId
                && Entry.Payload.VariantId == Room->VariantId;
        }) : nullptr;
        if (!Module)
        {
            return false;
        }
        const FVector2D SizeCm(Module->FootprintInGridSteps.X * Content.ConnectionRules.GridStepCm,
            Module->FootprintInGridSteps.Y * Content.ConnectionRules.GridStepCm);
        if (!SizeCm.Equals(FVector2D(1200.0, 1200.0)))
        {
            return false;
        }
    }
    return true;
}

TArray<FName> GetBlockingVariantOrder(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionAssemblyRequest& Request, int32 RoomCount)
{
    TArray<FName> Order;
    if (!GetRequiredRuntimeExpeditionGateCount(RoomCount)) { return {NAME_None}; }

    FSlot Slot;
    Slot.SlotId = Slot.RoleId = TEXT("Passage");
    Slot.bAllowsBlockingPuzzle = Slot.bRequiresBlockingPuzzle = true;
    TSet<FName> Families;
    for (const FVariant& Variant : Catalog.Variants)
    {
        if (Variant.PuzzleRole != EPuzzle::Blocking || Variant.Tier != 1 || Families.Contains(Variant.FamilyId)
            || !Variant.AllowedSlotRoles.Contains(Slot.RoleId) || !Variant.TemplateIds.Contains(TEXT("Rescue.Room.MediumStraight")))
        {
            continue;
        }
        Slot.RequiredVariantId = Variant.VariantId;
        if (Catalog.Templates.ContainsByPredicate([&](const auto& Module)
        {
            FGirlSaviorResolvedExpeditionRoom Payload;
            return Module.TemplateId == TEXT("Rescue.Room.MediumStraight") && Module.RegionId == Catalog.RegionId
                && !Module.ModuleClass.IsNull() && TryResolveRuntimeSlotPayload(Request, Slot, Variant, Module, Payload);
        }))
        {
            Families.Add(Variant.FamilyId);
            Order.Add(Variant.VariantId);
        }
    }
    FRandomStream FamilyDraw(Request.Seed);
    if (Order.Num() == 2 && FamilyDraw.RandHelper(2) == 1) { Order.Swap(0, 1); }
    return Order;
}

bool TryProjectPuzzles(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FTableRecipe& Recipe,
    const FGirlSaviorRuntimeExpeditionPlan& Plan, TArray<FGirlSaviorResolvedExpeditionPuzzle>& OutPuzzles)
{
    OutPuzzles.Reset();
    for (const auto& Room : Plan.Layout.Rooms)
    {
        const auto* Variant = Catalog.Variants.FindByPredicate([&Room](const auto& Entry) { return Entry.VariantId == Room.VariantId; });
        if (!Variant || Variant->PuzzleRole == EPuzzle::None)
        {
            continue;
        }
        const auto* Row = Recipe.Slots.FindByPredicate([&Room](const auto& Entry) { return Entry.Slot.SlotId == Room.SlotId; });
        const auto* Module = Catalog.Templates.FindByPredicate([&Room](const auto& Entry) { return Entry.TemplateId == Room.TemplateId; });
        FGirlSaviorResolvedExpeditionPuzzle Puzzle;
        if (!Row || !Module || !TryResolveRuntimeSlotPuzzle(
            *Catalog.Standard, Row->Slot, *Variant, *Module, Room, Plan.Layout.Connections, Puzzle))
        {
            return false;
        }
        const bool bBlocking = Puzzle.Role == EPuzzle::Blocking;
        if (OutPuzzles.ContainsByPredicate([&](const auto& Other)
            { return Other.Role == Puzzle.Role || Other.RoomId == Puzzle.RoomId || Other.PuzzleId == Puzzle.PuzzleId; })
            || (bBlocking ? Puzzle.GateConnectionId != Recipe.Profile.PuzzleGateId
                : !Plan.Spurs.ContainsByPredicate([&](const auto& Spur) { return Spur.RoomIds.Last() == Puzzle.RoomId; })))
        {
            return false;
        }
        OutPuzzles.Add(MoveTemp(Puzzle));
    }
    return Recipe.Profile.PuzzleGateId.IsNone() == !OutPuzzles.ContainsByPredicate(
        [](const auto& Row) { return Row.Role == EPuzzle::Blocking; });
}

bool IsPuzzleGateRoom(const FGirlSaviorRuntimeExpeditionPlan& Plan, FName RoomId)
{
    return !Plan.PuzzleGateIds.IsEmpty() && Plan.Layout.Connections.ContainsByPredicate([&](const auto& Link)
    {
        return Link.First.RoomInstanceId == RoomId && Plan.PuzzleGateIds.Contains(Link.ConnectionId);
    });
}

bool IsCompatibleSavedWave(const FSoftObjectPath& Path)
{
    if (Path.IsNull())
    {
        return true;
    }
    const auto* Profile = Cast<UGirlSaviorWaveProfile>(Path.TryLoad());
    return Profile && Profile->IsConfigurationValid();
}

}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
FGirlSaviorRuntimeExpeditionContent BuildMusicalPocketForTest(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionAssemblyRequest& Request)
{
    FTableRecipe Recipe;
    TArray<FGirlSaviorRuntimeExpeditionSlotRule> Rooms;
    ConfigureMusicalPocket(AddSlot(Recipe, Rooms, TEXT("Pocket"), TEXT("SpurPuzzle"), NAME_None));
    FContent Content;
    BuildContentModules(Catalog, Request, Recipe, Content);
    return Content;
}

FGirlSaviorRuntimeExpeditionContent BuildTieredSideSlotForTest(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionAssemblyRequest& Request, bool bTransit, FName FamilyId)
{
    FTableRecipe Recipe;
    TArray<FGirlSaviorRuntimeExpeditionSlotRule> Rooms;
    auto& Row = AddSlot(Recipe, Rooms, FamilyId, FamilyId, NAME_None);
    Row.VariantIds = GetTieredSideVariantIds(AppendName(bTransit ? TEXT("Runtime.Transit.") : TEXT("Runtime."), *FamilyId.ToString()));
    FContent Content;
    BuildContentModules(Catalog, Request, Recipe, Content);
    return Content;
}

FGirlSaviorRuntimeExpeditionContent BuildMirrorSlotForTest(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionAssemblyRequest& Request, bool bTransit)
{
    return BuildTieredSideSlotForTest(Catalog, Request, bTransit, TEXT("MagicMirrors"));
}
#endif

FTableCombatDensity MeasureTableCombatDensity(const FGirlSaviorRuntimeExpeditionPlan& Plan,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, TConstArrayView<FName> Path)
{
    FTableCombatDensity Result;
    for (const auto& Room : Plan.Layout.Rooms)
    {
        if (!Path.IsEmpty() && !Path.Contains(Room.SlotId)) { continue; }
        const FName Role = Room.RoleId;
        Result.OrdinaryRooms += int32(!Room.FiniteEncounterRoles.IsEmpty());
        Result.Challenges += int32(Role == TEXT("SpurPuzzle") || Role == TEXT("ThreeChests")
            || IsTieredSideFamily(Role) || GirlSavior::ExpeditionAssembly::IsRuntimeTrapRole(Role) || IsPuzzleGateRoom(Plan, Room.SlotId));
        const auto* Module = Catalog.Templates.FindByPredicate([&Room](const auto& Row) { return Row.TemplateId == Room.TemplateId; });
        if (!Module || Module->FootprintInGridSteps != FIntPoint(24, 24)) { continue; }
        ++Result.LargeRooms;
        // A preplaced or scripted fight counts for occupied halls, never for the ordinary fight quota.
        Result.CombatRooms += int32(!Room.WaveProfile.IsNull() || Role == TEXT("RequiredEncounter")
            || Role == TEXT("WeaponIntroduction") || Role == TEXT("HuntTarget") || Role == TEXT("RescueArena")
            || FGirlSaviorSideChallenge::IsBattle(Role));
    }
    return Result;
}

FGirlSaviorRouteLoad MeasureTableRouteLoad(const FGirlSaviorRuntimeExpeditionPlan& Plan,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorTableCardSettings& Settings)
{
    FGirlSaviorRouteLoad Result;
    TMap<FName, FGirlSaviorPathLoad> ByRoom;
    ByRoom.Reserve(Plan.Layout.Rooms.Num());
    for (const auto& Room : Plan.Layout.Rooms)
    {
        auto& Cost = ByRoom.Add(Room.SlotId);
        const FName Role = Room.RoleId;
        if (Role == TEXT("TeachPursuer") || Role == TEXT("TeachShooter") || Role == TEXT("TeachCharger")
            || Role == TEXT("WeaponIntroduction")) { Cost.Mandatory = Settings.IntroductionPoints; }
        else if (Role == TEXT("RequiredEncounter")) { Cost.Mandatory = Settings.RequiredEncounterPoints; }
        else if (Role == TEXT("RescueArena")) { Cost.Mandatory = Settings.DefensePoints; }
        else if (Role == TEXT("HuntTarget") || Role == TEXT("SpurElite")) { Cost.Mandatory = Settings.ElitePoints; }
        else if (Role == TEXT("SpurMiniBoss")) { Cost.Mandatory = Settings.MiniBossPoints; }
        else { Cost.Mandatory = Room.FiniteEncounterRoles.Num(); }

        const bool bTrap = GirlSavior::ExpeditionAssembly::IsRuntimeTrapRole(Role);
        const bool bBlocking = IsPuzzleGateRoom(Plan, Room.SlotId);
        if (bBlocking || bTrap || Role == TEXT("SpurPuzzle") || Role == TEXT("ThreeChests") || IsTieredSideFamily(Role))
        {
            const auto* Variant = Catalog.Variants.FindByPredicate([&Room](const auto& Row) { return Row.VariantId == Room.VariantId; });
            if (Variant)
            {
                if (bBlocking) { Cost.Mandatory = Variant->Tier + 1; }
                else { Cost.Optional = Variant->Tier + int32(!bTrap); }
            }
        }
        Result.WholeMap += Cost.Mandatory + Cost.Optional;
    }

    // Only the path through a detour's host can take that detour. Count the return walk once.
    for (const auto& Spur : Plan.Spurs)
    {
        auto& Host = ByRoom.FindChecked(Spur.HostRoomId);
        for (const FName Id : Spur.RoomIds)
        {
            const auto& Room = ByRoom.FindChecked(Id);
            Host.Detours += Room.Mandatory + Room.Optional;
        }
    }
    const auto Sum = [&ByRoom](TConstArrayView<FName> Path)
    {
        FGirlSaviorPathLoad Total;
        for (const FName Id : Path)
        {
            const auto& Room = ByRoom.FindChecked(Id);
            Total.Mandatory += Room.Mandatory;
            Total.Optional += Room.Optional;
            Total.Detours += Room.Detours;
        }
        return Total;
    };
    Result.Primary = Sum(Plan.PrimaryPath);
    Result.Alternate = Sum(Plan.AlternatePath);
    const auto* Early = Plan.Layout.Rooms.FindByPredicate([](const auto& Room) { return Room.RoleId == TEXT("EarlyExit"); });
    if (Early) { Result.Early = Sum(MakeArrayView(Plan.PrimaryPath).Left(Plan.PrimaryPath.Find(Early->SlotId) + 1)); }
    return Result;
}

FTableRouteTurns MeasureTableRouteTurns(const FGirlSaviorRuntimeExpeditionPlan& Plan)
{
    TMap<FName, const FGirlSaviorResolvedExpeditionRoom*> RoomsBySlot;
    RoomsBySlot.Reserve(Plan.Layout.Rooms.Num());
    for (const auto& Room : Plan.Layout.Rooms)
    {
        RoomsBySlot.Add(Room.SlotId, &Room);
    }
    FTableRouteTurns Turns;
    const auto Count = [&](TConstArrayView<FName> Path, FName Host = NAME_None, bool bCountJunctions = false)
    {
        if (Path.Num() < 2)
        {
            return 0;
        }
        const bool bIsSpur = !Host.IsNone();
        auto* From = RoomsBySlot.FindChecked(Path[0]);
        bool bPreviousVertical = bIsSpur && RoomsBySlot.FindChecked(Host)->GridCenter.X == From->GridCenter.X;
        int32 Changes = 0;
        int32 Straight = 0;
        int32 Repeats = 1;
        for (int32 Index = 1; Index < Path.Num(); ++Index)
        {
            const auto* To = RoomsBySlot.FindChecked(Path[Index]);
            const bool bVertical = From->GridCenter.X == To->GridCenter.X;
            const bool bTurn = (bIsSpur || Index > 1) && bPreviousVertical != bVertical;
            if (bTurn)
            {
                ++Changes;
                if (bCountJunctions && Plan.Spurs.ContainsByPredicate([From](const auto& Spur)
                    { return Spur.HostRoomId == From->SlotId; }))
                {
                    ++Turns.Junctions;
                }
            }
            if (!bIsSpur)
            {
                Straight = bTurn ? 1 : Straight + 1;
                Repeats = From->TemplateId == To->TemplateId ? Repeats + 1 : 1;
                Turns.LongestStraight = FMath::Max(Turns.LongestStraight, Straight);
                Turns.LongestRepeat = FMath::Max(Turns.LongestRepeat, Repeats);
            }
            bPreviousVertical = bVertical;
            From = To;
        }
        return Changes;
    };
    Turns.Main = Count(Plan.PrimaryPath, NAME_None, true);
    Turns.Alternate = Count(Plan.AlternatePath);
    for (const auto& Spur : Plan.Spurs) { Turns.BentSpurs += int32(Count(Spur.RoomIds, Spur.HostRoomId) > 0); }
    return Turns;
}

bool IsGeneratedExpeditionShell(const UWorld& World)
{
    const FString Package = UWorld::RemovePIEPrefix(World.GetPackage()->GetName());
    for (const auto& Card : RuntimeCards)
    {
        if (Package == Card.ShellPackage) { return true; }
    }
    return false;
}

namespace
{
struct FMissionGenerationIdentity
{
    FName Mission;
    FSoftObjectPath SaveKey;
    FSoftObjectPath Generation;
};

const TArray<FMissionGenerationIdentity>& GenerationIdentities()
{
    static const auto Identities = []
    {
        TArray<FMissionGenerationIdentity> Result;
        Result.Reserve(UE_ARRAY_COUNT(RuntimeCards));
        for (const auto& Card : RuntimeCards)
        {
            const FString Key = FString::Printf(TEXT("DA_ExpeditionAssembly_%s"), Card.CatalogStem);
            FString Name = FPackageName::GetShortName(Card.ShellPackage);
            Name.RemoveFromEnd(TEXT("Generated"));
            Name = TEXT("DA_Expedition_") + Name;
            Result.Add({FName(Card.Mission),
                FSoftObjectPath(FString::Printf(TEXT("/Game/Data/DataAssets/Expeditions/%s.%s"), *Key, *Key)),
                FSoftObjectPath(FString::Printf(TEXT("/Game/Data/DataAssets/Expeditions/%s.%s:Generation"), *Name, *Name))});
        }
        return Result;
    }();
    return Identities;
}
}

FSoftObjectPath GetMissionCatalogSaveKey(FName MissionId)
{
    for (const auto& Identity : GenerationIdentities())
        if (Identity.Mission == MissionId) return Identity.SaveKey;
    return {};
}

FSoftObjectPath GetCatalogSaveKey(const UGirlSaviorExpeditionAssemblyCatalog* Generation)
{
    if (!Generation) return {};
    const FSoftObjectPath Path(Generation);
    for (const auto& Identity : GenerationIdentities())
        if (Identity.Generation == Path && Generation->MissionId == Identity.Mission) return Identity.SaveKey;
    return Path;
}

FSoftObjectPath GetMissionGenerationPath(const FSoftObjectPath& SaveKey)
{
    for (const auto& Identity : GenerationIdentities())
        if (Identity.SaveKey == SaveKey) return Identity.Generation;
    return SaveKey;
}

UGirlSaviorExpeditionAssemblyCatalog* LoadSavedGeneration(const FSoftObjectPath& SaveKey)
{
    return Cast<UGirlSaviorExpeditionAssemblyCatalog>(GetMissionGenerationPath(SaveKey).TryLoad());
}

bool IsSupportedMissionGeneration(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, EGirlSaviorExpeditionMode Mode)
{
    const auto* Card = FindRuntimeCard(Catalog);
    FContent Content;
    return Card && Card->Mode == Mode && TryInitializeContent(Catalog, *Card, Content);
}

namespace
{
struct FTableGenerationInputs
{
    const FRuntimeCardRegistration* Card = nullptr;
    FContent BaseContent;
    FGirlSaviorTableCardSettings Settings;
    int32 Target = 0;
    FTableRecipe Requirements;
    FFreeRoomPool Pool;
    FFreeRoomPool CombatPool;
    FGirlSaviorExpeditionLaunchBudget SelectionBudget;
    TArray<FName> BlockingVariantOrder;
};

struct FTablePlacementResult
{
    FContent Content;
    FGirlSaviorRuntimeExpeditionPlan Plan;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    bool bBuilt = false;
};
}

struct FExpeditionPlanningJob
{
    TOptional<FTableGenerationInputs> Inputs;
    int32 NextTrial = 0;
    int32 BestPenalty = MAX_int32;
    FGirlSaviorRuntimeExpeditionDiagnostics BestDiagnostics;
    FTableRecipe PendingRecipe;
    TFuture<FTablePlacementResult> PendingFit;
    FGirlSaviorRuntimeExpeditionPlan Plan;
    FContent Content;
    TArray<FGirlSaviorResolvedExpeditionPuzzle> Puzzle;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
};

static bool AdvanceMissionPlanning(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const UGirlSaviorExpeditionCatalog& Table,
    const FGirlSaviorExpeditionAssemblyRequest& Request, int32 MaximumLevel, bool bReplayForResources,
    const FGirlSaviorExpeditionRouteGeometry* PreviousGeometry, FGirlSaviorRuntimeExpeditionPlan& OutPlan,
    FGirlSaviorRuntimeExpeditionContent& OutContent, TArray<FGirlSaviorResolvedExpeditionPuzzle>& OutPuzzles,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics, FExpeditionPlanningJob& Progress, bool bAsync
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    , TFunctionRef<void(const FGirlSaviorRuntimeExpeditionProfile&, bool, bool)> ObserveTerminalFit
#endif
)
{
    if (!Progress.Inputs.IsSet())
    {
        const auto* Card = FindRuntimeCard(Catalog);
        FTableGenerationInputs Inputs;
        if (!Card || !TryInitializeContent(Catalog, *Card, Inputs.BaseContent))
        {
            return RejectRuntimeExpedition(OutDiagnostics, EFailure::Profile, TEXT("Unregistered Table mission"), Catalog.MissionId);
        }
        // RescueLioraGenerated has a 24 m holding room at (-108, -48) m, unlike
        // the other shells at (-180, 0). Keep the same six metre buffer on new fits.
        if (Card->Mode == EMode::HeroineRescue) { Inputs.BaseContent.MinimumGridCorner.X = -90; }
        if (const auto* Entrance = GirlSavior::Passage::FindEntrance(Catalog.MissionId))
        {
            // Derive the projected socket from the same bend as FitSuspendedGallery.
            // A side entrance turns after gallery A. Its home room can lie much closer to the socket.
            const auto Canonical = GirlSavior::Passage::FPath::AtGateway(FTransform::Identity, Entrance->FacesY());
            const FVector2D Origin(Canonical.Camp.GetLocation() - Entrance->Offset() - FVector(7100.,245.,0.));
            Inputs.BaseContent.CampReservationsCm.Add(GirlSavior::Passage::OccupiedCamp(Origin));
            if (Entrance->FacesY())
            {
                const FVector2D Door = Origin + FVector2D(Entrance->Threshold());
                Inputs.BaseContent.CampReservationsCm.Emplace(Door - FVector2D(450.,0.), Door + FVector2D(450.,3250.));
            }
        }
        Inputs.Card = Card;
        Inputs.Settings = bReplayForResources ? Catalog.ReplaySettings : Catalog.TableSettings;
        auto Size = Table.RouteSize;
        int32 LengthLevel = Request.Budget.Progress.HeroLevel;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
        FString ProbeMode;
        FString IsolatedProfile;
        FString ManualMission;
        // The standard progression jumps over 30. Exercise that boundary only in an isolated door fixture.
        if (FParse::Param(FCommandLine::Get(), TEXT("Puzzle69Thirty")) && FParse::Param(FCommandLine::Get(), TEXT("Passage69Puzzles"))
            && FParse::Param(FCommandLine::Get(), TEXT("Passage60Walk"))
            && FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), IsolatedProfile) && !IsolatedProfile.IsEmpty())
        {
            Size.LengthRatioPercent = 100;
            Size.StartingRoomCount = Size.SharedRoomLimit = 30;
        }
        if (((FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGeneratedTableProbe="), ProbeMode) && ProbeMode == TEXT("Generated"))
            || (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorManualTableMission="), ManualMission) && ManualMission == Card->Mission))
            && FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), IsolatedProfile) && !IsolatedProfile.IsEmpty())
        {
            FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorRouteLengthTestLevel="), LengthLevel);
        }
#endif
        const int32 Target = Inputs.Settings.ResolveRoomCount(Size, Card->Mode, bReplayForResources, LengthLevel, MaximumLevel);
        if (Target == 0)
        {
            return RejectRuntimeExpedition(OutDiagnostics, EFailure::Profile, TEXT("No supported physical budget"), Catalog.MissionId);
        }
        const bool bWeaponSearch = Card->Mode == EMode::WeaponSearch;
        if (bWeaponSearch && (Catalog.RequiredWeaponEncounterIds.Num() != 1 || Catalog.RequiredWeaponEncounterIds[0].IsNone()))
        {
            return RejectRuntimeExpedition(OutDiagnostics, EFailure::Profile, TEXT("Missing required encounter"), Catalog.MissionId);
        }
        Inputs.Target = Target;
        Inputs.Requirements = MakeMissionRequirements(*Card, Target,
            bWeaponSearch ? Catalog.RequiredWeaponEncounterIds[0] : NAME_None);
        Inputs.Pool = ResolveFreeRoomPool(Catalog, Request, Inputs.Requirements);
        Inputs.CombatPool = Inputs.Pool;
        Inputs.CombatPool.bSupplies = Inputs.CombatPool.bRiskSupplies = Inputs.CombatPool.bFloor = Inputs.CombatPool.bSlime = false;
        Inputs.CombatPool.bSlipperyFloor = false;
        Inputs.CombatPool.bDuckCurse = false;
        Inputs.CombatPool.bRollingBoulder = false;
        Inputs.CombatPool.TransitPuzzles.Reset();
        // Owned locations draw free rooms from Gathering. The checkpoint retains the weapon location's mission binding.
        FGirlSaviorExpeditionLaunchBudget ReplayBudget;
        if (bReplayForResources)
        {
            FGirlSaviorExpeditionTypeSnapshot Gathering;
            FText Error;
            if (!Table.TryResolveDepartureType(EMode::ResourceGathering, Gathering, Error) || !Gathering.IsValid())
            {
                return RejectRuntimeExpedition(OutDiagnostics, EFailure::Profile, TEXT("Missing Gathering replay profile"), Catalog.MissionId);
            }
            ReplayBudget = GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Gathering, Request.Budget.Progress);
        }
        Inputs.SelectionBudget = bReplayForResources ? MoveTemp(ReplayBudget) : Request.Budget;
        Inputs.BlockingVariantOrder = GetBlockingVariantOrder(Catalog, Request, Target);
        if (Inputs.BlockingVariantOrder.IsEmpty() || Inputs.Pool.TerminalFamilies.IsEmpty())
        {
            return RejectRuntimeExpedition(OutDiagnostics, EFailure::Dependency, Inputs.BlockingVariantOrder.IsEmpty()
                ? TEXT("No compatible shared puzzle gate") : TEXT("No compatible terminal puzzle"), Catalog.MissionId);
        }
        Progress.Inputs.Emplace(MoveTemp(Inputs));
    }
    const auto& Inputs = Progress.Inputs.GetValue();
    const auto& Settings = Inputs.Settings;
    const int32 Target = Inputs.Target;
    int32& BestPenalty = Progress.BestPenalty;
    auto& BestDiagnostics = Progress.BestDiagnostics;
    const int32 FreeAttempts = Target > 20 ? 10 : 4;
    constexpr int32 GuidedAttempts = 5;
    constexpr int32 ReserveAttempts = 4;
    const int32 ReserveStart = FreeAttempts + GuidedAttempts;
    const int32 NormalAttempts = ReserveStart + ReserveAttempts;
    // A compact fork can be harder to fit than the large reserve. Give sparse
    // maps another bounded pass before accepting the best playable fallback.
    const int32 DensityRetries = Target <= 20 ? 40 : 16;
    const auto& BlockingVariantOrder = Inputs.BlockingVariantOrder;
    const int32 AttemptsPerVariant = NormalAttempts + DensityRetries;
    for (int32& Trial = Progress.NextTrial; Trial < BlockingVariantOrder.Num() * AttemptsPerVariant; ++Trial)
    {
        const int32 Attempt = Trial % AttemptsPerVariant;
        if (Attempt == 0 && BestPenalty != MAX_int32) { break; }
        if (Attempt >= NormalAttempts && BestPenalty != MAX_int32) { break; }
        const FName BlockingVariant = BlockingVariantOrder[Trial / AttemptsPerVariant];
        const bool bBlocking = !BlockingVariant.IsNone();
        const bool bGuided = Attempt >= FreeAttempts && Attempt < NormalAttempts;
        // A straight-only compact event can force a corridor. Also try full-size turns
        // before prescribing directions for loop closure.
        const bool bFullSize = bGuided || (Target > 20 && Attempt >= 5 && Attempt < FreeAttempts);
        // Only drop optional rolls after exhausting the regular draws. Keep every mission
        // objective, optional dead end and guaranteed reward, at the same physical size.
        const bool bCombatReserve = Attempt >= NormalAttempts + DensityRetries / 2
            || (Attempt >= NormalAttempts - 2 && Attempt < NormalAttempts && BestPenalty == MAX_int32);
        FTableRecipe Recipe;
        FContent Content;
        FGirlSaviorRuntimeExpeditionPlan Candidate;
        FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
        bool bBuilt;
        if (Progress.PendingFit.IsValid())
        {
            FTablePlacementResult Fit = Progress.PendingFit.Consume();
            Recipe = MoveTemp(Progress.PendingRecipe);
            Content = MoveTemp(Fit.Content);
            Candidate = MoveTemp(Fit.Plan);
            Diagnostics = MoveTemp(Fit.Diagnostics);
            bBuilt = Fit.bBuilt;
        }
        else
        {
            FGirlSaviorRuntimeExpeditionRequest Planning;
            const auto& Pool = bCombatReserve ? Inputs.CombatPool : Inputs.Pool;
            // Small forks can afford only a compact terminal. Exhaust the eligible families
            // once with combat approaches before rejecting the selected size.
            FFreeRoomPool SingleTerminalPool;
            const int32 Remaining = AttemptsPerVariant - Attempt;
            const bool bSingleTerminalRetry = ResolveScalableExpeditionDeadEndCount(Target) == 1
                && Attempt >= NormalAttempts + DensityRetries / 2;
            if (bSingleTerminalRetry)
            {
                SingleTerminalPool = Pool;
                const int32 Start = FRandomStream(Request.Seed).RandHelper(Pool.TerminalFamilies.Num());
                SingleTerminalPool.TerminalFamilies = {Pool.TerminalFamilies[(Start + Remaining - 1) % Pool.TerminalFamilies.Num()]};
            }
            Recipe = MakeTableRecipe(Inputs.Requirements, Inputs.Card->RoomPrefix, Target, int32(uint32(Request.Seed) + uint32(Attempt) * 0x9E3779B9u),
                Settings, Inputs.SelectionBudget, bSingleTerminalRetry ? SingleTerminalPool : Pool, bFullSize,
                bGuided && Attempt >= ReserveStart, BlockingVariant);
            if (!Settings.AllowsPaths(Recipe.Profile.PrimaryPathRoomCount, Recipe.Profile.AlternatePathRoomCount))
            {
                continue;
            }
            Content = Inputs.BaseContent;
            // First allow free placement. The final attempts protect space for the complete loop and all spurs.
            if (bGuided) { Content.ReservedPassageDirections = MoveTemp(Recipe.ReserveDirections); }
            BuildContentModules(Catalog, Request, Recipe, Content);
            Planning.RegionId = Catalog.RegionId;
            Planning.Assembly = Request;
            Planning.Profile = Recipe.Profile;
            Planning.MaxHeroLevel = MaximumLevel;
            if (Target > 20) { Planning.MaximumAttempts = Attempt == 0 ? 2 : 1; }
            if (PreviousGeometry)
            {
                Planning.PreviousGeometry = *PreviousGeometry;
            }
            if (Recipe.bNorthArenaExit)
            {
                const auto& End = Planning.Profile.Suffix;
                Content.ReservedPassageDirections.FindOrAdd(End[End.Num() - 2].RoomId).Add(End.Last().RoomId, FIntPoint(0, 1));
            }
            if (bAsync)
            {
                Progress.PendingRecipe = MoveTemp(Recipe);
                Progress.PendingFit = Async(EAsyncExecution::ThreadPool,
                    [Planning = MoveTemp(Planning), Content = MoveTemp(Content)]() mutable
                    {
                        TRACE_CPUPROFILER_EVENT_SCOPE(GS61_FitWorker);
                        FTablePlacementResult Fit;
                        Fit.Content = MoveTemp(Content);
                        Fit.bBuilt = TryBuildRuntimeExpeditionPlan(Planning, Fit.Content, Fit.Plan, Fit.Diagnostics);
                        return Fit;
                    });
                return false;
            }
            bBuilt = TryBuildRuntimeExpeditionPlan(Planning, Content, Candidate, Diagnostics);
        }
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
        ObserveTerminalFit(Recipe.Profile, bBuilt, (bGuided && Attempt >= ReserveStart) || bCombatReserve);
#endif
        Diagnostics.Attempts += OutDiagnostics.Attempts;
        Diagnostics.ExaminedPlacements += OutDiagnostics.ExaminedPlacements;
        OutDiagnostics = MoveTemp(Diagnostics);
        if (!bBuilt)
        {
            if (OutDiagnostics.Failure == EFailure::Dependency)
            {
                if (BestPenalty != MAX_int32) { break; }
                if (bBlocking)
                {
                    Trial += AttemptsPerVariant - Attempt - 1;
                    continue;
                }
                return false;
            }
            continue;
        }
        const auto Turns = MeasureTableRouteTurns(Candidate);
        if (!Turns.SupportsRoute(Candidate))
        {
            RejectRuntimeExpedition(OutDiagnostics, EFailure::Placement, TEXT("Missing main or detour turns"), Catalog.MissionId);
            continue;
        }
        // Long uninterrupted corridors and runs of the same template are independent.
        // Prefer a new fit, but never lose a valid departure when the catalog is constrained.
        const auto Density = MeasureTableCombatDensity(Candidate, Catalog);
        const auto MeetsQuota = [](const FTableCombatDensity& Counts) { return Counts.OrdinaryRooms >= 2 * Counts.Challenges; };
        if (!Density.HasMajority() || !MeetsQuota(Density) || !MeetsQuota(MeasureTableCombatDensity(Candidate, Catalog, Candidate.PrimaryPath))
            || (!Candidate.AlternatePath.IsEmpty() && !MeetsQuota(MeasureTableCombatDensity(Candidate, Catalog, Candidate.AlternatePath))))
        {
            RejectRuntimeExpedition(OutDiagnostics, EFailure::Placement, TEXT("Insufficient ordinary fights for challenges"), Catalog.MissionId);
            continue;
        }
        const int32 Penalty = 2 * FMath::Max(0, Turns.LongestStraight - 4)
            + FMath::Max(0, Turns.LongestRepeat - 2);
        if (Penalty >= BestPenalty) { continue; }
        TArray<FGirlSaviorResolvedExpeditionPuzzle> Puzzle;
        if (!HasSmallReturnModules(Candidate, Content) || !TryProjectPuzzles(Catalog, Recipe, Candidate, Puzzle))
        {
            RejectRuntimeExpedition(OutDiagnostics, EFailure::Dependency, TEXT("Missing returns or invalid puzzle anchors"), Catalog.MissionId);
            continue;
        }
        BestPenalty = Penalty;
        Candidate.bUsedPlacementReserve = (bGuided && Attempt >= ReserveStart) || bCombatReserve;
        BestDiagnostics = OutDiagnostics;
        OutPuzzles = MoveTemp(Puzzle);
        OutContent = MoveTemp(Content);
        OutPlan = MoveTemp(Candidate);
        if (Penalty == 0) { break; }
    }
    if (BestPenalty == MAX_int32)
    {
        if (OutDiagnostics.Reason.IsEmpty())
        {
            RejectRuntimeExpedition(OutDiagnostics, EFailure::Profile, TEXT("Mandatory rooms exceed the selected route budget"), Catalog.MissionId);
        }
        return false;
    }
    BestDiagnostics.Attempts = OutDiagnostics.Attempts;
    BestDiagnostics.ExaminedPlacements = OutDiagnostics.ExaminedPlacements;
    OutDiagnostics = MoveTemp(BestDiagnostics);
    OutPlan.Load = MeasureTableRouteLoad(OutPlan, Catalog, Settings);
    return true;
}

bool TryBuildMissionRoute(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const UGirlSaviorExpeditionCatalog& Table,
    const FGirlSaviorExpeditionAssemblyRequest& Request, int32 MaximumLevel, bool bReplayForResources,
    const FGirlSaviorExpeditionRouteGeometry* PreviousGeometry, FGirlSaviorRuntimeExpeditionPlan& OutPlan,
    FGirlSaviorRuntimeExpeditionContent& OutContent, TArray<FGirlSaviorResolvedExpeditionPuzzle>& OutPuzzles,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    , TFunctionRef<void(const FGirlSaviorRuntimeExpeditionProfile&, bool, bool)> ObserveTerminalFit
#endif
)
{
    OutPlan = {};
    OutContent = {};
    OutPuzzles.Reset();
    OutDiagnostics = {};
    FExpeditionPlanningJob Progress;
    return AdvanceMissionPlanning(Catalog, Table, Request, MaximumLevel, bReplayForResources, PreviousGeometry,
        OutPlan, OutContent, OutPuzzles, OutDiagnostics, Progress, false
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
        , ObserveTerminalFit
#endif
    );
}

EExpeditionPlanningStatus PollMissionRoute(TSharedPtr<FExpeditionPlanningJob>& InOutJob,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const UGirlSaviorExpeditionCatalog& Table,
    const FGirlSaviorExpeditionAssemblyRequest& Request, int32 MaximumLevel, bool bReplayForResources,
    const FGirlSaviorExpeditionRouteGeometry* PreviousGeometry, FGirlSaviorRuntimeExpeditionPlan& OutPlan,
    FGirlSaviorRuntimeExpeditionContent& OutContent, TArray<FGirlSaviorResolvedExpeditionPuzzle>& OutPuzzles,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(GS61_PlanPoll);
    check(IsInGameThread());
    if (!InOutJob)
    {
        InOutJob = MakeShared<FExpeditionPlanningJob>();
    }
    auto& Job = *InOutJob;
    if (Job.PendingFit.IsValid() && !Job.PendingFit.IsReady())
    {
        return EExpeditionPlanningStatus::Pending;
    }
    const bool bBuilt = AdvanceMissionPlanning(Catalog, Table, Request, MaximumLevel, bReplayForResources,
        PreviousGeometry, Job.Plan, Job.Content, Job.Puzzle, Job.Diagnostics, Job, true
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
        , [](const FGirlSaviorRuntimeExpeditionProfile&, bool, bool) {}
#endif
    );
    if (!bBuilt && Job.PendingFit.IsValid())
    {
        return EExpeditionPlanningStatus::Pending;
    }
    OutPlan = MoveTemp(Job.Plan);
    OutContent = MoveTemp(Job.Content);
    OutPuzzles = MoveTemp(Job.Puzzle);
    OutDiagnostics = MoveTemp(Job.Diagnostics);
    InOutJob.Reset();
    return bBuilt ? EExpeditionPlanningStatus::Ready : EExpeditionPlanningStatus::Failed;
}

bool TryReadRuntimeExpeditionContent(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionCheckpoint& Checkpoint, FGirlSaviorRuntimeExpeditionContent& OutContent,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics)
{
    OutContent = {};
    OutDiagnostics = {};
    const auto& Route = Checkpoint.Route;
    const auto& Runtime = Route.Runtime;
    const auto& Assembly = Route.Assembly;
    const auto* Card = FindRuntimeCard(Catalog);
    const bool bV1Profile = Runtime.ProfileId == LioraProfileId || Runtime.ProfileId == ReconProfileId;
    const FName RouteObjective = Runtime.Mode == EMode::WeaponSearch ? Checkpoint.Launch.RewardWeaponId : Checkpoint.Objective.ObjectiveId;
    FContent Content;
    if (!Card || !Route.IsRuntimeGenerated() || Runtime.ProfileId != (Runtime.ProfileRevision >= FirstTableRevision ? AppendName(TEXT("Runtime.Table."), Card->Mission) : GetEarlierProceduralProfileId(*Card))
        || (Runtime.ProfileRevision != TableRevision && Runtime.ProfileRevision != FirstTableRevision
            && Runtime.ProfileRevision != CompactRevision && Runtime.ProfileRevision != 2 && !(bV1Profile && Runtime.ProfileRevision == 1))
        || Runtime.Mode != Card->Mode || (Runtime.ProfileRevision < FirstTableRevision && !Runtime.SideContent.IsEmpty())
        || !TryInitializeContent(Catalog, *Card, Content) || Assembly.Catalog != Content.Catalog
        || Assembly.CatalogRevision != Content.Revision || Checkpoint.MissionId != Content.MissionId
        || RouteObjective != Content.ObjectiveId || Runtime.RegionId != Content.RegionId)
    {
        return RejectRuntimeExpedition(OutDiagnostics, EFailure::Profile, TEXT("The saved compact profile or its dependencies are unavailable"), Runtime.ProfileId);
    }
    Content.Milestones = {Runtime.OrderedMilestoneSourceIds, Runtime.StartSourceId, Runtime.EarlyExitSourceId,
        Runtime.ObjectiveSourceId, Runtime.FinalExitSourceId, Runtime.FinalGateId};
    if (Content.Milestones != GetCardMilestones(*Card))
    {
        return RejectRuntimeExpedition(OutDiagnostics, EFailure::Progression, TEXT("The saved milestones do not match the mission contract"), Runtime.ProfileId);
    }

    TArray<FGirlSaviorResolvedExpeditionConnection> Links;
    for (const auto& Link : Route.Connections)
    {
        Links.Add({Link.ConnectionId, Link.First, Link.Second, Link.InsertKind, Link.GatePurpose});
    }
    for (const auto& Saved : Route.Rooms)
    {
        const auto* Binding = Runtime.RoomBindings.FindByPredicate([&Saved](const auto& Entry) { return Entry.RoomId == Saved.RoomId; });
        const auto* Module = Catalog.Templates.FindByPredicate([&Saved](const auto& Entry) { return Entry.TemplateId == Saved.TemplateId; });
        const auto* Variant = Catalog.Variants.FindByPredicate([&Saved](const auto& Entry) { return Entry.VariantId == Saved.VariantId; });
        const auto* Defaults = Module ? ReadModuleDefaults(*Module) : nullptr;
        if (!Binding || !Module || !Variant || !Defaults || FSoftObjectPath(Defaults->GetClass()) != Binding->ModuleClass
            || Module->RegionId != Content.RegionId
            || !Variant->TemplateIds.Contains(Saved.TemplateId)
            || (!Variant->AllowedSlotRoles.IsEmpty() && !Variant->AllowedSlotRoles.Contains(Saved.RoleId))
            || Variant->bFiniteEncounter == Saved.FiniteEncounterRoles.IsEmpty()
            || Variant->WaveProfile.ToSoftObjectPath() != Saved.WaveProfile
            || Variant->ActiveRescueWaveProfile.ToSoftObjectPath() != Saved.ActiveRescueWaveProfile
            || !IsCompatibleSavedWave(Saved.WaveProfile) || !IsCompatibleSavedWave(Saved.ActiveRescueWaveProfile))
        {
            return RejectRuntimeExpedition(OutDiagnostics, EFailure::Dependency, TEXT("The saved room module or wave binding is unavailable"), Saved.RoomId);
        }

        auto Room = RestoreRoomPlacement(Saved);
        const auto* SavedPuzzle = Runtime.Puzzles.FindByPredicate([&Saved](const auto& Entry) { return Entry.RoomId == Saved.RoomId; });
        if (Runtime.ProfileRevision >= FirstTableRevision && GirlSavior::ExpeditionAssembly::IsRuntimeTrapRole(Saved.RoleId))
        {
            const FName ExpectedCache = Saved.VariantId.ToString().EndsWith(TEXT(".Trial"))
                ? FGirlSaviorSideChallenge::Cache(Saved.RoomId) : NAME_None;
            if (!Runtime.SideContent.ContainsByPredicate([&](const auto& Row)
                { return Row.RoomId == Saved.RoomId && Row.Kind == EGirlSaviorRuntimeCheckpointSideContentKind::Trap
                    && Row.RewardCacheId == ExpectedCache && Row.VariantId == Saved.VariantId
                    && Row.FamilyId == Saved.RoleId
                    && (Saved.RoleId != TEXT("StickySlime") || AGirlSaviorStickySlime::IsValidRecordedState(Row))
                    && (Saved.RoleId != TEXT("SlipperyFloor") || AGirlSaviorSlipperyFloor::IsValidRecordedState(Row))
                    && (Saved.RoleId != TEXT("DuckCurse") || AGirlSaviorDuckCurse::IsValidRecordedState(Row))
                    && (Saved.RoleId != TEXT("RollingBoulder") || AGirlSaviorRollingBoulder::IsValidRecordedState(Row)); }))
            {
                return RejectRuntimeExpedition(OutDiagnostics, EFailure::Dependency, TEXT("Missing trap state"), Saved.RoomId);
            }
            Content.CompatiblePayloads.Add({Saved.RoomId, FGirlSaviorSideChallenge::Source(Saved.RoomId), Saved.RoleId,
                Saved.VariantId, FGirlSaviorSideChallenge::Definition(Saved.RoleId)});
        }
        else if (Runtime.ProfileRevision >= FirstTableRevision && FGirlSaviorSideChallenge::IsChallenge(Saved.RoleId))
        {
            const bool bBattle = FGirlSaviorSideChallenge::IsBattle(Saved.RoleId);
            const auto* Side = Runtime.SideContent.FindByPredicate([&Saved](const auto& Entry) { return Entry.RoomId == Saved.RoomId; });
            const FName RewardId = FGirlSaviorSideChallenge::Cache(Saved.RoomId);
            const bool bMirrors = Saved.RoleId == TEXT("MagicMirrors");
            const bool bGallery = Saved.RoleId == TEXT("MagicShootingGallery");
            const bool bTieredSideFamily = IsTieredSideFamily(Saved.RoleId);
            const int32 PuzzleTier = bTieredSideFamily ? GetTieredSideVariantTier(Saved.RoleId, Saved.VariantId) : 1;
            if ((bBattle ? (!Side || SavedPuzzle || Side->RewardCacheId != RewardId)
                : (!SavedPuzzle || Side || SavedPuzzle->CacheId != RewardId || SavedPuzzle->Tier != PuzzleTier))
                || (bTieredSideFamily && (PuzzleTier < 1 || PuzzleTier != Variant->Tier
                    || SavedPuzzle->FamilyId != Saved.RoleId || SavedPuzzle->VariantId != Saved.VariantId
                    || SavedPuzzle->PuzzleId != FGirlSaviorSideChallenge::Source(Saved.RoomId)
                    || SavedPuzzle->Definition != FGirlSaviorSideChallenge::Definition(Saved.RoleId)
                    || SavedPuzzle->Role != EPuzzle::Side))
                || (bGallery && (SavedPuzzle->SwitchMask != 0 || SavedPuzzle->ErrorCount != 0
                    || SavedPuzzle->bHintUnlocked || SavedPuzzle->bHintRevealed))
                || (bMirrors && (!Mirrors::IsValidPose(PuzzleTier, SavedPuzzle->SwitchMask)
                    || Mirrors::Trace(PuzzleTier, SavedPuzzle->SwitchMask).IsSolved(PuzzleTier) != SavedPuzzle->bSolved))
                || (bBattle && !Runtime.Spurs.ContainsByPredicate([&Saved](const auto& Spur)
                    { return !Spur.RoomIds.IsEmpty() && Spur.RoomIds.Last() == Saved.RoomId; })))
            {
                return RejectRuntimeExpedition(OutDiagnostics, EFailure::Dependency, TEXT("Missing side challenge"), Saved.RoomId);
            }
            Content.CompatiblePayloads.Add({Saved.RoomId, FGirlSaviorSideChallenge::Source(Saved.RoomId), Saved.RoleId,
                Saved.VariantId, FGirlSaviorSideChallenge::Definition(Saved.RoleId)});
        }
        else if (SavedPuzzle || Variant->PuzzleRole != EPuzzle::None)
        {
            FSlot Slot;
            Slot.SlotId = Saved.RoomId;
            Slot.PuzzleGateConnectionId = SavedPuzzle ? SavedPuzzle->GateConnectionId : NAME_None;
            Slot.bRequiresBlockingPuzzle = Variant->PuzzleRole == EPuzzle::Blocking;
            FGirlSaviorResolvedExpeditionPuzzle CompatiblePuzzle;
            if (!SavedPuzzle || !TryResolveRuntimeSlotPuzzle(*Catalog.Standard, Slot, *Variant, *Module, Room, Links, CompatiblePuzzle)
                || SavedPuzzle->PuzzleId != CompatiblePuzzle.PuzzleId || SavedPuzzle->FamilyId != CompatiblePuzzle.FamilyId
                || SavedPuzzle->VariantId != CompatiblePuzzle.VariantId || SavedPuzzle->Definition != CompatiblePuzzle.Definition
                || SavedPuzzle->Role != CompatiblePuzzle.Role || SavedPuzzle->Tier != CompatiblePuzzle.Tier
                || SavedPuzzle->CacheId != CompatiblePuzzle.CacheId || SavedPuzzle->GateConnectionId != CompatiblePuzzle.GateConnectionId)
            {
                return RejectRuntimeExpedition(OutDiagnostics, EFailure::Dependency, TEXT("The saved puzzle dependency is unavailable"), Saved.RoomId);
            }
            Content.CompatiblePayloads.Add({Saved.RoomId, SavedPuzzle->PuzzleId, SavedPuzzle->FamilyId,
                SavedPuzzle->VariantId, SavedPuzzle->Definition});
        }

        if (Runtime.ProfileRevision >= 2 && (Binding->SourceId == Runtime.EarlyExitSourceId || Binding->SourceId == Runtime.FinalExitSourceId)
            && Module->FootprintInGridSteps != FIntPoint(12, 12))
        {
            return RejectRuntimeExpedition(OutDiagnostics, EFailure::Dependency, TEXT("The saved return module is incompatible"), Saved.RoomId);
        }
        Content.Modules.Add(MakeModuleSnapshot(*Module, *Defaults, *Variant, Binding->SourceId, MoveTemp(Room)));
    }
    OutContent = MoveTemp(Content);
    return true;
}
}
