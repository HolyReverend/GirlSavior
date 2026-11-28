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
struct FGirlSaviorExpeditionSpec;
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

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> EarlyExtraction;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> FinalExtraction;

    bool BindRoute(AGirlSaviorCombatEncounter& InEncounter, const FGirlSaviorExpeditionSpec& Spec,
        const FGirlSaviorWeaponRow& RewardRow, FText& OutError);
    AGirlSaviorCombatRoom* GetEntryRoom() const { return EntryRoom.Get(); }
    bool IsRequiredEnemy(const AGirlSaviorEnemyCharacter& Enemy) const;
    void NotifyRequiredEnemyKilled(const AGirlSaviorEnemyCharacter& Enemy);

    FGirlSaviorExpeditionInteractionView GetInteractionView(const AGirlSaviorCharacter& Hero) const;
    bool TryInteract(AGirlSaviorCharacter& Hero, FText& OutError);

    bool TakeReadyExtractionRequest(const AGirlSaviorCharacter& Hero, EGirlSaviorExpeditionInteractionKind& OutKind);
    FName GetPendingWeaponId() const { return PendingWeaponId; }
    void CompleteExtraction(EGirlSaviorExpeditionInteractionKind Kind);
    void RecordExtractionFailure();
    void RecordDefeat();
    const FGirlSaviorExpeditionOutcome& GetOutcome() const { return Outcome; }

private:
    struct FProgressionGate
    {
        TWeakObjectPtr<AGirlSaviorCombatRoom> CombatRoom;
        TWeakObjectPtr<AGirlSaviorCombatDoor> Door;
        int32 RemainingEnemies = 0;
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
    const AGirlSaviorExpeditionInteractionPoint* FindNearestAvailablePoint(const AGirlSaviorCharacter& Hero) const;

    TWeakObjectPtr<AGirlSaviorCombatEncounter> Encounter;
    TWeakObjectPtr<AGirlSaviorCombatRoom> EntryRoom;
    TArray<FProgressionGate> ProgressionGates;
    TMap<TWeakObjectPtr<const AGirlSaviorEnemyCharacter>, int32> GateIndexByRequiredEnemy;
    FName RewardWeaponId;
    FText RewardWeaponName;
    FName PendingWeaponId;
    TOptional<FExtractionRequest> ExtractionRequest;
    FText InteractionStatus;
    FGirlSaviorExpeditionOutcome Outcome;
    bool bOutcomeFinalized = false;
};
