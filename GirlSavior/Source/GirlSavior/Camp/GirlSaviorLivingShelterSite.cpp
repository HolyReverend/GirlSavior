#include "Camp/GirlSaviorLivingShelterSite.h"

#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camera/GirlSaviorCameraSettings.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Camp/CampObjects.h"
#include "Camp/CampShelter.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"

AGirlSaviorLivingShelterSite::AGirlSaviorLivingShelterSite()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Sail(
        TEXT("/Game/Art/Materials/Camp/MI_CampSail.MI_CampSail"));
    SailMaterial = Sail.Object;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ShelterSite")));
}

void AGirlSaviorLivingShelterSite::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    if (ActorHasTag(CampObjects::Version))
    {
        CampShelter::Build(*this, false);
        // One mask for cloth, posts and bedding. Preserve each part's finish seed in primitive channel 0.
        if (SailMaterial)
        {
            Cutaway = UMaterialInstanceDynamic::Create(SailMaterial, this);
            Cutaway->SetScalarParameterValue(TEXT("CampBaseZ"), GetActorLocation().Z);
            for (auto* Part : GetComponentsByTag(UProceduralMeshComponent::StaticClass(), TEXT("CampBuilt")))
                CastChecked<UProceduralMeshComponent>(Part)->SetMaterial(0, Cutaway);
        }
        ShelterFootprint = CampObjects::AddFootprint(*this, {0,0,55}, {95,116,55}, -15);
        ApplyShelterLevel(PresentedShelterLevel);
    }
}

bool AGirlSaviorLivingShelterSite::HasConstructionPresentation() const
{
    if (ActorHasTag(CampObjects::Version))
        return ShelterFootprint.IsValid() && CampObjects::HasParts(*this, TEXT("CampPlot"), 1)
            && CampObjects::HasParts(*this, TEXT("CampBuilt"), 4);
    if (!IsValid(SiteSign) || SiteSign->GetWorld() != GetWorld() || BuiltPieces.IsEmpty())
    {
        return false;
    }
    for (const AStaticMeshActor* Piece : BuiltPieces)
    {
        if (!IsValid(Piece) || Piece->GetAttachParentActor() != this || !Piece->GetStaticMeshComponent()->GetStaticMesh())
        {
            return false;
        }
    }
    return true;
}

void AGirlSaviorLivingShelterSite::ApplyShelterLevel(uint8 Level)
{
    const bool bBuilt = Level == 1 && HasConstructionPresentation();
    PresentedShelterLevel = bBuilt ? 1 : 0;
    if (ShelterFootprint.IsValid())
    {
        SetActorTickEnabled(bBuilt && Cutaway);
        CampObjects::ShowParts(*this, TEXT("CampPlot"), !bBuilt);
        CampObjects::ShowParts(*this, TEXT("CampBuilt"), bBuilt);
        ShelterFootprint->SetCollisionEnabled(bBuilt ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    }
    for (AStaticMeshActor* Piece : BuiltPieces)
    {
        if (IsValid(Piece) && Piece->GetAttachParentActor() == this)
        {
            Piece->SetActorHiddenInGame(!bBuilt);
            Piece->SetActorEnableCollision(false);
        }
    }
    if (IsValid(SiteSign) && SiteSign->GetWorld() == GetWorld())
    {
        SiteSign->GetTextRender()->SetText(bBuilt
            ? NSLOCTEXT("CampConstructionWorld", "ShelterBuilt", "SHELTER I")
            : NSLOCTEXT("CampConstructionWorld", "ShelterPlot", "SHELTER SITE"));
    }
}

// Test the actual view rays in sail space so a walk along the front keeps the roof intact.
void AGirlSaviorLivingShelterSite::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Controller = GetWorld()->GetFirstPlayerController();
    const auto* Camera = Controller ? Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager) : nullptr;
    const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    if (!Camera || !Pawn || !Cutaway || !ShelterFootprint.IsValid()) return;

    const auto& Frame = ShelterFootprint->GetComponentTransform();
    const FVector Hero = Frame.InverseTransformPosition(Pawn->GetActorLocation());
    const FVector Eye = Frame.InverseTransformPosition(Camera->GetCameraLocation());
    // The blocker origin sits 55 cm above the floor. Include the sagging sail and side panels.
    const FBox Canopy(FVector(-98,-123,15), FVector(103,123,192));
    bool bObstructed = false;
    for (double Height : {-55., 0., 55.})
    {
        const FVector Point = Hero + FVector(0, 0, Height);
        if (FMath::LineBoxIntersection(Canopy, Point, Eye, Eye - Point))
        {
            bObstructed = true;
            break;
        }
    }
    const float Step = DeltaSeconds / FMath::Max(.01f, Camera->GetCameraSettings().FadeSeconds);
    const float Next = FMath::FInterpConstantTo(CutawayAmount, bObstructed ? 1.f : 0.f, Step, 1.f);
    if (Next == CutawayAmount) return;
    CutawayAmount = Next;
    Cutaway->SetScalarParameterValue(TEXT("ForegroundFade"), Next);
}
