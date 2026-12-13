#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"

#include "Dom/JsonObject.h"
#include "Misc/PackageName.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

#if !UE_BUILD_SHIPPING
#include "HAL/FileManager.h"
#include "HAL/PlatformFile.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#endif

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
constexpr int32 LegacyLayoutRecordSchemaVersion = 1;
constexpr int32 MaxFiniteEncounterMembers = 6;
constexpr int32 MaxLegacyRooms = 32;
constexpr int32 MaxLegacyConnections = 256;
constexpr int32 MaxLegacyOpeningsPerRoom = 16;
constexpr int32 MaxLegacySources = 512;
constexpr int32 MaxLegacyEligibilityIds = 512;
constexpr int32 MaxLegacyPuzzleInputs = 6;
constexpr int32 MaxLegacyPuzzleAwards = 2;
constexpr int32 MaxLegacyJsonNesting = 16;
constexpr int32 MaxLegacyJsonStructuralTokens = 64 * 1024;
constexpr int32 MaxLegacyJsonFreeTextCharacters = 16 * 1024;

// Each bounded row can contain several NAME_SIZE spellings. Allow up to six
// bytes per character for JSON escapes, plus markup and the type snapshot.
constexpr int32 MaxLegacyJsonFileBytes = 32 * 1024 * 1024;
constexpr int32 MaxLegacyJsonCharacters = MaxLegacyJsonFileBytes;

bool CheckLegacyJsonEnvelope(FStringView Json, FString& OutError)
{
    if (Json.IsEmpty() || Json.Len() > MaxLegacyJsonCharacters)
    {
        OutError = TEXT("Expedition layout JSON character count outside its allowed range");
        return false;
    }

    int32 Depth = 0;
    int32 StructuralTokens = 0;
    bool bInString = false;
    bool bEscaped = false;
    for (const TCHAR Character : Json)
    {
        if (Character == TCHAR(0))
        {
            OutError = TEXT("Expedition layout JSON contains a null character");
            return false;
        }
        if (bInString)
        {
            if (bEscaped)
            {
                bEscaped = false;
            }
            else if (Character == TEXT('\\'))
            {
                bEscaped = true;
            }
            else if (Character == TEXT('"'))
            {
                bInString = false;
            }
            continue;
        }
        if (Character == TEXT('"'))
        {
            bInString = true;
        }
        else if (Character == TEXT('{') || Character == TEXT('['))
        {
            if (++Depth > MaxLegacyJsonNesting)
            {
                OutError = TEXT("Expedition layout JSON exceeds the nesting limit");
                return false;
            }
            ++StructuralTokens;
        }
        else if (Character == TEXT('}') || Character == TEXT(']'))
        {
            if (--Depth < 0)
            {
                OutError = TEXT("Expedition layout JSON has an unmatched closing delimiter");
                return false;
            }
        }
        else if (Character == TEXT(',') || Character == TEXT(':'))
        {
            ++StructuralTokens;
        }
        if (StructuralTokens > MaxLegacyJsonStructuralTokens)
        {
            OutError = TEXT("Expedition layout JSON exceeds the structural token limit");
            return false;
        }
    }
    // Let the JSON reader validate syntax and matching delimiter types.
    return true;
}

// Keep the field names, types and bounds shared between reading and writing.
template<bool bReading>
class TLayoutRecordJson
{
    using FJsonArray = TArray<TSharedPtr<FJsonValue>>;

public:
    TLayoutRecordJson(FJsonObject& InObject, FString& InError, FString InLocation)
        : Object(InObject), Error(InError), Location(MoveTemp(InLocation))
    {
    }

    void String(const TCHAR* Field, FString& Value, int32 MaximumCharacters = NAME_SIZE - 1)
    {
        if constexpr (bReading)
        {
            const auto Node = ReadField(Field, EJson::String);
            if (Node)
            {
                if (Node->AsString().Len() > MaximumCharacters)
                {
                    Reject(Field, TEXT("string exceeds its character limit"));
                    return;
                }
                Value = Node->AsString();
            }
        }
        else
        {
            Object.SetStringField(Field, Value);
        }
    }

    void Id(const TCHAR* Field, FName& Value, bool bAllowEmpty = false)
    {
        FString Spelling = Value.IsNone() ? FString() : Value.ToString();
        String(Field, Spelling);
        DecodeId(Field, Spelling, Value, bAllowEmpty);
    }

    void AssetPath(const TCHAR* Field, FSoftObjectPath& Path, bool bAllowEmpty = false)
    {
        FString Spelling = Path.ToString();
        String(Field, Spelling);
        if (!Error.IsEmpty())
        {
            return;
        }
        if (Spelling.IsEmpty())
        {
            if (!bAllowEmpty)
            {
                Reject(Field, TEXT("expected a nonempty asset path"));
            }
            return;
        }
        // Check syntax without resolving assets or requiring their mount points to be installed.
        const FStringView PathText(Spelling);
        int32 ObjectSeparator = INDEX_NONE;
        int32 NullIndex = INDEX_NONE;
        if (PathText.Len() >= NAME_SIZE || PathText.FindChar(TCHAR(0), NullIndex)
            || !PathText.FindChar(TEXT('.'), ObjectSeparator)
            || !FPackageName::IsValidTextForLongPackageName(PathText.Left(ObjectSeparator)))
        {
            Reject(Field, TEXT("expected an absolute asset path"));
            return;
        }
        const FStringView AssetName = PathText.Mid(ObjectSeparator + 1);
        if (AssetName.IsEmpty() || !FName::IsValidXName(AssetName, INVALID_OBJECTNAME_CHARACTERS))
        {
            Reject(Field, TEXT("expected an asset name"));
            return;
        }
        if constexpr (bReading)
        {
            Path = FSoftObjectPath(Spelling);
        }
        if (!Path.IsValid() || !Path.ToString().Equals(Spelling, ESearchCase::IgnoreCase))
        {
            Reject(Field, TEXT("expected a canonical asset path"));
        }
    }

    void Boolean(const TCHAR* Field, bool& Value)
    {
        if constexpr (bReading)
        {
            const auto Node = ReadField(Field, EJson::Boolean);
            if (Node)
            {
                Value = Node->AsBool();
            }
        }
        else
        {
            Object.SetBoolField(Field, Value);
        }
    }

    void Number(const TCHAR* Field, double& Value, double Minimum, double Maximum = TNumericLimits<double>::Max())
    {
        if constexpr (bReading)
        {
            const auto Node = ReadField(Field, EJson::Number);
            if (Node)
            {
                Value = Node->AsNumber();
            }
        }
        if (!FMath::IsFinite(Value) || Value < Minimum || Value > Maximum)
        {
            Reject(Field, TEXT("number outside its allowed range"));
        }
        else if constexpr (!bReading)
        {
            Object.SetNumberField(Field, Value);
        }
    }

    void Integer(const TCHAR* Field, int32& Value, int32 Minimum = MIN_int32, int32 Maximum = MAX_int32)
    {
        double NumberValue = Value;
        Number(Field, NumberValue, Minimum, Maximum);
        if (Error.IsEmpty() && NumberValue != FMath::TruncToDouble(NumberValue))
        {
            Reject(Field, TEXT("expected an integer"));
        }
        if constexpr (bReading)
        {
            if (Error.IsEmpty())
            {
                Value = static_cast<int32>(NumberValue);
            }
        }
    }

    template<typename TEnum>
    void Enum(const TCHAR* Field, TEnum& Value, TEnum LastValue)
    {
        int32 Ordinal = static_cast<int32>(Value);
        Integer(Field, Ordinal, 0, static_cast<int32>(LastValue));
        if constexpr (bReading)
        {
            Value = static_cast<TEnum>(Ordinal);
        }
    }

    void OrderedIds(const TCHAR* Field, TArray<FName>& Ids, int32 MaximumCount)
    {
        if constexpr (bReading)
        {
            const auto Node = ReadField(Field, EJson::Array);
            if (!Node)
            {
                return;
            }
            if (Node->AsArray().Num() > MaximumCount)
            {
                Reject(Field, TEXT("too many IDs"));
                return;
            }
            for (const auto& Item : Node->AsArray())
            {
                if (!Item || Item->Type != EJson::String)
                {
                    Reject(Field, TEXT("expected an array of IDs"));
                    return;
                }
                DecodeId(Field, Item->AsString(), Ids.AddDefaulted_GetRef(), false);
                if (HasError())
                {
                    return;
                }
            }
        }
        else
        {
            if (Ids.Num() > MaximumCount)
            {
                Reject(Field, TEXT("too many IDs"));
                return;
            }
            FJsonArray Array;
            for (FName Id : Ids)
            {
                const FString Spelling = Id.ToString();
                DecodeId(Field, Spelling, Id, false);
                Array.Add(MakeShared<FJsonValueString>(Spelling));
            }
            Object.SetArrayField(Field, Array);
        }
    }

    void Ids(const TCHAR* Field, TArray<FName>& Ids, int32 MaximumCount)
    {
        if constexpr (!bReading)
        {
            Ids.Sort(FNameLexicalLess());
        }
        OrderedIds(Field, Ids, bReading ? MaximumCount : MAX_int32);
        if constexpr (bReading)
        {
            Ids.Sort(FNameLexicalLess());
        }
        for (int32 Index = 1; Index < Ids.Num(); ++Index)
        {
            if (Ids[Index - 1] == Ids[Index])
            {
                Reject(Field, TEXT("duplicate ID"));
                return;
            }
        }
    }

    void IdSet(const TCHAR* Field, TSet<FName>& Set)
    {
        TArray<FName> SortedIds = Set.Array();
        Ids(Field, SortedIds, MaxLegacyEligibilityIds);
        if constexpr (bReading)
        {
            Set.Append(SortedIds);
        }
    }

    template<typename RowType, typename Transfer>
    void Row(const TCHAR* Field, RowType& Data, Transfer TransferFields)
    {
        TSharedPtr<FJsonObject> RowObject;
        if constexpr (bReading)
        {
            const auto Node = ReadField(Field, EJson::Object);
            if (!Node)
            {
                return;
            }
            RowObject = Node->AsObject();
        }
        else
        {
            RowObject = MakeShared<FJsonObject>();
            Object.SetObjectField(Field, RowObject);
        }
        TLayoutRecordJson RowJson(*RowObject, Error, Location + Field + TEXT("."));
        TransferFields(RowJson, Data);
    }

    template<typename RowType, typename Transfer>
    void Rows(const TCHAR* Field, TArray<RowType>& Data, int32 MaximumCount, Transfer TransferFields)
    {
        if constexpr (bReading)
        {
            const auto Node = ReadField(Field, EJson::Array);
            if (!Node)
            {
                return;
            }
            if (Node->AsArray().Num() > MaximumCount)
            {
                Reject(Field, TEXT("too many rows"));
                return;
            }
            int32 Index = 0;
            for (const auto& Item : Node->AsArray())
            {
                if (!Item || Item->Type != EJson::Object)
                {
                    Reject(Field, TEXT("expected an array of objects"));
                    return;
                }
                TLayoutRecordJson RowJson(*Item->AsObject(), Error, RowLocation(Field, Index++));
                TransferFields(RowJson, Data.AddDefaulted_GetRef());
                if (!Error.IsEmpty())
                {
                    return;
                }
            }
        }
        else
        {
            FJsonArray Array;
            Array.Reserve(Data.Num());
            for (int32 Index = 0; Index < Data.Num(); ++Index)
            {
                const auto RowObject = MakeShared<FJsonObject>();
                TLayoutRecordJson RowJson(*RowObject, Error, RowLocation(Field, Index));
                TransferFields(RowJson, Data[Index]);
                Array.Add(MakeShared<FJsonValueObject>(RowObject));
            }
            Object.SetArrayField(Field, Array);
        }
    }

    template<typename RowType, typename Transfer>
    void OptionalRow(const TCHAR* Field, TOptional<RowType>& Data, Transfer TransferFields)
    {
        if constexpr (bReading)
        {
            const auto Node = Object.TryGetField(Field);
            if (Node && Node->Type == EJson::Null)
            {
                return;
            }
            Data.Emplace();
        }
        else if (!Data.IsSet())
        {
            Object.SetField(Field, MakeShared<FJsonValueNull>());
            return;
        }
        Row(Field, Data.GetValue(), TransferFields);
    }

    bool HasField(const TCHAR* Field) const
    {
        return Object.HasField(Field);
    }

    void Reject(const TCHAR* Field, const TCHAR* Reason)
    {
        if (Error.IsEmpty())
        {
            Error = FString::Printf(TEXT("%s%s: %s"), *Location, Field, Reason);
        }
    }

    bool HasError() const
    {
        return !Error.IsEmpty();
    }

private:
    TSharedPtr<FJsonValue> ReadField(const TCHAR* Field, EJson ExpectedType)
    {
        const auto Node = Object.TryGetField(Field);
        if (!Node || Node->Type != ExpectedType)
        {
            Reject(Field, TEXT("missing field or incorrect JSON type"));
            return nullptr;
        }
        return Node;
    }

    void DecodeId(const TCHAR* Field, const FString& Spelling, FName& Value, bool bAllowEmpty)
    {
        if (Spelling.IsEmpty() && bAllowEmpty)
        {
            Value = NAME_None;
            return;
        }
        int32 NullIndex = INDEX_NONE;
        if (Spelling.IsEmpty() || Spelling.Len() >= NAME_SIZE || Spelling.Equals(TEXT("None"), ESearchCase::IgnoreCase)
            || FStringView(Spelling).FindChar(TCHAR(0), NullIndex))
        {
            Reject(Field, TEXT("expected a nonempty ID"));
            return;
        }
        if constexpr (bReading)
        {
            Value = FName(*Spelling);
        }
    }

    FString RowLocation(const TCHAR* Field, int32 Index) const
    {
        return Location + FString::Printf(TEXT("%s[%d]."), Field, Index);
    }

    FJsonObject& Object;
    FString& Error;
    FString Location;
};

template<typename TJson>
void TransferOpening(TJson& Json, FGirlSaviorRoomOpeningRef& Opening, bool bAllowEmpty = false)
{
    Json.Id(TEXT("roomInstanceId"), Opening.RoomInstanceId, bAllowEmpty);
    Json.Id(TEXT("openingId"), Opening.OpeningId, bAllowEmpty);
}

template<typename TJson>
void TransferConnection(TJson& Json, FGirlSaviorResolvedExpeditionConnection& Connection, int32 Version)
{
    Json.Id(TEXT("connectionId"), Connection.ConnectionId);
    Json.Row(TEXT("first"), Connection.First,
        [](TJson& Row, auto& Opening) { TransferOpening(Row, Opening); });
    Json.Row(TEXT("second"), Connection.Second,
        [](TJson& Row, auto& Opening) { TransferOpening(Row, Opening); });
    Json.Enum(TEXT("insertKind"), Connection.InsertKind, EGirlSaviorRoomInsert::Gate);
    if (Version == LegacyLayoutRecordSchemaVersion)
    {
        if (Json.HasField(TEXT("gatePurpose")))
        {
            Json.Reject(TEXT("gatePurpose"), TEXT("explicit gate purposes require schema 2"));
        }
        Connection.GatePurpose = Connection.InsertKind == EGirlSaviorRoomInsert::Gate
            ? EGirlSaviorExpeditionGatePurpose::Objective : EGirlSaviorExpeditionGatePurpose::None;
    }
    else
    {
        Json.Enum(TEXT("gatePurpose"), Connection.GatePurpose, EGirlSaviorExpeditionGatePurpose::Puzzle);
    }
}

template<typename TJson>
void TransferPuzzle(TJson& Json, FGirlSaviorResolvedExpeditionPuzzle& Puzzle)
{
    Json.Id(TEXT("roomId"), Puzzle.RoomId);
    Json.Id(TEXT("puzzleId"), Puzzle.PuzzleId);
    Json.Id(TEXT("familyId"), Puzzle.FamilyId);
    Json.Id(TEXT("variantId"), Puzzle.VariantId);
    Json.Enum(TEXT("role"), Puzzle.Role, EGirlSaviorExpeditionPuzzleRole::Side);
    Json.Integer(TEXT("tier"), Puzzle.Tier, 1, 3);
    Json.AssetPath(TEXT("definition"), Puzzle.Definition);
    Json.Id(TEXT("gateConnectionId"), Puzzle.GateConnectionId, true);
    Json.Id(TEXT("cacheId"), Puzzle.CacheId);
    Json.OrderedIds(TEXT("inputOrder"), Puzzle.InputOrder, MaxLegacyPuzzleInputs);
    Json.Rows(TEXT("awards"), Puzzle.Awards, MaxLegacyPuzzleAwards, [](TJson& Row, FGirlSaviorMaterialAward& Award)
    {
        Row.Id(TEXT("materialId"), Award.MaterialId);
        Row.Integer(TEXT("count"), Award.Count, 1);
    });
}

template<bool bReading>
void TransferRoom(TLayoutRecordJson<bReading>& Json, FGirlSaviorResolvedExpeditionRoom& Room, bool bFiniteAlgorithm)
{
    using TJson = TLayoutRecordJson<bReading>;
    Json.Id(TEXT("slotId"), Room.SlotId);
    Json.Id(TEXT("templateId"), Room.TemplateId);
    Json.Id(TEXT("variantId"), Room.VariantId);
    Json.Id(TEXT("roleId"), Room.RoleId);
    Json.Id(TEXT("objectiveId"), Room.ObjectiveId, true);
    Json.Integer(TEXT("gridX"), Room.GridCenter.X);
    Json.Integer(TEXT("gridY"), Room.GridCenter.Y);
    Json.Integer(TEXT("yawQuarterTurns"), Room.YawQuarterTurns, 0, 3);
    Json.Boolean(TEXT("riskBranch"), Room.bRiskBranch);
    Json.Ids(TEXT("activeOpeningIds"), Room.ActiveOpeningIds, MaxLegacyOpeningsPerRoom);
    Json.AssetPath(TEXT("waveProfile"), Room.WaveProfile, true);
    Json.AssetPath(TEXT("activeRescueWaveProfile"), Room.ActiveRescueWaveProfile, true);
    Json.Integer(TEXT("closedGateApproaches"), Room.ClosedGateApproaches, 0);
    Json.Row(TEXT("waveSettings"), Room.WaveSettings, [](TJson& Row, FGirlSaviorResolvedWaveSettings& Settings)
    {
        Row.Integer(TEXT("targetCount"), Settings.TargetCount, 0);
        Row.Integer(TEXT("refillThreshold"), Settings.RefillThreshold, 0);
        Row.Number(TEXT("intervalSeconds"), Settings.IntervalSeconds, 0.0);
        Row.Integer(TEXT("maximumGroupSize"), Settings.MaximumGroupSize, 0);
        Row.Integer(TEXT("contentTier"), Settings.ContentTier, 1, 3);
        Row.Number(TEXT("enemyHealthScale"), Settings.EnemyHealthScale, 0.0);
        Row.Number(TEXT("enemyDamageScale"), Settings.EnemyDamageScale, 0.0);
    });
    constexpr TCHAR RolesField[] = TEXT("finiteEncounterRoles");
    if (!bFiniteAlgorithm)
    {
        if (Json.HasField(RolesField) || !Room.FiniteEncounterRoles.IsEmpty())
        {
            Json.Reject(RolesField, TEXT("finite recipes require schema 4"));
        }
        return;
    }

    const auto* RoleEnum = StaticEnum<EGirlSaviorEnemyRole>();
    TArray<FName> Roles;
    if constexpr (!bReading)
    {
        for (const auto Role : Room.FiniteEncounterRoles)
        {
            if (Role > EGirlSaviorEnemyRole::Charger)
            {
                Json.Reject(RolesField, TEXT("unsupported finite enemy role"));
                return;
            }
            Roles.Emplace(*RoleEnum->GetNameStringByValue(static_cast<int64>(Role)));
        }
    }
    Json.OrderedIds(RolesField, Roles, MaxFiniteEncounterMembers);
    if constexpr (bReading)
    {
        for (const FName Role : Roles)
        {
            const int64 Value = RoleEnum->GetValueByNameString(Role.ToString());
            if (Value < 0 || Value > static_cast<int64>(EGirlSaviorEnemyRole::Charger))
            {
                Json.Reject(RolesField, TEXT("unsupported finite enemy role"));
                return;
            }
            Room.FiniteEncounterRoles.Add(static_cast<EGirlSaviorEnemyRole>(Value));
        }
    }
}

template<bool bReading>
void TransferRequest(TLayoutRecordJson<bReading>& Json, FGirlSaviorExpeditionAssemblyRequest& Request, int32 Version)
{
    using TJson = TLayoutRecordJson<bReading>;
    Json.Id(TEXT("missionId"), Request.MissionId);
    Json.Id(TEXT("objectiveId"), Request.ObjectiveId, true);
    Json.Integer(TEXT("seed"), Request.Seed);
    Json.Row(TEXT("budget"), Request.Budget, [Version](TJson& Row, FGirlSaviorExpeditionLaunchBudget& Budget)
    {
        Row.Enum(TEXT("profile"), Budget.Profile, EGirlSaviorExpeditionSelectionProfile::Rescue);
        const bool bHasTypeField = Version >= FGirlSaviorExpeditionLayoutRecord::TypeSnapshotSchemaVersion;
        Row.Number(TEXT("missionMultiplier"), Budget.MissionMultiplier, 1.0, bHasTypeField ? 3.0 : 2.0);
        Row.Number(TEXT("progressFraction"), Budget.ProgressFraction, 0.0, 1.0);
        Row.Number(TEXT("difficultyBudget"), Budget.DifficultyBudget, 1.0, bHasTypeField ? 6.0 : 2.7);
        Row.Number(TEXT("normalizedDifficulty"), Budget.NormalizedDifficulty, 0.0, 1.0);
        Row.Integer(TEXT("basePathLength"), Budget.BasePathLength, 9, bHasTypeField ? 15 : 12);
        if (bHasTypeField)
        {
            FString SnapshotJson;
            if constexpr (!bReading)
            {
                if (Budget.TypeSnapshot.Tuning.Type != Budget.Profile
                    || !GirlSavior::ExpeditionSelection::TrySerializeExpeditionTypeSnapshot(Budget.TypeSnapshot, SnapshotJson))
                {
                    Row.Reject(TEXT("typeSnapshot"), TEXT("invalid type settings"));
                }
            }
            Row.String(TEXT("typeSnapshot"), SnapshotJson, MaxLegacyJsonFreeTextCharacters);
            if constexpr (bReading)
            {
                FString SnapshotError;
                if (!CheckLegacyJsonEnvelope(SnapshotJson, SnapshotError)
                    || !GirlSavior::ExpeditionSelection::TryDeserializeExpeditionTypeSnapshot(
                        SnapshotJson, Budget.TypeSnapshot) || Budget.TypeSnapshot.Tuning.Type != Budget.Profile)
                {
                    Row.Reject(TEXT("typeSnapshot"), TEXT("invalid settings or mismatched type"));
                }
            }
        }
        Row.Row(TEXT("rawProgress"), Budget.Progress, [](TJson& ProgressJson, FGirlSaviorExpeditionProgressInputs& Progress)
        {
            ProgressJson.Integer(TEXT("heroLevel"), Progress.HeroLevel);
            ProgressJson.Integer(TEXT("unlockedWeaponCount"), Progress.UnlockedWeaponCount);
            ProgressJson.Integer(TEXT("rescuedHeroineCount"), Progress.RescuedHeroineCount);
            ProgressJson.Integer(TEXT("weaponRankSum"), Progress.WeaponRankSum);
            ProgressJson.Integer(TEXT("supportRankSum"), Progress.SupportRankSum);
            ProgressJson.Integer(TEXT("passiveRankSum"), Progress.PassiveRankSum);
        });
    });
    Json.Row(TEXT("eligibility"), Request.Eligibility, [](TJson& Row, FGirlSaviorExpeditionEligibilityFacts& Eligibility)
    {
        Row.IdSet(TEXT("unlockIds"), Eligibility.UnlockIds);
        Row.IdSet(TEXT("knownThreatIds"), Eligibility.KnownThreatIds);
    });
}

template<bool bReading>
void TransferRecord(TLayoutRecordJson<bReading>& Json, FGirlSaviorExpeditionLayoutRecord& Record)
{
    using TJson = TLayoutRecordJson<bReading>;

    constexpr int32 LastSchemaWithoutTypeSnapshot = 2;
    using FRecord = FGirlSaviorExpeditionLayoutRecord;
    constexpr int32 FiniteAlgorithm = FGirlSaviorResolvedExpeditionLayout::FiniteEncounterAlgorithmRevision;
    int32 Version = Record.Layout.AlgorithmRevision == FiniteAlgorithm ? FRecord::FiniteEncounterSchemaVersion
        : Record.Layout.Request.Budget.TypeSnapshot.IsSet() ? FRecord::TypeSnapshotSchemaVersion : LastSchemaWithoutTypeSnapshot;
    Json.Integer(TEXT("schemaVersion"), Version, LegacyLayoutRecordSchemaVersion,
        FGirlSaviorExpeditionLayoutRecord::CurrentSchemaVersion);
    if (Json.HasError())
    {
        return;
    }
    Record.SchemaVersion = Version;
    FString RunId = Record.RunId.ToString(EGuidFormats::Digits);
    Json.String(TEXT("runId"), RunId);
    if constexpr (bReading)
    {
        if (!FGuid::ParseExact(RunId, EGuidFormats::Digits, Record.RunId))
        {
            Json.Reject(TEXT("runId"), TEXT("expected a 32-digit GUID"));
        }
    }
    if (!Record.RunId.IsValid())
    {
        Json.Reject(TEXT("runId"), TEXT("expected a nonzero GUID"));
    }
    Json.AssetPath(TEXT("destination"), Record.Destination);
    Json.AssetPath(TEXT("catalog"), Record.Catalog);
    Json.Boolean(TEXT("authoredFallback"), Record.bAuthoredFallback);
    Json.String(TEXT("fallbackReason"), Record.FallbackReason, MaxLegacyJsonFreeTextCharacters);
    Json.Integer(TEXT("requestedPathLength"), Record.RequestedPathLength, 0);
    Json.Id(TEXT("entryRoomId"), Record.EntryRoomId, true);
    Json.Id(TEXT("entryMarkerId"), Record.EntryMarkerId, true);
    Json.Id(TEXT("entryConnectionId"), Record.EntryConnectionId, true);
    Json.Row(TEXT("entryOpening"), Record.EntryOpening,
        [](TJson& Row, auto& Opening) { TransferOpening(Row, Opening, true); });
    Json.Rows(TEXT("sources"), Record.Sources, MaxLegacySources, [](TJson& Row, auto& Source)
    {
        Row.Id(TEXT("roomId"), Source.RoomId);
        Row.Id(TEXT("kind"), Source.Kind);
        Row.Id(TEXT("sourceId"), Source.SourceId);
    });
    Json.Row(TEXT("layout"), Record.Layout, [Version, bAuthoredFallback = Record.bAuthoredFallback](
        TJson& Row, FGirlSaviorResolvedExpeditionLayout& Layout)
    {
        Row.Integer(TEXT("catalogRevision"), Layout.CatalogRevision, 1);
        Row.Integer(TEXT("algorithmRevision"), Layout.AlgorithmRevision, 1, FiniteAlgorithm);
        const bool bFiniteSchema = Version == FRecord::FiniteEncounterSchemaVersion;
        if (bFiniteSchema != (Layout.AlgorithmRevision == FiniteAlgorithm) || (bFiniteSchema && bAuthoredFallback))
        {
            Row.Reject(TEXT("algorithmRevision"), TEXT("schema 4 and the finite room algorithm require a generated route"));
            return;
        }
        Row.Row(TEXT("request"), Layout.Request, [Version](TJson& RequestJson, FGirlSaviorExpeditionAssemblyRequest& Request)
        {
            TransferRequest(RequestJson, Request, Version);
        });
        Row.Id(TEXT("shapeId"), Layout.ShapeId);
        Row.Number(TEXT("gridStepCm"), Layout.GridStepCm, 0.0);
        Row.Integer(TEXT("pathLength"), Layout.PathLength, 1);
        Row.Integer(TEXT("secondBranchRoomCount"), Layout.SecondBranchRoomCount, 0);
        Row.Boolean(TEXT("pocketRequested"), Layout.bPocketRequested);
        Row.Boolean(TEXT("hasPocket"), Layout.bHasPocket);
        Row.Rows(TEXT("rooms"), Layout.Rooms, MaxLegacyRooms, [bFiniteSchema](TJson& RoomJson, FGirlSaviorResolvedExpeditionRoom& Room)
        {
            TransferRoom(RoomJson, Room, bFiniteSchema);
        });
        Row.Rows(TEXT("connections"), Layout.Connections, MaxLegacyConnections, [Version](TJson& LinkJson, auto& Connection)
        {
            TransferConnection(LinkJson, Connection, Version);
        });
        Row.Rows(TEXT("wallCaps"), Layout.WallCaps, MaxLegacyConnections,
            [](TJson& CapJson, auto& Opening) { TransferOpening(CapJson, Opening); });
        if (Version > LegacyLayoutRecordSchemaVersion)
        {
            Row.OptionalRow(TEXT("puzzle"), Layout.Puzzle, TransferPuzzle<TJson>);
        }
        else if (Layout.AlgorithmRevision != 1 || Row.HasField(TEXT("puzzle")))
        {
            Row.Reject(TEXT("layout"), TEXT("schema 1 supports only the original layout algorithm without a puzzle field"));
        }
    });
}

void SortLayoutRecords(FGirlSaviorExpeditionLayoutRecord& Record)
{
    auto& Layout = Record.Layout;
    Layout.Rooms.Sort([](const auto& A, const auto& B) { return A.SlotId.LexicalLess(B.SlotId); });
    Layout.Connections.Sort([](const auto& A, const auto& B) { return A.ConnectionId.LexicalLess(B.ConnectionId); });
    if (Layout.Puzzle.IsSet())
    {
        Layout.Puzzle->Awards.Sort([](const auto& A, const auto& B) { return A.MaterialId.LexicalLess(B.MaterialId); });
    }
    Layout.WallCaps.Sort([](const auto& A, const auto& B)
    {
        return A.RoomInstanceId == B.RoomInstanceId
            ? A.OpeningId.LexicalLess(B.OpeningId) : A.RoomInstanceId.LexicalLess(B.RoomInstanceId);
    });
    Record.Sources.Sort([](const auto& A, const auto& B)
    {
        if (A.RoomId != B.RoomId) { return A.RoomId.LexicalLess(B.RoomId); }
        if (A.Kind != B.Kind) { return A.Kind.LexicalLess(B.Kind); }
        return A.SourceId.LexicalLess(B.SourceId);
    });
}

bool ValidatePuzzleRecordStructure(const FGirlSaviorExpeditionLayoutRecord& Record,
    const FGirlSaviorResolvedExpeditionConnection* PuzzleGate, FString& OutError)
{
    using ERole = EGirlSaviorExpeditionPuzzleRole;
    const auto& Layout = Record.Layout;
    if (!Layout.Puzzle.IsSet())
    {
        if (PuzzleGate || Record.Sources.ContainsByPredicate([](const auto& Source)
            { return Source.Kind == TEXT("Puzzle") || Source.Kind == TEXT("PuzzleAction"); }))
        {
            OutError = TEXT("layout.puzzle: puzzle gate or source has no puzzle assignment");
            return false;
        }
        return true;
    }

    const auto& Puzzle = Layout.Puzzle.GetValue();
    const bool bBlocking = Puzzle.Role == ERole::Blocking;
    const auto* Room = Layout.Rooms.FindByPredicate([&Puzzle](const auto& Placement) { return Placement.SlotId == Puzzle.RoomId; });
    if (!Room || (!Record.bAuthoredFallback && Room->VariantId != Puzzle.VariantId)
        || (!bBlocking && Puzzle.Role != ERole::Side)
        || (bBlocking && (Puzzle.Tier != 1 || !PuzzleGate || PuzzleGate->ConnectionId != Puzzle.GateConnectionId
            || (PuzzleGate->First.RoomInstanceId != Puzzle.RoomId && PuzzleGate->Second.RoomInstanceId != Puzzle.RoomId)))
        || (!bBlocking && (PuzzleGate || !Puzzle.GateConnectionId.IsNone())))
    {
        OutError = TEXT("layout.puzzle: room, tier, role or puzzle gate does not match the placement");
        return false;
    }

    const int32 ExpectedAwardCount = Puzzle.Tier == 1 ? 1 : 2;
    if (Puzzle.Awards.Num() != ExpectedAwardCount
        || (ExpectedAwardCount == 2 && Puzzle.Awards[0].MaterialId == Puzzle.Awards[1].MaterialId))
    {
        OutError = TEXT("layout.puzzle.awards: expected one unique award row per material for the tier");
        return false;
    }

    const int32 ExpectedInputCount = bBlocking || Puzzle.Tier == 1 ? 2 : Puzzle.Tier == 2 ? 3 : 6;
    if (Puzzle.InputOrder.Num() != ExpectedInputCount)
    {
        OutError = TEXT("layout.puzzle.inputOrder: unexpected number of inputs for the role and tier");
        return false;
    }
    static const FName PlateSymbols[] = { TEXT("Circle"), TEXT("Triangle"), TEXT("Square"), TEXT("Star") };
    for (int32 Index = 0; Index < Puzzle.InputOrder.Num(); ++Index)
    {
        if ((!bBlocking && !MakeConstArrayView(PlateSymbols).Contains(Puzzle.InputOrder[Index]))
            || (Index > 0 && Puzzle.InputOrder[Index] == Puzzle.InputOrder[Index - 1]))
        {
            OutError = TEXT("layout.puzzle.inputOrder: unknown plate symbol or consecutive repeated input");
            return false;
        }
    }

    int32 PuzzleSourceCount = 0;
    TSet<FName> ActionSourceIds;
    bool bHasCacheSource = false;
    for (const auto& Source : Record.Sources)
    {
        if (Source.Kind == TEXT("Puzzle") || Source.Kind == TEXT("PuzzleAction"))
        {
            if (Source.RoomId != Puzzle.RoomId || (Source.Kind == TEXT("Puzzle") && Source.SourceId != Puzzle.PuzzleId))
            {
                OutError = TEXT("sources: a puzzle or action source does not match its assignment");
                return false;
            }
            if (Source.Kind == TEXT("Puzzle"))
            {
                ++PuzzleSourceCount;
            }
            else
            {
                ActionSourceIds.Add(Source.SourceId);
            }
        }
        if (Source.Kind == TEXT("Cache") && Source.SourceId == Puzzle.CacheId)
        {
            if (Source.RoomId != Puzzle.RoomId)
            {
                OutError = TEXT("sources: the puzzle cache does not match its room");
                return false;
            }
            bHasCacheSource = true;
        }
    }
    if (PuzzleSourceCount != 1 || ActionSourceIds.Num() < 2 || !bHasCacheSource
        || (bBlocking && (!ActionSourceIds.Contains(Puzzle.InputOrder[0]) || !ActionSourceIds.Contains(Puzzle.InputOrder[1]))))
    {
        OutError = TEXT("sources: expected the puzzle actor, at least two actions and its reward cache");
        return false;
    }
    return true;
}

bool ValidateLayoutRecordStructure(const FGirlSaviorExpeditionLayoutRecord& Record, FString& OutError)
{
    const auto& Layout = Record.Layout;
    const bool bHasFallbackReason = !Record.FallbackReason.TrimStartAndEnd().IsEmpty();
    if (Record.bAuthoredFallback != bHasFallbackReason)
    {
        OutError = TEXT("fallbackReason: a failure reason is required exactly when the record uses authored fallback");
        return false;
    }
    if (Layout.GridStepCm <= 0.0 || (Layout.bHasPocket && !Layout.bPocketRequested)
        || Layout.Rooms.Num() != int64(Layout.PathLength) + Layout.SecondBranchRoomCount + int32(Layout.bHasPocket))
    {
        OutError = TEXT("layout: invalid grid step, pocket decision or placement count");
        return false;
    }
    TSet<FName> RoomIds;
    TSet<FGirlSaviorRoomOpeningRef> ActiveOpenings;
    for (const auto& Room : Layout.Rooms)
    {
        if (RoomIds.Contains(Room.SlotId))
        {
            OutError = FString::Printf(TEXT("layout.rooms: duplicate room ID %s"), *Room.SlotId.ToString());
            return false;
        }
        if (!Room.FiniteEncounterRoles.IsEmpty() && (Room.FiniteEncounterRoles.Num() < 3
            || !Room.FiniteEncounterRoles.Contains(EGirlSaviorEnemyRole::Pursuer)
            || Room.WaveProfile.IsNull() || !Room.ActiveRescueWaveProfile.IsNull()))
        {
            OutError = FString::Printf(TEXT("layout.rooms: invalid finite recipe for room %s"), *Room.SlotId.ToString());
            return false;
        }
        RoomIds.Add(Room.SlotId);
        for (FName OpeningId : Room.ActiveOpeningIds)
        {
            ActiveOpenings.Add({ Room.SlotId, OpeningId });
        }
    }
    TSet<FName> ConnectionIds;
    for (int32 Index = 0; Index < Record.Sources.Num(); ++Index)
    {
        const auto& Source = Record.Sources[Index];
        if (!RoomIds.Contains(Source.RoomId) || (Index > 0 && Source == Record.Sources[Index - 1]))
        {
            OutError = TEXT("sources: duplicate identity or unknown room");
            return false;
        }
    }
    TSet<FGirlSaviorRoomOpeningRef> LinkedOpenings;
    const FGirlSaviorResolvedExpeditionConnection* PuzzleGate = nullptr;
    bool bHasObjectiveGate = false;
    bool bEntryOpeningMatchesConnection = Record.EntryConnectionId.IsNone();
    for (const auto& Link : Layout.Connections)
    {
        if (ConnectionIds.Contains(Link.ConnectionId) || Link.First.RoomInstanceId == Link.Second.RoomInstanceId
            || !ActiveOpenings.Contains(Link.First) || !ActiveOpenings.Contains(Link.Second)
            || LinkedOpenings.Contains(Link.First) || LinkedOpenings.Contains(Link.Second))
        {
            OutError = FString::Printf(TEXT("layout.connections: duplicate ID or invalid endpoints for %s"), *Link.ConnectionId.ToString());
            return false;
        }
        ConnectionIds.Add(Link.ConnectionId);
        LinkedOpenings.Add(Link.First);
        LinkedOpenings.Add(Link.Second);
        const bool bGate = Link.InsertKind == EGirlSaviorRoomInsert::Gate;
        using EPurpose = EGirlSaviorExpeditionGatePurpose;
        if (bGate != (Link.GatePurpose != EPurpose::None)
            || (Link.GatePurpose == EPurpose::Puzzle && PuzzleGate)
            || (Link.GatePurpose == EPurpose::Objective && bHasObjectiveGate))
        {
            OutError = TEXT("layout.connections: invalid gate purpose or duplicate gate for that purpose");
            return false;
        }
        if (Link.GatePurpose == EPurpose::Puzzle)
        {
            PuzzleGate = &Link;
        }
        bHasObjectiveGate |= Link.GatePurpose == EPurpose::Objective;
        if (Link.ConnectionId == Record.EntryConnectionId)
        {
            bEntryOpeningMatchesConnection = Record.EntryOpening == Link.First || Record.EntryOpening == Link.Second;
        }
    }
    TSet<FGirlSaviorRoomOpeningRef> CappedOpenings;
    for (const auto& Cap : Layout.WallCaps)
    {
        if (!RoomIds.Contains(Cap.RoomInstanceId) || ActiveOpenings.Contains(Cap) || CappedOpenings.Contains(Cap))
        {
            OutError = FString::Printf(TEXT("layout.wallCaps: duplicate or invalid cap at %s/%s"),
                *Cap.RoomInstanceId.ToString(), *Cap.OpeningId.ToString());
            return false;
        }
        CappedOpenings.Add(Cap);
    }
    const auto& Entry = Record.EntryOpening;
    if ((!Record.EntryRoomId.IsNone() && !RoomIds.Contains(Record.EntryRoomId))
        || (!Record.EntryMarkerId.IsNone() && Record.EntryRoomId.IsNone())
        || (Entry.RoomInstanceId.IsNone() != Entry.OpeningId.IsNone())
        || (!Entry.RoomInstanceId.IsNone() && (Entry.RoomInstanceId != Record.EntryRoomId || !ActiveOpenings.Contains(Entry)))
        || !bEntryOpeningMatchesConnection)
    {
        OutError = TEXT("entryOpening: invalid room, marker or connection identity");
        return false;
    }
    return ValidatePuzzleRecordStructure(Record, PuzzleGate, OutError);
}

#if !UE_BUILD_SHIPPING
DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorExpeditionLayoutRecord, Log, All);
#endif
}

bool TrySerializeLayoutRecord(const FGirlSaviorExpeditionLayoutRecord& Record, FString& OutJson, FString& OutError)
{
    OutError.Reset();
    auto Canonical = Record;
    if (Canonical.Layout.AlgorithmRevision == 1 && !Canonical.Layout.Puzzle.IsSet())
    {
        // The original authored fallback only provided the insert kind. Its sole gate always guarded the objective.
        for (auto& Connection : Canonical.Layout.Connections)
        {
            if (Connection.InsertKind == EGirlSaviorRoomInsert::Gate && Connection.GatePurpose == EGirlSaviorExpeditionGatePurpose::None)
            {
                Connection.GatePurpose = EGirlSaviorExpeditionGatePurpose::Objective;
            }
        }
    }
    SortLayoutRecords(Canonical);
    const auto Object = MakeShared<FJsonObject>();
    TLayoutRecordJson<false> Json(*Object, OutError, FString());
    TransferRecord(Json, Canonical);
    if (!OutError.IsEmpty() || !ValidateLayoutRecordStructure(Canonical, OutError))
    {
        return false;
    }
    FString Encoded;
    const auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Encoded);
    if (!FJsonSerializer::Serialize(Object, Writer))
    {
        OutError = TEXT("Could not write expedition layout JSON");
        return false;
    }
    OutJson = MoveTemp(Encoded);
    return true;
}

bool TryDeserializeLayoutRecord(const FString& Json, FGirlSaviorExpeditionLayoutRecord& OutRecord, FString& OutError)
{
    OutError.Reset();
    if (!CheckLegacyJsonEnvelope(Json, OutError))
    {
        return false;
    }
    TSharedPtr<FJsonObject> Object;
    const auto Reader = TJsonReaderFactory<>::Create(Json);
    if (!FJsonSerializer::Deserialize(Reader, Object) || !Object)
    {
        OutError = FString::Printf(TEXT("Invalid expedition layout JSON: %s"), *Reader->GetErrorMessage());
        return false;
    }
    FGirlSaviorExpeditionLayoutRecord Decoded;
    TLayoutRecordJson<true> RecordJson(*Object, OutError, FString());
    TransferRecord(RecordJson, Decoded);
    SortLayoutRecords(Decoded);
    if (!OutError.IsEmpty() || !ValidateLayoutRecordStructure(Decoded, OutError))
    {
        return false;
    }
    OutRecord = MoveTemp(Decoded);
    return true;
}

#if !UE_BUILD_SHIPPING
FString GetDevelopmentLayoutRecordPath(FGuid RunId)
{
    return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("ExpeditionRoomSelection"), TEXT("14C"),
        RunId.ToString(EGuidFormats::Digits) + TEXT(".json"));
}

bool TryImportDevelopmentLayoutRecord(const FString& Path, FGirlSaviorExpeditionLayoutRecord& OutRecord, FString& OutError)
{
    TUniquePtr<IFileHandle> File(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*Path));
    if (!File)
    {
        OutError = TEXT("Could not open the expedition layout JSON file");
        return false;
    }
    const int64 SizeBytes = File->Size();
    if (SizeBytes <= 0 || SizeBytes > MaxLegacyJsonFileBytes)
    {
        OutError = TEXT("Expedition layout JSON file size outside its allowed range");
        return false;
    }

    TArray<uint8> Bytes;
    Bytes.SetNumUninitialized(static_cast<int32>(SizeBytes));
    if (!File->Read(Bytes.GetData(), SizeBytes) || File->Tell() != SizeBytes || File->Size() != SizeBytes)
    {
        OutError = TEXT("Could not read the complete expedition layout JSON file");
        return false;
    }
    File.Reset();

    FString Json;
    FFileHelper::BufferToString(Json, Bytes.GetData(), Bytes.Num());
    Bytes.Empty();
    return TryDeserializeLayoutRecord(Json, OutRecord, OutError);
}
#endif

void ExportDevelopmentLayoutRecord(const FGirlSaviorExpeditionLayoutRecord& Record)
{
#if !UE_BUILD_SHIPPING
    FString FixedPuzzleFixture;
    if (!FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorGeneratedRescue"))
        && !FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorGeneratedRescuePuzzles"))
        && !FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorExportExpeditionLayout"))
        && !(Record.Layout.Puzzle.IsSet() && FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorFixedRescuePuzzle="), FixedPuzzleFixture)))
    {
        return;
    }
    FString Json;
    FString Error;
    if (TrySerializeLayoutRecord(Record, Json, Error))
    {
        const FString Path = GetDevelopmentLayoutRecordPath(Record.RunId);
        const FString Directory = FPaths::GetPath(Path);
        IFileManager& FileManager = IFileManager::Get();
        if ((FileManager.DirectoryExists(*Directory) || FileManager.MakeDirectory(*Directory, true))
            && FFileHelper::SaveStringToFile(Json, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
        {
            return;
        }
        Error = FString::Printf(TEXT("Could not write %s"), *Path);
    }
    UE_LOG(LogGirlSaviorExpeditionLayoutRecord, Warning, TEXT("Layout record export failed for run %s: %s"),
        *Record.RunId.ToString(EGuidFormats::Digits), *Error);
#endif
}
}
