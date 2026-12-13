#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorExpeditionNavigationCue.generated.h"

class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EGirlSaviorNavigationCueKind : uint8
{
    EarlyExit,
    Rescue,
    FinalExit,
    MergeLandmark,
    MarkedCache,
    PersonalRequest,
    WeaponFind
};

// The floor anchor is the actor origin. Local +X faces through the opening.
UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorExpeditionNavigationCue : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorExpeditionNavigationCue();

    UFUNCTION(BlueprintCallable, Category = "Expedition|Navigation")
    void SetCue(EGirlSaviorNavigationCueKind Kind, bool bAvailable, bool bAtDestination = false);

    UFUNCTION(BlueprintCallable, Category = "Expedition|Navigation")
    void SetBranchMotif(bool bRisk);

    UFUNCTION(BlueprintCallable, Category = "Expedition|Navigation")
    void ShowBranchOnly();

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    bool ShowsDestination(EGirlSaviorNavigationCueKind Kind, bool bAtDestination, bool bAvailable) const
    {
        return !IsHidden() && bShowDestination && CueKind == Kind && bCueAtDestination == bAtDestination
            && bCueAvailable == bAvailable;
    }
#endif

protected:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Expedition|Navigation")
    FLinearColor CueBackingTint = FLinearColor(0.023f, 0.025f, 0.031f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Expedition|Navigation")
    FLinearColor CueGlyphTint = FLinearColor(0.46f, 0.41f, 0.32f);

    UFUNCTION(BlueprintNativeEvent, Category = "Expedition|Navigation")
    void UpdateCuePresentation(EGirlSaviorNavigationCueKind Kind, bool bAvailable, bool bAtDestination,
        bool bShowDestinationCue, bool bShowBranchMotif, bool bRiskBranch);
    virtual void UpdateCuePresentation_Implementation(EGirlSaviorNavigationCueKind Kind, bool bAvailable,
        bool bAtDestination, bool bShowDestinationCue, bool bShowBranchMotif, bool bRiskBranch);

private:
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    friend class FGirlSaviorResourceGatheringSavedMapTest;
#endif
    void RefreshCuePresentation();

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> CuePlate;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> BranchPlate;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> GlyphStrokes;

    EGirlSaviorNavigationCueKind CueKind = EGirlSaviorNavigationCueKind::EarlyExit;
    bool bHasPresentation = false;
    bool bShowDestination = false;
    bool bCueAvailable = false;
    bool bCueAtDestination = false;
    bool bHasBranchMotif = false;
    bool bBranchIsRisk = false;
    bool bNativeMaterialsReady = false;
};
