#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionTypeSnapshotCheckpointTest,
    "GirlSavior.ExpeditionTypeProfiles.CheckpointSnapshot",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionTypeSnapshotCheckpointTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionSelection;

    FGirlSaviorExpeditionCheckpoint Legacy;
    Legacy.RecordVersion = FGirlSaviorExpeditionCheckpoint::PersonalRequestRecordVersion;
    TArray<uint8> LegacyBytes;
    FMemoryWriter LegacyWriter(LegacyBytes, true);
    if (!TestTrue(TEXT("Version 7 still writes its original fields"), Legacy.Serialize(LegacyWriter) && !LegacyWriter.IsError()))
    {
        return false;
    }

    FGirlSaviorExpeditionCheckpoint Current;
    Current.RecordVersion = FGirlSaviorExpeditionCheckpoint::TypeSnapshotRecordVersion;
    Current.TypeSnapshot.ProfileId = GetExpeditionTypeProfileId(EGirlSaviorExpeditionSelectionProfile::Rescue);
    Current.TypeSnapshot.Revision = 1;
    Current.TypeSnapshot.Tuning = MakeLegacyExpeditionTypeTuning(EGirlSaviorExpeditionSelectionProfile::Rescue);
    if (!TestTrue(TEXT("The test snapshot is valid"), Current.TypeSnapshot.IsValid()))
    {
        return false;
    }
    TArray<uint8> CurrentBytes;
    FMemoryWriter CurrentWriter(CurrentBytes, true);
    if (!TestTrue(TEXT("Version 8 writes a populated snapshot tail"),
            Current.RecordVersion == 8 && Current.Serialize(CurrentWriter) && !CurrentWriter.IsError()
            && CurrentBytes.Num() > LegacyBytes.Num() + int32(sizeof(int32))))
    {
        return false;
    }

    FGirlSaviorExpeditionCheckpoint Decoded;
    FMemoryReader CurrentReader(CurrentBytes, true);
    TestTrue(TEXT("Version 8 consumes its snapshot tail"),
        Decoded.Serialize(CurrentReader) && !CurrentReader.IsError() && CurrentReader.AtEnd()
        && Decoded.TypeSnapshot == Current.TypeSnapshot && Decoded.MatchesIntent(Current));
    ++Decoded.TypeSnapshot.Revision;
    TestFalse(TEXT("A changed snapshot is a different checkpoint intent"), Decoded.MatchesIntent(Current));

    FMemoryReader LegacyReader(LegacyBytes, true);
    TestTrue(TEXT("Reading version 7 on a populated destination clears the snapshot"),
        Decoded.Serialize(LegacyReader) && !LegacyReader.IsError() && LegacyReader.AtEnd()
        && Decoded.MatchesIntent(Legacy) && !Decoded.TypeSnapshot.IsSet());

    FGirlSaviorExpeditionCheckpoint EmptyCurrent;
    EmptyCurrent.RecordVersion = FGirlSaviorExpeditionCheckpoint::TypeSnapshotRecordVersion;
    TArray<uint8> EmptyCurrentBytes;
    FMemoryWriter EmptyCurrentWriter(EmptyCurrentBytes, true);
    if (!TestTrue(TEXT("Version 8 writes an empty snapshot for a continued legacy run"),
            EmptyCurrent.Serialize(EmptyCurrentWriter) && !EmptyCurrentWriter.IsError()))
    {
        return false;
    }
    FMemoryReader EmptyCurrentReader(EmptyCurrentBytes, true);
    Decoded.TypeSnapshot = Current.TypeSnapshot;
    TestTrue(TEXT("Version 8 permits an empty snapshot for a continued legacy run"),
        Decoded.Serialize(EmptyCurrentReader) && !EmptyCurrentReader.IsError() && EmptyCurrentReader.AtEnd()
        && Decoded.MatchesIntent(EmptyCurrent));

    TArray<uint8> CorruptedBytes = CurrentBytes;
    const int32 TailSizeOffset = LegacyBytes.Num();
    CorruptedBytes[TailSizeOffset + sizeof(int32)] = uint8('!');
    FMemoryReader CorruptedReader(CorruptedBytes, true);
    TestTrue(TEXT("Invalid snapshot JSON fails the enclosing checkpoint"), Decoded.Serialize(CorruptedReader)
        && CorruptedReader.IsError());

    CorruptedBytes = CurrentBytes;
    FMemory::Memset(CorruptedBytes.GetData() + TailSizeOffset, 0x7f, sizeof(int32));
    FMemoryReader OversizedReader(CorruptedBytes, true);
    TestTrue(TEXT("Excessive byte count fails before reading the payload"), Decoded.Serialize(OversizedReader)
        && OversizedReader.IsError() && OversizedReader.Tell() == TailSizeOffset + int32(sizeof(int32)));

    Legacy.TypeSnapshot = Current.TypeSnapshot;
    TArray<uint8> UnsupportedBytes;
    FMemoryWriter UnsupportedWriter(UnsupportedBytes, true);
    TestTrue(TEXT("An older record fails to write when it would lose the snapshot"),
        Legacy.Serialize(UnsupportedWriter) && UnsupportedWriter.IsError());

    Current.TypeSnapshot.ProfileId = NAME_None;
    TArray<uint8> PartialBytes;
    FMemoryWriter PartialWriter(PartialBytes, true);
    TestTrue(TEXT("A partially populated identity fails to write"), Current.Serialize(PartialWriter) && PartialWriter.IsError());
    return true;
}

#endif
