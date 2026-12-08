#include "Story/GirlSaviorRelationshipProgression.h"

#include "Save/GirlSaviorCampaignSaveGame.h"

namespace GirlSavior::Story
{
FGirlSaviorLioraStoryProgress ResolveLioraStoryProgress(const FGirlSaviorCampaignState& State)
{
    using EStage = EGirlSaviorLioraStoryStage;
    using ERelationship = EGirlSaviorLioraRelationship;
    if (!State.RescuedHeroineIds.Contains(LioraHeroineId))
    {
        return {};
    }

    const auto& Story = State.Story;
    if (!Story.HasCompletedScene(LioraIntroductionSceneId))
    {
        return {EStage::Rescued, LioraIntroductionSceneId, NAME_None, false, false};
    }
    if (!Story.HasCompletedScene(LioraTrustSceneId))
    {
        return {EStage::Acquainted, LioraTrustSceneId, LioraIntroductionSceneId, false, true};
    }
    if (Story.LioraRelationship != ERelationship::Undecided)
    {
        const bool bRomance = Story.LioraRelationship == ERelationship::Romance;
        const FName FollowUp = bRomance ? LioraRomanceSceneId : LioraFriendshipSceneId;
        const bool bFollowUpComplete = Story.HasCompletedScene(FollowUp);
        return {bRomance ? EStage::Romance : EStage::Friendship, bFollowUpComplete ? NAME_None : FollowUp,
            bFollowUpComplete ? FollowUp : LioraClosenessSceneId, false, true};
    }

    const bool bWaitForObjective = !Story.LioraClosenessQualifyingRunId.IsValid();
    return {EStage::Trusted, bWaitForObjective ? NAME_None : LioraClosenessSceneId,
        LioraTrustSceneId, bWaitForObjective, true};
}

bool CanStartLioraStoryScene(const FGirlSaviorCampaignState& State, const FName SceneId)
{
    const auto Progress = ResolveLioraStoryProgress(State);
    return !SceneId.IsNone() && (SceneId == Progress.NextSceneId
        || (SceneId == LioraRouteTalkSceneId && Progress.bCanTalkAboutRoutes));
}

bool IsStoryCampReady(const FGirlSaviorCampaignState* State)
{
    return State && State->ResumeDestination == EGirlSaviorResumeDestination::Camp
        && !State->GetActiveExpeditionCheckpoint() && !State->PendingExpeditionResultRunId.IsValid();
}

FName GetLioraStorySceneLocation(const FName SceneId)
{
    if (SceneId == LioraIntroductionSceneId)
    {
        return TEXT("Campfire");
    }
    return SceneId == LioraRouteTalkSceneId || SceneId == LioraTrustSceneId
        || SceneId == LioraClosenessSceneId || SceneId == LioraFriendshipSceneId || SceneId == LioraRomanceSceneId
        ? FName(TEXT("ExpeditionTable")) : NAME_None;
}
}
