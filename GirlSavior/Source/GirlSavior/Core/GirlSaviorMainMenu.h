#pragma once

#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GirlSaviorMainMenu.generated.h"

class UGirlSaviorCampDefinition;
class UGirlSaviorCampaignSaveSubsystem;
class UGirlSaviorSessionMenuWidget;

namespace GirlSavior::MainMenu
{
bool IsMenuWorld(const UWorld& World);
bool Open(UWorld& World, FSimpleDelegate OnFailure = {});
}

UCLASS()
class AGirlSaviorMainMenuGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AGirlSaviorMainMenuGameMode();
};

UCLASS()
class AGirlSaviorMainMenuPlayerController : public APlayerController
{
    GENERATED_BODY()

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
    UGirlSaviorCampaignSaveSubsystem* GetCampaignSave() const;
    void RefreshMenu(const FText& OverrideStatus = FText::GetEmpty());
    void ContinueCampaign();
    void StartCampaign();
    void RecoverCampaign();
    FName ResolveCampBootstrapMap(FText& OutError) const;
    void SetTravelPending(bool bPending);
    void HandleExpeditionTravelFailure(UWorld& World, const FText& Error);
    void HandleTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Error);

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorCampDefinition> Camp;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorSessionMenuWidget> Menu;

    FGuid DisplayedCampaignId;
    FGuid DisplayedRecoveryOfferId;
    int64 DisplayedGeneration = 0;
    bool bTravelPending = false;
    bool bRetryNewGame = false;
};
