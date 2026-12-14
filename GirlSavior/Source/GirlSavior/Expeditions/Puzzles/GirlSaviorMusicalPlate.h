#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorMusicalPlate.generated.h"

class AGirlSaviorCharacter;
class AGirlSaviorMusicalPlatesDisplay;
class UInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EGirlSaviorMusicalPlateSymbol : uint8
{
    Circle,
    Triangle,
    Square,
    Star
};

UENUM(BlueprintType)
enum class EGirlSaviorMusicalPlateVisual : uint8
{
    Idle,
    Showing,
    Correct,
    Wrong
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorMusicalPlate : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorMusicalPlate();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Musical Plates")
    EGirlSaviorMusicalPlateSymbol Symbol = EGirlSaviorMusicalPlateSymbol::Circle;

    bool ContainsHeroAtFloor(const AGirlSaviorCharacter& Hero) const;
    bool HasOverlappingFootprint(const AGirlSaviorMusicalPlate& Other) const;
    static bool DoFootprintsOverlap(const FVector& FirstCenter, const FVector& SecondCenter);
    void ConfigurePlateArt(int32 Tier, FGuid RunId);
    void SetPlateVisual(EGirlSaviorMusicalPlateVisual Visual);

protected:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;

private:
    friend class AGirlSaviorMusicalPlatesDisplay;

    static void AddSymbol(UInstancedStaticMeshComponent& Strokes, EGirlSaviorMusicalPlateSymbol Glyph,
        const FVector& CenterCm, double RadiusCm, double StrokeWidthCm);
    static void AddCross(UInstancedStaticMeshComponent& Strokes, const FVector& CenterCm,
        double HalfSpanCm, double StrokeWidthCm);

    void RefreshPlateVisual();

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> PlateBed;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> MovingSlab;

    TOptional<uint32> InstalledPlateSeed;
    int32 PresentationTier = 1;
    FGuid PresentationRunId;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Base;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Rim;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Face;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> GlyphStrokes;

    EGirlSaviorMusicalPlateVisual PlateVisual = EGirlSaviorMusicalPlateVisual::Idle;
};
