#pragma once

#include "Components/BoxComponent.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"

namespace CampObjects
{
inline const FName Version(TEXT("CampObjectsV1"));

inline UBoxComponent* AddFootprint(AActor& Owner, FVector Centre, FVector HalfSize, float Yaw)
{
    auto* Box = NewObject<UBoxComponent>(&Owner, NAME_None, RF_Transient);
    Box->SetupAttachment(Owner.GetRootComponent());
    Box->SetRelativeLocationAndRotation(Centre, FRotator(0, Yaw, 0));
    Box->InitBoxExtent(HalfSize);
    Box->SetCanEverAffectNavigation(false);
    Box->SetGenerateOverlapEvents(false);
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Ignore);
    Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Box->CanCharacterStepUpOn = ECB_No;
    Box->RegisterComponent();
    return Box;
}

inline bool HasParts(const AActor& Owner, FName Group, int32 Count)
{
    const auto Parts = Owner.GetComponentsByTag(UProceduralMeshComponent::StaticClass(), Group);
    if (Parts.Num() != Count) return false;
    for (auto* Component : Parts)
    {
        auto* Part = CastChecked<UProceduralMeshComponent>(Component);
        if (!Part->IsRegistered() || !Part->GetNumSections() || !Part->GetMaterial(0)
            || Part->GetAttachParent() != Owner.GetRootComponent()) return false;
    }
    return true;
}

inline void ShowParts(AActor& Owner, FName Group, bool bShow)
{
    for (auto* Component : Owner.GetComponentsByTag(UProceduralMeshComponent::StaticClass(), Group))
    {
        auto* Part = CastChecked<UProceduralMeshComponent>(Component);
        Part->SetVisibility(bShow);
        Part->SetHiddenInGame(!bShow);
    }
}
}
