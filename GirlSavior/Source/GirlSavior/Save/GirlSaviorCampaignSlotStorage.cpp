#include "Save/GirlSaviorCampaignSlotStorage.h"

#if PLATFORM_WINDOWS
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Windows/WindowsHWrapper.h"
#endif

#define LOCTEXT_NAMESPACE "GirlSaviorCampaignSlotStorage"

namespace
{
bool IsHistorySlot(const FString& Prefix, const FString& Key)
{
    const FString Stem = Prefix + TEXT("_H_");
    if (Key.Len() != Stem.Len() + 66 || !Key.StartsWith(Stem, ESearchCase::CaseSensitive)
        || !(Key.EndsWith(TEXT("_A"), ESearchCase::CaseSensitive) || Key.EndsWith(TEXT("_B"), ESearchCase::CaseSensitive)))
    {
        return false;
    }
    for (int32 Index = Stem.Len(); Index < Stem.Len() + 64; ++Index)
    {
        const TCHAR Ch = Key[Index];
        if (!(Ch >= '0' && Ch <= '9') && !(Ch >= 'a' && Ch <= 'f')) { return false; }
    }
    return true;
}

class FMemoryCampaignSlotStorage final : public IGirlSaviorCampaignSlotStorage
{
public:
	FGirlSaviorSlotRead Read(const FString& SlotName) override
	{
		if (const TArray<uint8>* Bytes = Slots.Find(SlotName))
		{
			return {EGirlSaviorSlotReadStatus::Present, *Bytes};
		}
		return {};
	}

	bool Write(const FString& SlotName, const TArray<uint8>& Bytes) override
	{
		Slots.Add(SlotName, Bytes);
		return true;
	}

#if !UE_BUILD_SHIPPING
	bool DeleteForReset(const FString& SlotName) override
	{
		Slots.Remove(SlotName);
        return true;
    }

    bool DeleteHistoryForReset(const FString& Prefix) override
    {
        for (auto It = Slots.CreateIterator(); It; ++It)
        {
            if (IsHistorySlot(Prefix, It.Key())) { It.RemoveCurrent(); }
        }
        return true;
    }
#endif

private:
	TMap<FString, TArray<uint8>> Slots;
};

#if PLATFORM_WINDOWS
constexpr int32 CampaignLocalUserIndex = 0;

bool IsCampaignSlotKey(const FString& Key)
{
	if (Key.IsEmpty())
	{
		return false;
	}

	for (const TCHAR Character : Key)
	{
		if (!(Character >= TEXT('A') && Character <= TEXT('Z'))
			&& !(Character >= TEXT('a') && Character <= TEXT('z'))
			&& !(Character >= TEXT('0') && Character <= TEXT('9'))
			&& Character != TEXT('_'))
		{
			return false;
		}
	}
	return true;
}

bool IsMissingPathError(DWORD Error)
{
	return Error == ERROR_FILE_NOT_FOUND || Error == ERROR_PATH_NOT_FOUND;
}

FString ToWindowsPath(const FString& AbsolutePath)
{
	FString WindowsPath = AbsolutePath.Replace(TEXT("/"), TEXT("\\"));
	if (WindowsPath.Len() >= MAX_PATH && !WindowsPath.StartsWith(TEXT("\\\\?\\")))
	{
		if (WindowsPath.StartsWith(TEXT("\\\\")))
		{
			return TEXT("\\\\?\\UNC\\") + WindowsPath.Mid(2);
		}
		WindowsPath = TEXT("\\\\?\\") + WindowsPath;
	}
	return WindowsPath;
}

void CloseStorageHandle(HANDLE Handle)
{
	const bool bClosed = ::CloseHandle(Handle) != 0;
	ensureAlwaysMsgf(bClosed, TEXT("Failed to close a campaign storage handle."));
}

bool TryResolveStorageRoot(const FString& StorageRoot, FString& OutCanonicalRoot)
{
	// Resolve the nearest existing directory so the lease stays the same once SaveGames is created.
	FString ExistingDirectory = StorageRoot;
	FString MissingDirectories;
	for (;;)
	{
		const FString WindowsDirectory = ToWindowsPath(ExistingDirectory);
		const DWORD Attributes = ::GetFileAttributesW(*WindowsDirectory);
		if (Attributes != INVALID_FILE_ATTRIBUTES)
		{
			if ((Attributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
			{
				return false;
			}

			const HANDLE Directory = ::CreateFileW(*WindowsDirectory, FILE_READ_ATTRIBUTES,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
				FILE_FLAG_BACKUP_SEMANTICS, nullptr);
			if (Directory == INVALID_HANDLE_VALUE)
			{
				return false;
			}

			const DWORD PathFlags = FILE_NAME_NORMALIZED | VOLUME_NAME_DOS;
			const DWORD RequiredLength = ::GetFinalPathNameByHandleW(Directory, nullptr, 0, PathFlags);
			TArray<TCHAR> CanonicalPath;
			CanonicalPath.SetNumUninitialized(RequiredLength);
			const DWORD PathLength = RequiredLength > 0
				? ::GetFinalPathNameByHandleW(Directory, CanonicalPath.GetData(), RequiredLength, PathFlags)
				: 0;
			CloseStorageHandle(Directory);
			if (PathLength == 0 || PathLength >= RequiredLength)
			{
				return false;
			}

			OutCanonicalRoot = FString(static_cast<int32>(PathLength), CanonicalPath.GetData()) / MissingDirectories;
			FPaths::NormalizeDirectoryName(OutCanonicalRoot);
			return true;
		}

		if (!IsMissingPathError(::GetLastError()) || ExistingDirectory.EndsWith(TEXT(":/")))
		{
			return false;
		}
		const FString ParentDirectory = FPaths::GetPath(ExistingDirectory);
		if (ParentDirectory.IsEmpty() || ParentDirectory == ExistingDirectory)
		{
			return false;
		}
		MissingDirectories = FPaths::GetCleanFilename(ExistingDirectory) / MissingDirectories;
		ExistingDirectory = ParentDirectory;
		if (ExistingDirectory.EndsWith(TEXT(":")))
		{
			ExistingDirectory += TEXT("/");
		}
	}
}

FString MakeLeaseName(const FString& CanonicalStorageRoot, const FString& CampaignPrefix)
{
	const FString LeaseKey = (CanonicalStorageRoot / CampaignPrefix).ToUpper();
	const FTCHARToUTF8 LeaseKeyUtf8(*LeaseKey);
	const FSHAHash LeaseHash = FSHA1::HashBuffer(LeaseKeyUtf8.Get(), LeaseKeyUtf8.Length());
	return TEXT("Global\\GirlSaviorCampaign_") + LeaseHash.ToString();
}

class FLocalCampaignSlotStorage final : public IGirlSaviorCampaignSlotStorage
{
public:
	FLocalCampaignSlotStorage(FString InStorageRoot, const FString& CampaignPrefix, HANDLE InLease,
		const FString& LegacyPrefix, FString InCanonicalStorageRoot)
		: StorageRoot(MoveTemp(InStorageRoot))
		, NamespacePrefix(CampaignPrefix)
		, SlotA(CampaignPrefix + TEXT("_A"))
		, SlotB(CampaignPrefix + TEXT("_B"))
#if !UE_BUILD_SHIPPING
		, LeasedStorageRoot(MoveTemp(InCanonicalStorageRoot))
		, LegacySlotA(LegacyPrefix.IsEmpty() ? FString() : LegacyPrefix + TEXT("_A"))
		, LegacySlotB(LegacyPrefix.IsEmpty() ? FString() : LegacyPrefix + TEXT("_B"))
#endif
		, Lease(InLease)
	{
	}

	~FLocalCampaignSlotStorage() override
	{
		const bool bReleased = ::ReleaseMutex(Lease) != 0;
		ensureAlwaysMsgf(bReleased, TEXT("The campaign storage lease must be released on its acquiring thread."));
		CloseStorageHandle(Lease);
	}

	FGirlSaviorSlotRead Read(const FString& SlotName) override
	{
		if (!IsInGameThread() || !IsCampaignSlotKey(SlotName))
		{
			return {EGirlSaviorSlotReadStatus::Unavailable, {}};
		}

		const FString SlotPath = ToWindowsPath(StorageRoot / (SlotName + TEXT(".sav")));
		WIN32_FILE_ATTRIBUTE_DATA Attributes;
		if (!::GetFileAttributesExW(*SlotPath, GetFileExInfoStandard, &Attributes))
		{
			if (!IsMissingPathError(::GetLastError()))
			{
				return {EGirlSaviorSlotReadStatus::Unavailable, {}};
			}
			FString CanonicalRoot;
			return TryResolveStorageRoot(StorageRoot, CanonicalRoot)
				? FGirlSaviorSlotRead{}
				: FGirlSaviorSlotRead{EGirlSaviorSlotReadStatus::Unavailable, {}};
		}
		if ((Attributes.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
		{
			return {EGirlSaviorSlotReadStatus::Unavailable, {}};
		}
		if (Attributes.nFileSizeHigh != 0 || Attributes.nFileSizeLow > GirlSavior::CampaignStorage::MaxCampaignSlotBytes)
		{
			// An oversized slot might belong to a newer build. Preserve it without loading the payload.
			return {EGirlSaviorSlotReadStatus::Unavailable, {}};
		}
		if (Attributes.nFileSizeLow == 0)
		{
			return {EGirlSaviorSlotReadStatus::Present, {}};
		}

		TArray<uint8> Bytes;
		if (!UGameplayStatics::LoadDataFromSlot(Bytes, SlotName, CampaignLocalUserIndex))
		{
			return {EGirlSaviorSlotReadStatus::Unavailable, {}};
		}
		return {EGirlSaviorSlotReadStatus::Present, MoveTemp(Bytes)};
	}

	bool Write(const FString& SlotName, const TArray<uint8>& Bytes) override
	{
		return IsInGameThread() && (SlotName == SlotA || SlotName == SlotB || IsHistorySlot(NamespacePrefix, SlotName))
			&& UGameplayStatics::SaveDataToSlot(Bytes, SlotName, CampaignLocalUserIndex);
	}

#if !UE_BUILD_SHIPPING
	bool DeleteForReset(const FString& SlotName) override
	{
		const bool bAllowedSlot = SlotName.Equals(SlotA, ESearchCase::CaseSensitive)
			|| SlotName.Equals(SlotB, ESearchCase::CaseSensitive)
			|| SlotName.Equals(LegacySlotA, ESearchCase::CaseSensitive)
			|| SlotName.Equals(LegacySlotB, ESearchCase::CaseSensitive)
            || IsHistorySlot(NamespacePrefix, SlotName);
		if (!IsInGameThread() || SlotName.IsEmpty()
			|| !bAllowedSlot || !IsStorageRootStillLeased())
		{
			return false;
		}

		const FString SlotPath = ToWindowsPath(StorageRoot / (SlotName + TEXT(".sav")));
		const DWORD Attributes = ::GetFileAttributesW(*SlotPath);
		if (Attributes == INVALID_FILE_ATTRIBUTES)
		{
			return IsMissingPathError(::GetLastError());
		}
		if ((Attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0)
		{
			return false;
		}

		UGameplayStatics::DeleteGameInSlot(SlotName, CampaignLocalUserIndex);
		return ::GetFileAttributesW(*SlotPath) == INVALID_FILE_ATTRIBUTES
			&& IsMissingPathError(::GetLastError()) && IsStorageRootStillLeased();
	}
    bool DeleteHistoryForReset(const FString& Prefix) override
    {
        if (!Prefix.Equals(NamespacePrefix, ESearchCase::CaseSensitive) || !IsInGameThread() || !IsStorageRootStillLeased()) { return false; }
        WIN32_FIND_DATAW Item;
        const FString Pattern = ToWindowsPath(StorageRoot / (Prefix + TEXT("_H_*.sav")));
        const HANDLE Search = ::FindFirstFileW(*Pattern, &Item);
        if (Search == INVALID_HANDLE_VALUE) { return IsMissingPathError(::GetLastError()); }
        bool bDeleted = true;
        do
        {
            const FString Key = FPaths::GetBaseFilename(Item.cFileName);
            if (IsHistorySlot(Prefix, Key) && !DeleteForReset(Key))
            {
                bDeleted = false;
                break;
            }
        } while (::FindNextFileW(Search, &Item));
        const DWORD LastError = ::GetLastError();
        ::FindClose(Search);
        return bDeleted && LastError == ERROR_NO_MORE_FILES && IsStorageRootStillLeased();
    }
#endif

private:
#if !UE_BUILD_SHIPPING
	bool IsStorageRootStillLeased() const
	{
		FString CurrentCanonicalRoot;
		return TryResolveStorageRoot(StorageRoot, CurrentCanonicalRoot)
			&& CurrentCanonicalRoot.Equals(LeasedStorageRoot, ESearchCase::IgnoreCase);
	}
#endif

	const FString StorageRoot;
	const FString NamespacePrefix;
	const FString SlotA;
	const FString SlotB;
#if !UE_BUILD_SHIPPING
	const FString LeasedStorageRoot;
	const FString LegacySlotA;
	const FString LegacySlotB;
#endif
	const HANDLE Lease;
};
#endif
}

TUniquePtr<IGirlSaviorCampaignSlotStorage> MakeGirlSaviorMemoryCampaignSlotStorage()
{
	return MakeUnique<FMemoryCampaignSlotStorage>();
}

TUniquePtr<IGirlSaviorCampaignSlotStorage> MakeGirlSaviorLocalCampaignSlotStorage(
	const FString& CampaignPrefix, FText& OutError, const FString& LegacyPrefix)
{
#if PLATFORM_WINDOWS
	if (!IsInGameThread() || !IsCampaignSlotKey(CampaignPrefix)
		|| (!LegacyPrefix.IsEmpty() && !IsCampaignSlotKey(LegacyPrefix)))
	{
		OutError = LOCTEXT("InvalidNamespace", "The local campaign could not be opened. Restart the game and try again.");
		return nullptr;
	}

	FString StorageRoot = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames"));
	FPaths::NormalizeDirectoryName(StorageRoot);
	FString CanonicalStorageRoot;
	if (!TryResolveStorageRoot(StorageRoot, CanonicalStorageRoot))
	{
		OutError = LOCTEXT("StorageRootUnavailable", "The save folder is unavailable. Check access to the folder and try again.");
		return nullptr;
	}

	const FString LeaseName = MakeLeaseName(CanonicalStorageRoot, CampaignPrefix);
	const HANDLE Lease = ::CreateMutexW(nullptr, 1, *LeaseName);
	if (Lease == nullptr)
	{
		OutError = LOCTEXT("LeaseUnavailable", "The local campaign could not be locked. Check access to the save folder and try again.");
		return nullptr;
	}
	if (::GetLastError() == ERROR_ALREADY_EXISTS)
	{
		// Waiting on an existing mutex would allow a second owner on the same thread.
		CloseStorageHandle(Lease);
		OutError = LOCTEXT("NamespaceBusy", "This campaign is already open. Close the other game or editor session and try again.");
		return nullptr;
	}

	OutError = FText::GetEmpty();
	return MakeUnique<FLocalCampaignSlotStorage>(MoveTemp(StorageRoot), CampaignPrefix, Lease,
		LegacyPrefix, MoveTemp(CanonicalStorageRoot));
#else
	OutError = LOCTEXT("UnsupportedPlatform", "Local campaign saves are available on 64-bit Windows.");
	return nullptr;
#endif
}

#undef LOCTEXT_NAMESPACE
