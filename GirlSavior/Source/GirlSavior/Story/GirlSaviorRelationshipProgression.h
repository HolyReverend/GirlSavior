#pragma once

#include "CoreMinimal.h"

struct FGirlSaviorCampaignState;

enum class EGirlSaviorLioraStoryStage : uint8
{
    Unrescued, Rescued, Acquainted, Trusted, Friendship, Romance
};

struct FGirlSaviorLioraStoryProgress
{
    EGirlSaviorLioraStoryStage Stage = EGirlSaviorLioraStoryStage::Unrescued;
    FName NextSceneId;
    FName LastCompletedSceneId;
    bool bWaitingForExpeditionObjective = false;
    bool bCanTalkAboutRoutes = false;
};

namespace GirlSavior::Story
{
inline const FName LioraHeroineId(TEXT("Liora"));
inline const FName LioraIntroductionSceneId(TEXT("C01_M01"));
inline const FName LioraRouteTalkSceneId(TEXT("C02_T01"));
inline const FName LioraTrustSceneId(TEXT("C02_S01"));
inline const FName LioraClosenessSceneId(TEXT("C02_S02"));
inline const FName LioraFriendshipSceneId(TEXT("C02_S03"));
inline const FName LioraRomanceSceneId(TEXT("C02_S04"));
inline const FName LioraRequestSceneId(TEXT("C02_R01"));
inline const FName LioraHandoverSceneId(TEXT("C02_R02"));
inline const FName LioraConductorSceneId(TEXT("C02_S05"));
inline const FName LioraCopperRingId(TEXT("LioraCopperRing"));

FGirlSaviorLioraStoryProgress ResolveLioraStoryProgress(const FGirlSaviorCampaignState& State);
bool CanSearchForLioraCopperRing(const FGirlSaviorCampaignState& State);
bool IsLioraPersonalRequestScene(FName SceneId);
bool CanStartLioraStoryScene(const FGirlSaviorCampaignState& State, FName SceneId);
bool IsStoryCampReady(const FGirlSaviorCampaignState* State);
FName GetLioraStorySceneLocation(FName SceneId);
}
