// Included inside the Windows storage implementation to share its canonical path, slot and lease rules.
namespace CampaignEpoch
{
constexpr TCHAR Complete[] = TEXT("GirlSaviorEpoch1 complete\n");
constexpr TCHAR Pending[] = TEXT("GirlSaviorEpoch1 pending\n");

struct FLeases
{
    TArray<HANDLE> Handles;

    bool Acquire(const FString& Root, const FString& Prefix)
    {
        const HANDLE Lease = ::CreateMutexW(nullptr, 1, *MakeLeaseName(Root, Prefix));
        if (!Lease) { return false; }
        if (::GetLastError() == ERROR_ALREADY_EXISTS)
        {
            CloseStorageHandle(Lease);
            return false;
        }
        Handles.Add(Lease);
        return true;
    }

    ~FLeases()
    {
        for (HANDLE Lease : Handles)
        {
            ::ReleaseMutex(Lease);
            CloseStorageHandle(Lease);
        }
    }
};

enum class EKind { Legacy, Bank, History };

struct FLockedFile
{
    HANDLE Value;
    explicit FLockedFile(HANDLE InValue) : Value(InValue) {}
    ~FLockedFile() { CloseStorageHandle(Value); }
};

struct FOldKey
{
    FString File;
    FString Prefix;
    FString Identity;
    TSharedPtr<FLockedFile> LockedFile;
    EKind Kind = EKind::Bank;
    uint64 Generation = 0;
    bool bIntactEnvelope = false;
};

bool IsTestPrefix(const FString& Prefix)
{
    FGuid Id;
    return Prefix.StartsWith(TEXT("CampaignTest_"), ESearchCase::CaseSensitive)
        && FGuid::ParseExact(Prefix.Mid(13), EGuidFormats::Digits, Id) && Id.IsValid();
}

bool IsCampaignPrefix(const FString& Prefix)
{
    if (Prefix == TEXT("Campaign") || Prefix == TEXT("CampaignPlaytest") || IsTestPrefix(Prefix)) { return true; }
    for (const FString Stem : {FString(TEXT("CampaignPIE")), FString(TEXT("CampaignPIEPlaytest"))})
    {
        if (Prefix == Stem) { return true; }
        if (Prefix.StartsWith(Stem + TEXT("_"), ESearchCase::CaseSensitive))
        {
            const FString Instance = Prefix.Mid(Stem.Len() + 1);
            int32 Index = 0;
            return LexTryParseString(Index, *Instance) && Index > 0 && FString::FromInt(Index) == Instance;
        }
    }
    return false;
}

bool ParseOldKey(const FString& File, FOldKey& Out)
{
    if (!File.EndsWith(TEXT(".sav"), ESearchCase::CaseSensitive)) { return false; }
    const FString Slot = File.LeftChop(4);
    if (!Slot.EndsWith(TEXT("_A"), ESearchCase::CaseSensitive) && !Slot.EndsWith(TEXT("_B"), ESearchCase::CaseSensitive)) { return false; }
    Out.File = File;
    Out.Prefix = Slot.LeftChop(2);
    if (Out.Prefix.StartsWith(TEXT("Weapon"), ESearchCase::CaseSensitive))
    {
        Out.Kind = EKind::Legacy;
        if (Out.Prefix == TEXT("WeaponProfile")) { Out.Prefix = TEXT("Campaign"); }
        else if (Out.Prefix == TEXT("WeaponPlaytest")) { Out.Prefix = TEXT("CampaignPlaytest"); }
        else if (Out.Prefix.StartsWith(TEXT("WeaponProfileTest_"), ESearchCase::CaseSensitive))
        {
            Out.Prefix = TEXT("CampaignTest_") + Out.Prefix.Mid(18);
            return IsTestPrefix(Out.Prefix);
        }
        else { return false; }
        return true;
    }
    const int32 History = Slot.Find(TEXT("_H_"), ESearchCase::CaseSensitive);
    if (History != INDEX_NONE)
    {
        Out.Kind = EKind::History;
        Out.Prefix = Slot.Left(History);
        if (!IsHistorySlot(Out.Prefix, Slot)) { return false; }
    }
    return IsCampaignPrefix(Out.Prefix);
}

bool Enumerate(const FString& Root, const FString& OnlyPrefix, TArray<FOldKey>& Keys)
{
    WIN32_FIND_DATAW Item;
    HANDLE Search = ::FindFirstFileW(*ToWindowsPath(Root / TEXT("*")), &Item);
    if (Search == INVALID_HANDLE_VALUE) { return ::GetLastError() == ERROR_FILE_NOT_FOUND; }
    bool bSafe = true;
    do
    {
        FOldKey Key;
        if (!ParseOldKey(Item.cFileName, Key) || (!OnlyPrefix.IsEmpty() && Key.Prefix != OnlyPrefix)) { continue; }
        if (Item.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
        {
            bSafe = false;
            break;
        }
        Key.Identity = FString::Printf(TEXT("%s %08x%08x %08x%08x %08x%08x"),
            *Key.File, Item.nFileSizeHigh, Item.nFileSizeLow, Item.ftCreationTime.dwHighDateTime,
            Item.ftCreationTime.dwLowDateTime, Item.ftLastWriteTime.dwHighDateTime, Item.ftLastWriteTime.dwLowDateTime);
        Keys.Add(MoveTemp(Key));
    } while (::FindNextFileW(Search, &Item));
    const DWORD Last = ::GetLastError();
    ::FindClose(Search);
    return bSafe && Last == ERROR_NO_MORE_FILES;
}

bool CurrentRoot(const FString& Root, const FString& Canonical)
{
    FString Actual;
    if (!TryResolveStorageRoot(Root, Actual) || !Actual.Equals(Canonical, ESearchCase::IgnoreCase)) { return false; }
    for (FString Part = Root; Part.Len() > 3; Part = FPaths::GetPath(Part))
    {
        const DWORD Flags = ::GetFileAttributesW(*ToWindowsPath(Part));
        if (Flags == INVALID_FILE_ATTRIBUTES)
        {
            if (!IsMissingPathError(::GetLastError())) { return false; }
        }
        else if (Flags & FILE_ATTRIBUTE_REPARSE_POINT) { return false; }
    }
    return true;
}

bool PublishMarker(const FString& Path, const FString& Body)
{
    const FString Temp = ToWindowsPath(Path + TEXT(".") + FGuid::NewGuid().ToString() + TEXT(".tmp"));
    const FString Target = ToWindowsPath(Path);
    const HANDLE File = ::CreateFileW(*Temp, GENERIC_WRITE, 0, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_WRITE_THROUGH, nullptr);
    if (File == INVALID_HANDLE_VALUE) { return false; }
    const FTCHARToUTF8 Bytes(*Body);
    DWORD Written = 0;
    const bool bWritten = ::WriteFile(File, Bytes.Get(), Bytes.Length(), &Written, nullptr)
        && Written == DWORD(Bytes.Length()) && ::FlushFileBuffers(File);
    const bool bClosed = ::CloseHandle(File) != 0;
    if (!bWritten || !bClosed || !::MoveFileExW(*Temp, *Target, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { return false; }
    FString Readback;
    return FFileHelper::LoadFileToString(Readback, *Path) && Readback.Equals(Body, ESearchCase::CaseSensitive);
}

void InterruptAt(int32 Boundary)
{
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
    int32 Requested = -1;
    if (FParse::Param(FCommandLine::Get(), TEXT("Passage54Synthetic"))
        && FParse::Value(FCommandLine::Get(), TEXT("Passage54Interrupt="), Requested) && Requested == Boundary)
    {
        UE_LOG(LogTemp, Display, TEXT("EPOCH54 INTERRUPT step=%d"), Boundary);
        GLog->Flush();
        FPlatformMisc::RequestExitWithStatus(true, 54, TEXT("CampaignEpochInterruption"));
    }
#endif
}

bool OpenBarrier(const FString& Root, const FString& Canonical, const FString& Prefix)
{
    if (!IsCampaignPrefix(Prefix)) { return false; }
    const bool bLimited = Prefix != TEXT("Campaign");
    const FString OnlyPrefix = bLimited ? Prefix : FString();
    const FString Marker = Root / (bLimited ? TEXT("GirlSaviorEpoch1_") + Prefix + TEXT(".state")
        : FString(TEXT("GirlSaviorEpoch1.state")));
    FLeases Guards;
    if (!Guards.Acquire(Canonical, TEXT("GirlSaviorEpochBarrier")) || !CurrentRoot(Root, Canonical)) { return false; }
    const FString RootPath = ToWindowsPath(Root);
    if (::GetFileAttributesW(*RootPath) == INVALID_FILE_ATTRIBUTES && !IFileManager::Get().MakeDirectory(*Root, true)) { return false; }
    if (!CurrentRoot(Root, Canonical) || (::GetFileAttributesW(*RootPath) & FILE_ATTRIBUTE_REPARSE_POINT)) { return false; }
    const DWORD Attributes = ::GetFileAttributesW(*ToWindowsPath(Marker));
    FString Previous;
    if (Attributes != INVALID_FILE_ATTRIBUTES)
    {
        if (Attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) { return false; }
        if (IFileManager::Get().FileSize(*Marker) > 4 * 1024 * 1024
            || !FFileHelper::LoadFileToString(Previous, *Marker)) { return false; }
        if (Previous.Equals(Complete, ESearchCase::CaseSensitive)) { return true; }
        if (Previous.StartsWith(TEXT("GirlSaviorEpoch")) && !Previous.StartsWith(TEXT("GirlSaviorEpoch1 "))) { return false; }
    }
    else if (!IsMissingPathError(::GetLastError())) { return false; }

    TArray<FOldKey> Observed;
    if (!Enumerate(Root, OnlyPrefix, Observed)) { return false; }
    TArray<FString> Writers{Prefix};
    for (const FOldKey& Key : Observed) { Writers.AddUnique(Key.Prefix); }
    Writers.Sort();
    for (const FString& Writer : Writers)
    {
        if (!Guards.Acquire(Canonical, Writer)) { return false; }
    }

    // A restart never treats text from a pending marker as a filesystem path.
    TArray<FOldKey> Keys;
    if (!Enumerate(Root, OnlyPrefix, Keys)) { return false; }
    FString Manifest(Pending);
    TArray<FString> PreviousLines;
    if (Previous.StartsWith(Pending, ESearchCase::CaseSensitive)) { Previous.ParseIntoArrayLines(PreviousLines); }
    for (const auto& Key : Keys)
    {
        if (!Writers.Contains(Key.Prefix)) { return false; }
        if (!PreviousLines.IsEmpty() && !PreviousLines.Contains(Key.Identity)) { return false; }
        Manifest += Key.Identity + TEXT("\n");
    }
    if (!CurrentRoot(Root, Canonical) || (PreviousLines.IsEmpty() && !PublishMarker(Marker, Manifest))) { return false; }
    for (FOldKey& Key : Keys)
    {
        const FString Path = ToWindowsPath(Root / Key.File);
        const HANDLE File = ::CreateFileW(*Path, GENERIC_READ | DELETE, 0, nullptr, OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (File == INVALID_HANDLE_VALUE)
        {
            UE_LOG(LogTemp, Warning, TEXT("Epoch preflight failed for %s error=%u"), *Key.File, ::GetLastError());
            return false;
        }
        Key.LockedFile = MakeShared<FLockedFile>(File);
        BY_HANDLE_FILE_INFORMATION Info{};
        if (!::GetFileInformationByHandle(File, &Info) || Info.nNumberOfLinks != 1
            || (Info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) || Info.nFileSizeHigh != 0
            || Info.nFileSizeLow < 4 || Info.nFileSizeLow > 32 * 1024 * 1024) { return false; }
        TArray<uint8> Bytes;
        Bytes.SetNumUninitialized(Info.nFileSizeLow);
        DWORD Read = 0;
        uint8* Header = Bytes.GetData();
        if (!::ReadFile(File, Header, Info.nFileSizeLow, &Read, nullptr) || Read != Info.nFileSizeLow) { return false; }
        const FString Digest = TEXT("hash ") + Key.File + TEXT(" ") + FSHA1::HashBuffer(Header, Read).ToString();
        if (PreviousLines.Contains(TEXT("verified")) && !PreviousLines.Contains(Digest)) { return false; }
        Manifest += Digest + TEXT("\n");
        if (Key.Kind == EKind::Bank && Read >= 16 && !FMemory::Memcmp(Header, "GSAV", 4))
        {
            uint32 Version;
            FMemory::Memcpy(&Version, Header + 4, sizeof(Version));
            if (Version == 0 || Version > 20) { return false; }
            FMemory::Memcpy(&Key.Generation, Header + 8, 8);
            if (Read > 40)
            {
                uint32 PayloadBytes = 0, Crc = 0;
                FMemory::Memcpy(&PayloadBytes, Header + 32, 4);
                FMemory::Memcpy(&Crc, Header + 36, 4);
                Key.bIntactEnvelope = PayloadBytes == Read - 40
                    && FCrc::MemCrc32(Header + 40, PayloadBytes, FCrc::MemCrc32(Header, 36)) == Crc;
            }
        }
        else if (Key.Kind == EKind::Legacy && !FMemory::Memcmp(Header, "GVAS", 4))
        {
            constexpr ANSICHAR Owner[] = "/Script/GirlSavior.GirlSaviorWeaponSaveGame";
            bool bOwned = false;
            for (int32 Offset = 4; Offset + int32(sizeof(Owner)) - 1 <= Bytes.Num(); ++Offset)
            {
                if (!FMemory::Memcmp(Header + Offset, Owner, sizeof(Owner) - 1)) { bOwned = true; break; }
            }
            if (!bOwned) { return false; }
        }
        else if (Key.Kind != EKind::History || FMemory::Memcmp(Header, "GSH1", 4)) { return false; }
    }
    Manifest += TEXT("verified\n");
    if (!CurrentRoot(Root, Canonical) || !PublishMarker(Marker, Manifest)) { return false; }
    Keys.Sort([](const FOldKey& A, const FOldKey& B)
    {
        if (A.Kind != B.Kind) { return A.Kind < B.Kind; }
        if (A.bIntactEnvelope != B.bIntactEnvelope) { return !A.bIntactEnvelope; }
        if (A.Generation != B.Generation) { return A.Generation < B.Generation; }
        return A.File < B.File;
    });
    int32 Boundary = 0;
    InterruptAt(Boundary);
    for (FOldKey& Key : Keys)
    {
        const FString Path = ToWindowsPath(Root / Key.File);
        FILE_DISPOSITION_INFO Disposition{1};
        if (!CurrentRoot(Root, Canonical)
            || !::SetFileInformationByHandle(Key.LockedFile->Value, FileDispositionInfo, &Disposition, sizeof(Disposition))) { return false; }
        Key.LockedFile.Reset();
        if (::GetFileAttributesW(*Path) != INVALID_FILE_ATTRIBUTES
            || !IsMissingPathError(::GetLastError()))
        {
            UE_LOG(LogTemp, Warning, TEXT("Epoch removal failed for %s error=%u"), *Key.File, ::GetLastError());
            return false;
        }
        UE_LOG(LogTemp, Display, TEXT("EPOCH54 removed=%s"), *Key.File);
        InterruptAt(++Boundary);
    }
    TArray<FOldKey> Remaining;
    if (!CurrentRoot(Root, Canonical) || !Enumerate(Root, OnlyPrefix, Remaining) || !Remaining.IsEmpty()) { return false; }
    InterruptAt(++Boundary);
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(), TEXT("Passage54Synthetic"))
        && FParse::Param(FCommandLine::Get(), TEXT("Passage54DelayReadback"))) { return false; }
#endif
    if (!PublishMarker(Marker, Complete)) { return false; }
    InterruptAt(++Boundary);
    UE_LOG(LogTemp, Display, TEXT("EPOCH54 complete prefix=%s deleted=%d"), *Prefix, Keys.Num());
    return true;
}
}
