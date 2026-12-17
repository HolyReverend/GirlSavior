#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GirlSaviorLiveWalkProbe.generated.h"

namespace GirlSavior::LivePassageWalk { struct FWalk; }

UCLASS()
class GIRLSAVIOR_API UGirlSaviorLiveWalkProbe final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual TStatId GetStatId() const override;

private:
    TSharedPtr<GirlSavior::LivePassageWalk::FWalk> Walk;
};
