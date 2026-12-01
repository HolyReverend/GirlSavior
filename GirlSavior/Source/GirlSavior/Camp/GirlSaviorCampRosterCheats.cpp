#include "Save/GirlSaviorCampaignSaveSubsystem.h"

#if !UE_BUILD_SHIPPING

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/OutputDevice.h"
#include "Support/GirlSaviorHeroineDefinition.h"

namespace
{
void GrantAllCampHeroines(const TArray<FString>& Args, UWorld* World, FOutputDevice& Output)
{
	if (!Args.IsEmpty())
	{
		Output.Log(TEXT("Usage: sv_giveallheroines"));
		return;
	}

	auto* GameInstance = World && World->IsGameWorld() && World->GetNetMode() == NM_Standalone
        ? World->GetGameInstance() : nullptr;
    auto* Campaign = GameInstance ? GameInstance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
	if (!Campaign)
	{
		Output.Log(TEXT("sv_giveallheroines requires a local game session."));
		return;
	}

	const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
		TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
	if (!Camp || Camp->Roster.IsEmpty())
	{
		Output.Log(TEXT("sv_giveallheroines could not load the Camp heroine roster."));
		return;
	}

	TArray<FName> HeroineIds;
	HeroineIds.Reserve(Camp->Roster.Num());
	for (const UGirlSaviorHeroineDefinition* Heroine : Camp->Roster)
	{
		if (!Heroine || Heroine->HeroineId.IsNone() || !Heroine->ActiveAbility || !Heroine->PassiveAbility)
		{
			Output.Log(TEXT("sv_giveallheroines found a heroine without an ID or a complete ability pair."));
			return;
		}
		HeroineIds.AddUnique(Heroine->HeroineId);
	}

	FText Error;
	if (Campaign->EnsureCampaignLoaded(Camp->WeaponTable.Get(), Error) != EGirlSaviorCampaignLoadStatus::Ready)
	{
		Output.Logf(TEXT("sv_giveallheroines: %s"), *Error.ToString());
		return;
	}
	const auto Result = Campaign->TryCommitHeroineRescues(*Camp->WeaponTable, Campaign->GetCampaignId(), HeroineIds, Error);
	if (Result != EGirlSaviorCampaignCommitResult::Applied && Result != EGirlSaviorCampaignCommitResult::AlreadyApplied)
	{
		Output.Logf(TEXT("sv_giveallheroines: %s"), *Error.ToString());
		return;
	}

	if (auto* Controller = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController()))
	{
		Controller->RefreshRescuedHeroineProgress();
	}
	Output.Logf(TEXT("All %d Camp heroines and their ability pairs are unlocked in this campaign."), HeroineIds.Num());
}

FAutoConsoleCommandWithWorldArgsAndOutputDevice GiveAllHeroinesCommand(
	TEXT("sv_giveallheroines"),
	TEXT("Permanently unlock the full Camp heroine roster and its abilities in the local campaign."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&GrantAllCampHeroines), ECVF_Cheat);
}

#endif
