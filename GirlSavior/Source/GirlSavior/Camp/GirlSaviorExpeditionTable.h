#pragma once

#include "Camp/GirlSaviorCampInteractable.h"
#include "GirlSaviorExpeditionTable.generated.h"

class UGirlSaviorCampDefinition;
class AGirlSaviorLivingShelterSite;
class AStaticMeshActor;
class ATextRenderActor;
struct FGirlSaviorCampBuildingLevels;

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorExpeditionTable : public AGirlSaviorCampInteractable
{
    GENERATED_BODY()

public:
    const UGirlSaviorCampDefinition* GetCatalog() const { return Catalog; }
    bool HasConstructionPresentation() const;
    void ApplyConstructionLevels(const FGirlSaviorCampBuildingLevels& Levels);
    uint8 GetPresentedTableLevel() const { return PresentedTableLevel; }
    const AGirlSaviorLivingShelterSite* GetLivingShelterSite() const { return LivingShelterSite; }
    virtual bool IsInteractionEnabled() const override;
    virtual void Interact(AGirlSaviorCampPlayerController& Controller) const override;

protected:
    virtual void PostInitializeComponents() override;

    virtual FText GetInteractionName() const override;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Camp")
    TObjectPtr<UGirlSaviorCampDefinition> Catalog;

    UPROPERTY(EditInstanceOnly, Category="Construction")
    TArray<TObjectPtr<AStaticMeshActor>> SurveyDetails;

    UPROPERTY(EditInstanceOnly, Category="Construction")
    TObjectPtr<ATextRenderActor> ConstructionSign;

    UPROPERTY(EditInstanceOnly, Category="Construction")
    TObjectPtr<AGirlSaviorLivingShelterSite> LivingShelterSite;

private:
    bool HasTablePresentation() const;
    uint8 PresentedTableLevel = 1;
};
