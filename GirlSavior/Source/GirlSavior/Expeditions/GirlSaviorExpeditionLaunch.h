#pragma once

#include "CoreMinimal.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionTypeProfile.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "Support/GirlSaviorSupportTypes.h"
#include "GirlSaviorExpeditionLaunch.generated.h"

class UGirlSaviorSupportAbilityDefinition;
class UDataTable;
class UWorld;
class UGirlSaviorExpeditionAssemblyCatalog;
struct FGirlSaviorExpeditionLayoutRecord;
struct FGirlSaviorExpeditionCheckpoint;

enum class EGirlSaviorAssemblyReadinessTest : uint8
{
    None,
    Fail,
    RemainPending,
    RemoveGeneratedGate
};

struct FGirlSaviorResolvedPermanentBuild
{
    int64 StartingExperience = 0;
    FGirlSaviorExperienceRules ExperienceRules;
    double MaximumHealthMultiplier = 1.0;
};

// Committed selections cross travel in a snapshot while the URL carries only the run ID.
USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionLaunch
{
    GENERATED_BODY()

    UPROPERTY(Transient)
    FGuid RunId;

    FGirlSaviorResolvedPermanentBuild PermanentBuild;
    FGirlSaviorExpeditionTypeSnapshot TypeSnapshot;

    UPROPERTY(Transient)
    FName MissionId;

    UPROPERTY(Transient)
    FName PersonalRequestId;

    UPROPERTY(Transient)
    FSoftObjectPath MissionDefinition;

    TSharedPtr<const FGirlSaviorExpeditionCheckpoint> ResumeCheckpoint;

    UPROPERTY(Transient)
    FGirlSaviorExpeditionSpec MissionSpec;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorExpeditionAssemblyCatalog> AssemblyCatalog;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UObject>> AssemblyDependencies;

    TSharedPtr<const FGirlSaviorExpeditionLayoutRecord> AssemblyRecord;
    EGirlSaviorAssemblyReadinessTest AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::None;
    bool bRememberGeneratedDeparture = false;

    bool IsGeneratedLayout() const;

    UPROPERTY(Transient)
    bool bReplayForResources = false;

    UPROPERTY(Transient)
    TArray<FName> AbilityIds;

    UPROPERTY(Transient)
    TArray<TObjectPtr<const UGirlSaviorSupportAbilityDefinition>> Abilities;

    UPROPERTY(Transient)
    FGirlSaviorWeaponLoadout WeaponLoadout;

    UPROPERTY(Transient)
    TArray<FGirlSaviorResolvedWeaponSlot> WeaponSlots;

    UPROPERTY(Transient)
    TObjectPtr<const UDataTable> WeaponTable;

    UPROPERTY(Transient)
    TSoftObjectPtr<UWorld> CampMap;

    UPROPERTY(Transient)
    TSoftObjectPtr<UWorld> ExpeditionMap;

    UPROPERTY(Transient)
    FGirlSaviorSupportLoadout SupportLoadout;

    UPROPERTY(Transient)
    TArray<FGirlSaviorResolvedSupportSlot> SupportSlots;

    bool ValidateAbilities(FText& OutError) const;
    bool ValidateWeapons(FText& OutError) const;
    bool ValidateMission(FText& OutError) const;
};
