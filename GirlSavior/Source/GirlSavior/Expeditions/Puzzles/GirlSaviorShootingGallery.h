#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Expeditions/Puzzles/Presentation/GalleryArt.h"
#include "Expeditions/Puzzles/Presentation/GalleryDisplay.h"
#include "Expeditions/Puzzles/Presentation/GalleryCurtain.h"
#include "Expeditions/Puzzles/Presentation/GalleryFinale.h"
#include "GirlSaviorShootingGallery.generated.h"

class AGirlSaviorCombatEncounter;
class AGirlSaviorPlayerCameraManager;
class AGirlSaviorExpeditionRoute;
class AGirlSaviorLootCache;
class UAudioComponent;
class UBoxComponent;
class USoundBase;

UCLASS()
class GIRLSAVIOR_API AGirlSaviorShootingGallery : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorShootingGallery();
    bool Install(int32 Tier, uint32 Seed, AGirlSaviorExpeditionRoute& Route, AGirlSaviorCombatEncounter& Encounter,
        AGirlSaviorLootCache& Cache);
    bool CanStart() const { return Round.CanStart(); }
    bool TryStart();
    void BlockForThreat();
    void Project(bool bSolved, bool bAnimate);
    void SetClaimed(bool bOpened);
    bool IsRewardReady() const;
    void OnHeroImpact(const UPrimitiveComponent* Surface, const AActor* Shooter, double LaunchSeconds);
    GirlSavior::Gallery::FView GetView() const;
    FVector WorldCenter(int32 Index) const;
    virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
    virtual void NotifyActorEndOverlap(AActor* OtherActor) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    void Present();
    bool CheckAreaAndThreat(bool bCheckThreat = true);
    void PlayTap(FVector LocalPoint, float Pitch);
    void StopVoices();
    void PreserveClosingStage();
    void InterruptShow(bool bThreat);
    void PlayStageCue(USoundBase* Cue, float Pitch);
    bool bSignalled = false;
    bool bPlayedFinale = false;
    TWeakObjectPtr<UAudioComponent> StageVoice;
    UPROPERTY() TObjectPtr<USoundBase> Bell;
    UPROPERTY() TObjectPtr<USoundBase> Sigh;
    void FrameStage();
    void ReleaseView();
    void CheckStageFocus();
    FTimerHandle FocusCheck;
    double NextRetryThreatCheck = 0.;
    TWeakObjectPtr<AGirlSaviorPlayerCameraManager> StageCamera;
    TWeakObjectPtr<AGirlSaviorCombatEncounter> BoundEncounter;
    TWeakObjectPtr<AGirlSaviorExpeditionRoute> BoundRoute;
    TWeakObjectPtr<AGirlSaviorLootCache> Reward;
    TWeakObjectPtr<UAudioComponent> TapVoice;
    TWeakObjectPtr<UAudioComponent> ChimeVoice;
    UPROPERTY() TObjectPtr<USoundBase> Tap;
    UPROPERTY() TObjectPtr<USoundBase> Chime;
    UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Surfaces;
    GirlSavior::Gallery::FRound Round;
    GirlSavior::Gallery::FArt Art;
    GirlSavior::Gallery::FDisplay Display;
    GirlSavior::Gallery::FGalleryCurtain Curtain;
    GirlSavior::Gallery::FGalleryFinale Finale;
    TOptional<GirlSavior::Gallery::FView> ClosingStage;
    double ClosingStageSampleSeconds = 0.;
    bool bClaimed = false;
    bool bWasOpen = false;
};
