#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorMusicalPlate.generated.h"

class AGirlSaviorCharacter;
class AGirlSaviorMusicalPlatesDisplay;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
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
    Wrong,
    Solved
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
    void SetPlateVisual(EGirlSaviorMusicalPlateVisual Visual, bool bInstant = false);
    virtual void Tick(float DeltaSeconds) override;
    double GetPlateLiftCm() const;
    float GetGoldStrength() const { return FMath::Max(0.f, LiftAlpha - SolvedStrength); }
    float GetSolvedStrength() const { return SolvedStrength; }
    float GetErrorStrength() const { return ErrorStrength; }

protected:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;

private:
    friend class AGirlSaviorMusicalPlatesDisplay;

    static void AddSymbol(UInstancedStaticMeshComponent& Strokes, EGirlSaviorMusicalPlateSymbol Glyph,
        const FVector& CenterCm, double RadiusCm, double StrokeWidthCm);
    void BuildPlateInlays();
    void RefreshPlateVisual();

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> SignalTrim;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> SignalLight;

    float TransitionElapsedSeconds = 0.f;
    float InitialLiftAlpha = 0.f;
    float InitialSolvedStrength = 0.f;
    float SolvedStrength = 0.f;
    float InitialErrorStrength = 0.f;
    float InitialDimming = 0.f;
    float Dimming = 0.f;
    float LiftAlpha = 0.f;
    float ErrorStrength = 0.f;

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

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> GlyphInlay;

    EGirlSaviorMusicalPlateVisual PlateVisual = EGirlSaviorMusicalPlateVisual::Idle;
};
