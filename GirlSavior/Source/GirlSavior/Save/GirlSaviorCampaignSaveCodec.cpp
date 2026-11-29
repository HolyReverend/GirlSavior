#include "Save/GirlSaviorCampaignSaveCodec.h"

#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Serialization/CustomVersion.h"
#include "Serialization/MemoryReader.h"
#include "Weapons/GirlSaviorWeaponSaveGame.h"

namespace GirlSavior::CampaignStorage
{
namespace
{
constexpr uint32 CampaignMagic = 0x56415347; // GSAV
constexpr int32 HeaderWithoutCrcBytes = CampaignHeaderBytes - sizeof(uint32);
static_assert(UGirlSaviorCampaignSaveGame::CurrentSchemaVersion == 1,
    "Install the ordered campaign migrations before incrementing the schema.");

template <typename UInt>
void AppendLittleEndian(TArray<uint8>& Bytes, UInt Value)
{
    for (uint32 Byte = 0; Byte < sizeof(UInt); ++Byte)
    {
        Bytes.Add(static_cast<uint8>(Value >> (Byte * 8)));
    }
}

template <typename UInt>
UInt ReadLittleEndian(const uint8*& Bytes)
{
    UInt Value = 0;
    for (uint32 Byte = 0; Byte < sizeof(UInt); ++Byte)
    {
        Value |= static_cast<UInt>(*Bytes++) << (Byte * 8);
    }
    return Value;
}

bool SkipSaveHeaderString(const uint8*& Field, const uint8* End)
{
    if (End - Field < sizeof(int32))
    {
        return false;
    }
    const int32 SignedLength = static_cast<int32>(ReadLittleEndian<uint32>(Field));
    constexpr int32 MaxHeaderStringCharacters = 1024;
    if (SignedLength < -MaxHeaderStringCharacters || SignedLength > MaxHeaderStringCharacters)
    {
        return false;
    }
    const int32 ByteLength = SignedLength < 0 ? -SignedLength * sizeof(UTF16CHAR) : SignedLength;
    if (End - Field < ByteLength)
    {
        return false;
    }
    Field += ByteLength;
    return true;
}

bool HasSupportedLegacyHeader(const TArray<uint8>& Bytes)
{
    // UE5's stock header reader asserts on unknown custom-version encodings before the SaveGame sees the archive.
    constexpr uint32 UnrealSaveMagic = 0x53415647; // GVAS
    constexpr uint32 LegacyUnrealHeaderVersion = 3;
    constexpr int32 BranchOffset = 5 * sizeof(uint32) + 3 * sizeof(uint16);
    constexpr int32 CustomVersionEntryBytes = 5 * sizeof(uint32);
    if (Bytes.Num() < BranchOffset || Bytes.Num() > MaxCampaignPayloadBytes)
    {
        return false;
    }
    const uint8* Start = Bytes.GetData();
    const uint8* End = Start + Bytes.Num();
    const uint8* Field = Start;
    const uint32 Magic = ReadLittleEndian<uint32>(Field);
    const uint32 HeaderVersion = ReadLittleEndian<uint32>(Field);
    Field = Start + BranchOffset;
    if (Magic != UnrealSaveMagic || HeaderVersion != LegacyUnrealHeaderVersion || !SkipSaveHeaderString(Field, End)
        || End - Field < 2 * sizeof(uint32))
    {
        return false;
    }
    const uint32 CustomVersionFormat = ReadLittleEndian<uint32>(Field);
    const uint32 CustomVersionCount = ReadLittleEndian<uint32>(Field);
    if (CustomVersionFormat != static_cast<uint32>(ECustomVersionSerializationFormat::Optimized)
        || CustomVersionCount > (End - Field) / CustomVersionEntryBytes)
    {
        return false;
    }
    Field += CustomVersionCount * CustomVersionEntryBytes;
    const int64 ClassNameOffset = Field - Start;
    if (!SkipSaveHeaderString(Field, End) || Field == End)
    {
        return false;
    }
    FMemoryReader Reader(Bytes, true);
    Reader.Seek(ClassNameOffset);
    FString ClassName;
    Reader << ClassName;
    return !Reader.IsError() && ClassName == UGirlSaviorWeaponSaveGame::StaticClass()->GetPathName();
}

uint32 CalculateCampaignCrc(const uint8* Header, const uint8* Payload, uint32 PayloadBytes)
{
    const uint32 HeaderCrc = FCrc::MemCrc32(Header, HeaderWithoutCrcBytes);
    return FCrc::MemCrc32(Payload, static_cast<int32>(PayloadBytes), HeaderCrc);
}

FBank MakeBankFromSlot(FGirlSaviorSlotRead Slot)
{
    FBank Bank;
    switch (Slot.Status)
    {
    case EGirlSaviorSlotReadStatus::Missing:
        break;
    case EGirlSaviorSlotReadStatus::Unavailable:
        Bank.Status = EBankStatus::Unavailable;
        break;
    case EGirlSaviorSlotReadStatus::Present:
        Bank.Status = EBankStatus::Damaged;
        Bank.Bytes = MoveTemp(Slot.Bytes);
        break;
    }
    return Bank;
}

bool HasPositiveCounts(const TMap<FName, int32>& Counts)
{
    for (const TPair<FName, int32>& Entry : Counts)
    {
        if (Entry.Key.IsNone() || Entry.Value <= 0)
        {
            return false;
        }
    }
    return true;
}

bool HasValidCampaignValues(const FGirlSaviorCampaignState& State)
{
    if (State.ResumeDestination != EGirlSaviorResumeDestination::Camp || !HasPositiveCounts(State.Warehouse))
    {
        return false;
    }

    TSet<FName> Owned;
    for (const FName WeaponId : State.UnlockedWeaponIds)
    {
        if (WeaponId.IsNone() || Owned.Contains(WeaponId))
        {
            return false;
        }
        Owned.Add(WeaponId);
    }
    if (!Owned.Contains(FName(TEXT("Pistol"))))
    {
        return false;
    }

    const FGirlSaviorWeaponLoadout& Loadout = State.ConfirmedLoadout;
    TSet<FName> Equipped;
    for (const FName WeaponId : {Loadout.Slot1, Loadout.Slot2, Loadout.Slot3})
    {
        if (!WeaponId.IsNone())
        {
            if (!Owned.Contains(WeaponId) || Equipped.Contains(WeaponId))
            {
                return false;
            }
            Equipped.Add(WeaponId);
        }
    }
    if (Equipped.IsEmpty())
    {
        return false;
    }

    TSet<FGuid> SettledRuns;
    for (const FGirlSaviorExpeditionReceipt& Receipt : State.ExpeditionReceipts)
    {
        if (!Receipt.RunId.IsValid() || SettledRuns.Contains(Receipt.RunId) || Receipt.MissionId.IsNone()
            || (Receipt.Outcome != EGirlSaviorExpeditionOutcome::Extracted && Receipt.Outcome != EGirlSaviorExpeditionOutcome::Defeated)
            || (!Receipt.ExtractedWeaponId.IsNone()
                && (Receipt.Outcome != EGirlSaviorExpeditionOutcome::Extracted || !Owned.Contains(Receipt.ExtractedWeaponId)))
            || !HasPositiveCounts(Receipt.ResourceCredits))
        {
            return false;
        }
        SettledRuns.Add(Receipt.RunId);
    }
    return true;
}
}

bool EncodeCampaignBank(FBank& Bank)
{
    if (!Bank.CampaignId.IsValid() || Bank.Generation <= 0 || !HasValidCampaignValues(Bank.State))
    {
        return false;
    }
    auto* Save = NewObject<UGirlSaviorCampaignSaveGame>();
    Save->Campaign = Bank.State;
    TArray<uint8> Payload;
    if (!UGameplayStatics::SaveGameToMemory(Save, Payload) || Save->HasArchiveError()
        || Payload.IsEmpty() || Payload.Num() > MaxCampaignPayloadBytes)
    {
        return false;
    }

    TArray<uint8> Envelope;
    Envelope.Reserve(CampaignHeaderBytes + Payload.Num());
    AppendLittleEndian(Envelope, CampaignMagic);
    AppendLittleEndian(Envelope, static_cast<uint32>(UGirlSaviorCampaignSaveGame::CurrentSchemaVersion));
    AppendLittleEndian(Envelope, static_cast<uint64>(Bank.Generation));
    AppendLittleEndian(Envelope, Bank.CampaignId.A);
    AppendLittleEndian(Envelope, Bank.CampaignId.B);
    AppendLittleEndian(Envelope, Bank.CampaignId.C);
    AppendLittleEndian(Envelope, Bank.CampaignId.D);
    AppendLittleEndian(Envelope, static_cast<uint32>(Payload.Num()));
    const uint32 Crc = CalculateCampaignCrc(Envelope.GetData(), Payload.GetData(), Payload.Num());
    AppendLittleEndian(Envelope, Crc);
    Envelope.Append(Payload);
    Bank.Bytes = MoveTemp(Envelope);
    Bank.Status = EBankStatus::Valid;
    return true;
}

FBank DecodeCampaignBank(FGirlSaviorSlotRead Slot)
{
    FBank Bank = MakeBankFromSlot(MoveTemp(Slot));
    if (Bank.Bytes.Num() <= CampaignHeaderBytes)
    {
        return Bank;
    }

    const uint8* Header = Bank.Bytes.GetData();
    const uint8* Field = Header;
    const uint32 Magic = ReadLittleEndian<uint32>(Field);
    const uint32 SchemaVersion = ReadLittleEndian<uint32>(Field);
    const uint64 Generation = ReadLittleEndian<uint64>(Field);
    const uint32 GuidA = ReadLittleEndian<uint32>(Field);
    const uint32 GuidB = ReadLittleEndian<uint32>(Field);
    const uint32 GuidC = ReadLittleEndian<uint32>(Field);
    const uint32 GuidD = ReadLittleEndian<uint32>(Field);
    const uint32 PayloadBytes = ReadLittleEndian<uint32>(Field);
    const uint32 SavedCrc = ReadLittleEndian<uint32>(Field);
    const FGuid CampaignId(GuidA, GuidB, GuidC, GuidD);
    if (Magic != CampaignMagic || SchemaVersion == 0 || SchemaVersion > MAX_int32 || !CampaignId.IsValid()
        || Generation == 0 || Generation > MAX_int64 || PayloadBytes > MaxCampaignPayloadBytes
        || PayloadBytes != static_cast<uint32>(Bank.Bytes.Num() - CampaignHeaderBytes)
        || SavedCrc != CalculateCampaignCrc(Header, Field, PayloadBytes))
    {
        return Bank;
    }

    Bank.CampaignId = CampaignId;
    Bank.Generation = static_cast<int64>(Generation);
    if (SchemaVersion > UGirlSaviorCampaignSaveGame::CurrentSchemaVersion)
    {
        Bank.Status = EBankStatus::FutureSchema;
        return Bank;
    }

    const TArray<uint8> Payload(Field, static_cast<int32>(PayloadBytes));
    auto* Save = Cast<UGirlSaviorCampaignSaveGame>(UGameplayStatics::LoadGameFromMemory(Payload));
    if (Save && !Save->HasArchiveError() && HasValidCampaignValues(Save->Campaign))
    {
        Bank.State = MoveTemp(Save->Campaign);
        Bank.Status = EBankStatus::Valid;
    }
    return Bank;
}

FBank DecodeLegacyBank(FGirlSaviorSlotRead Slot)
{
    FBank Bank = MakeBankFromSlot(MoveTemp(Slot));
    if (!HasSupportedLegacyHeader(Bank.Bytes))
    {
        return Bank;
    }

    const auto* Save = Cast<UGirlSaviorWeaponSaveGame>(UGameplayStatics::LoadGameFromMemory(Bank.Bytes));
    if (!Save || Save->Generation <= 0 || Save->SchemaVersion <= 0)
    {
        return Bank;
    }
    if (Save->SchemaVersion != UGirlSaviorWeaponSaveGame::CurrentSchemaVersion)
    {
        Bank.Status = EBankStatus::FutureSchema;
        return Bank;
    }
    Bank.Generation = Save->Generation;
    Bank.State.UnlockedWeaponIds = Save->UnlockedWeaponIds;
    Bank.State.ConfirmedLoadout = Save->ConfirmedLoadout;
    Bank.Status = EBankStatus::Valid;
    return Bank;
}
}
