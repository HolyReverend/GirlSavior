#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"

#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"

#include "Components/SceneComponent.h"
#include "Materials/MaterialInstanceConstant.h"
#include "UObject/ConstructorHelpers.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

AGirlSaviorExpeditionRoomModule::AGirlSaviorExpeditionRoomModule()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("RoomFloorCenter")));
    RootComponent->SetMobility(EComponentMobility::Static);
    static ConstructorHelpers::FObjectFinder<UMaterialInstanceConstant> Stone(
        TEXT("/Game/Art/Materials/Expeditions/MI_AbyssWall.MI_AbyssWall"));
    WallMaterial = Stone.Object;
    static ConstructorHelpers::FObjectFinder<UMaterialInstanceConstant> Panel(
        TEXT("/Game/Art/Materials/Expeditions/MI_AbyssClosedPanel.MI_AbyssClosedPanel"));
    ClosedPanelMaterial = Panel.Object;
    static ConstructorHelpers::FObjectFinder<UMaterialInstanceConstant> Gate(
        TEXT("/Game/Art/Materials/Expeditions/MI_AbyssDoor.MI_AbyssDoor"));
    GateMaterial = Gate.Object;
}

AGirlSaviorRoomConnectionLayout::AGirlSaviorRoomConnectionLayout()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("LayoutFloorOrigin")));
    RootComponent->SetMobility(EComponentMobility::Static);
}

TArray<FString> AGirlSaviorRoomConnectionLayout::GetLayoutValidationErrors() const
{
    TArray<FString> Errors;
    ValidateRoomConnectionLayout(*this, Errors);
    return Errors;
}

#if WITH_EDITOR
EDataValidationResult AGirlSaviorRoomConnectionLayout::IsDataValid(FDataValidationContext& Context) const
{
    const EDataValidationResult BaseResult = Super::IsDataValid(Context);
    const TArray<FString> Errors = GetLayoutValidationErrors();
    for (const FString& Error : Errors)
    {
        Context.AddError(FText::FromString(Error));
    }
    return Errors.IsEmpty() && BaseResult != EDataValidationResult::Invalid
        ? EDataValidationResult::Valid : EDataValidationResult::Invalid;
}
#endif
