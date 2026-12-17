#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GirlSaviorPassageProofSubsystem.generated.h"

namespace GirlSavior::PassageProof { struct FWalk; }

UCLASS()
class GIRLSAVIOR_API UGirlSaviorPassageProofSubsystem final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void OnWorldEndPlay(UWorld& World) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual TStatId GetStatId() const override;

private:
    TSharedPtr<GirlSavior::PassageProof::FWalk> Walk;
};
