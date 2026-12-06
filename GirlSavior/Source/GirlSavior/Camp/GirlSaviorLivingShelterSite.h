#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorLivingShelterSite.generated.h"

class AStaticMeshActor;
class ATextRenderActor;

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorLivingShelterSite : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorLivingShelterSite();
    bool HasConstructionPresentation() const;
    void ApplyShelterLevel(uint8 Level);
    uint8 GetPresentedShelterLevel() const { return PresentedShelterLevel; }

protected:
    UPROPERTY(EditInstanceOnly, Category="Construction")
    TArray<TObjectPtr<AStaticMeshActor>> BuiltPieces;

    UPROPERTY(EditInstanceOnly, Category="Construction")
    TObjectPtr<ATextRenderActor> SiteSign;

private:
    uint8 PresentedShelterLevel = 0;
};
