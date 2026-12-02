#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"

#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"

#include "Components/SceneComponent.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

AGirlSaviorExpeditionRoomModule::AGirlSaviorExpeditionRoomModule()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("RoomFloorCenter")));
    RootComponent->SetMobility(EComponentMobility::Static);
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
