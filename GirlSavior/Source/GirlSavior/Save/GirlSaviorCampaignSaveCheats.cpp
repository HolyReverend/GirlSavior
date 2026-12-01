#include "Save/GirlSaviorCampaignSaveSubsystem.h"

#if !UE_BUILD_SHIPPING

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/OutputDevice.h"

namespace
{
UGirlSaviorCampaignSaveSubsystem* GetLocalCampaign(UWorld* World)
{
	UGameInstance* GameInstance = World && World->IsGameWorld() && World->GetNetMode() == NM_Standalone
		? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
}

void QueueCampaignReset(const TArray<FString>& Args, UWorld* World, FOutputDevice& Output)
{
	if (!Args.IsEmpty())
	{
		Output.Log(TEXT("Usage: sv_savedelete"));
		return;
	}

	auto* Campaign = GetLocalCampaign(World);
	if (!Campaign)
	{
		Output.Log(TEXT("sv_savedelete requires a local game session."));
		return;
	}

	FText Error;
	if (!Campaign->RequestResetOnSessionEnd(Error))
	{
		Output.Log(Error.ToString());
		return;
	}
	Output.Log(TEXT("Campaign reset queued. Exit the game or stop Play In Editor normally to delete this session's saves."));
}

FAutoConsoleCommandWithWorldArgsAndOutputDevice SaveDeleteCommand(
	TEXT("sv_savedelete"),
	TEXT("Queue deletion of the local campaign saves when the session ends normally."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&QueueCampaignReset), ECVF_Cheat);

}

#endif
