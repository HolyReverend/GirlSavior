#pragma once

#include "CoreMinimal.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorExpeditionRoute.generated.h"

class AGirlSaviorCharacter;
class AGirlSaviorCombatDoor;
class AGirlSaviorCombatEncounter;
class AGirlSaviorCombatRoom;
class AGirlSaviorEnemyCharacter;
class AGirlSaviorLootCache;
class UGirlSaviorExpeditionLootComponent;
struct FGirlSaviorExpeditionSpec;
struct FGirlSaviorRunLootInit;
struct FGirlSaviorWeaponRow;

enum class EGirlSaviorExpeditionWeaponOutcome : uint8
{
    None,
    Extracted,
    Lost
};

struct FGirlSaviorExpeditionOutcome
{
    TOptional<EGirlSaviorExpeditionInteractionKind> ExtractionKind;
    bool bObjectiveCompleted = false;
    EGirlSaviorExpeditionWeaponOutcome WeaponStatus = EGirlSaviorExpeditionWeaponOutcome::None;
    FText WeaponName;
    int64 CreditedResourceUnits = 0;
};

struct FGirlSaviorExpeditionInteractionView
{
    FText Objective;
    FText Prompt;
    FText Status;
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorExpeditionRoute : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorExpeditionRoute();

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    FName MissionId;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> WeaponPickup;

    // Портал спасения. Его объём задаёт зону зарядки.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> RescuePortal;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> EarlyExtraction;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> FinalExtraction;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TArray<TObjectPtr<AGirlSaviorLootCache>> LootCaches;

    bool BindRoute(AGirlSaviorCombatEncounter& InEncounter, const FGirlSaviorExpeditionSpec& Spec,
        const FGirlSaviorWeaponRow* RewardRow, bool bInResourceReplay, FText& OutError);
    bool BindRoute(AGirlSaviorCombatEncounter& InEncounter, const FGirlSaviorExpeditionSpec& Spec,
        const FGirlSaviorWeaponRow& RewardRow, bool bInResourceReplay, FText& OutError)
    {
        return BindRoute(InEncounter, Spec, &RewardRow, bInResourceReplay, OutError);
    }
    void PopulateLootSources(FGirlSaviorRunLootInit& Init) const;
    void BindLoot(UGirlSaviorExpeditionLootComponent& InLoot);
    void RefreshLootPresentation();
    AGirlSaviorCombatRoom* GetEntryRoom() const { return EntryRoom.Get(); }
    bool IsRequiredEnemy(const AGirlSaviorEnemyCharacter& Enemy) const;
    void NotifyRequiredEnemyKilled(const AGirlSaviorEnemyCharacter& Enemy);

    FGirlSaviorExpeditionInteractionView GetInteractionView(const AGirlSaviorCharacter& Hero) const;
    bool CanOpenLootBag(const AGirlSaviorCharacter& Hero) const;
    bool TryInteract(AGirlSaviorCharacter& Hero, FText& OutError);

    bool TakeReadyExtractionRequest(const AGirlSaviorCharacter& Hero, EGirlSaviorExpeditionInteractionKind& OutKind);
    FName GetPendingWeaponId() const;
    bool IsResourceReplay() const { return bResourceReplay; }
    void CancelExtractionRequest() { ExtractionRequest.Reset(); }
    bool IsObjectiveComplete() const;
    bool IsHeroInRescueZone(const AGirlSaviorCharacter& Hero) const;
    bool AdvanceRescue(const AGirlSaviorCharacter& Hero, float DeltaSeconds);
    void CompleteRescue();
    void ReportRescueSaveFailure(const FText& Error) { InteractionStatus = Error; }
    FName GetRescueHeroineId() const { return RescueHeroineId; }
    float GetRescueChargeFraction() const { return RescueChargeSeconds / RescueTargetSeconds; }
    int32 GetRequiredEnemyCount() const { return RequiredEnemyCount; }
    int32 GetDefeatedRequiredEnemyCount() const;
    void CompleteExtraction(EGirlSaviorExpeditionInteractionKind Kind, int64 CreditedResourceUnits);
    void RecordExtractionFailure();
    void RecordDefeat(int64 CreditedResourceUnits = 0);
    const FGirlSaviorExpeditionOutcome& GetOutcome() const { return Outcome; }

private:
    struct FProgressionGate
    {
        TWeakObjectPtr<AGirlSaviorCombatRoom> CombatRoom;
        TWeakObjectPtr<AGirlSaviorCombatDoor> Door;
        int32 RemainingEnemies = 0;
        bool bRequiresRescue = false;
    };

    struct FExtractionRequest
    {
        TWeakObjectPtr<const AGirlSaviorCharacter> Hero;
        TWeakObjectPtr<const AGirlSaviorExpeditionInteractionPoint> Point;
        FGuid RunId;
        uint64 InputFrame = 0;
    };

    bool CanHeroInteract(const AGirlSaviorCharacter& Hero) const;
    bool AreProgressionGatesOpen() const;
    bool IsPointAvailable(const AGirlSaviorExpeditionInteractionPoint& Point) const;
    bool ValidateLootPoints(const FGirlSaviorExpeditionSpec& Spec, TConstArrayView<AGirlSaviorCombatRoom*> Rooms,
        const FBox& SafeBox, TArray<FBox> InteractionBoxes, FText& OutError) const;
    AGirlSaviorExpeditionInteractionPoint* FindNearestAvailablePoint(const AGirlSaviorCharacter& Hero) const;

    TWeakObjectPtr<AGirlSaviorCombatEncounter> Encounter;
    TWeakObjectPtr<UGirlSaviorExpeditionLootComponent> Loot;
    TWeakObjectPtr<AGirlSaviorCombatRoom> EntryRoom;
    TArray<FProgressionGate> ProgressionGates;
    TMap<TWeakObjectPtr<const AGirlSaviorEnemyCharacter>, int32> GateIndexByRequiredEnemy;
    FName RewardWeaponId;
    FText RewardWeaponName;
    FName LegacyPendingWeaponId;
    TOptional<FExtractionRequest> ExtractionRequest;
    FText InteractionStatus;
    FGirlSaviorExpeditionOutcome Outcome;
    bool bResourceReplay = false;
    bool bCombatClear = false;
    FName RescueHeroineId;
    float RescueChargeSeconds = 0.f;
    float RescueTargetSeconds = 30.f;
    float NextRescueSaveAttemptAt = 0.f;
    uint64 RescueFullFrame = 0;
    bool bRescueStarted = false;
    bool bRescued = false;
    int32 RequiredEnemyCount = 0;
    bool bOutcomeFinalized = false;
};
