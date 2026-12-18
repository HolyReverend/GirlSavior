#include "Expeditions/Rooms/GirlSaviorExpeditionRoomModule.h"

#include "Camera/GirlSaviorCameraChannels.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Expeditions/Rooms/GirlSaviorAbyssWallGeometry.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"
#include "Expeditions/Rooms/GirlSaviorSlimeLayout.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::AbyssWall
{
    static bool CollectKitPieces(AGirlSaviorExpeditionRoomModule& Room, double HalfSpan,
        const ESideKind (&Kinds)[4], TArray<UStaticMeshComponent*>& OutPieces)
    {
        TInlineComponentArray<UStaticMeshComponent*> Components(&Room);
        const auto MatchPair = [&](const FString& Stem, FVector Centre, FVector Extent)
        {
            for (const TCHAR* Suffix : {TEXT("Visual"), TEXT("Collision")})
            {
                const FName Name(Stem + Suffix);
                auto* Found = Components.FindByPredicate([Name](const auto* Mesh) { return Mesh->GetFName() == Name; });
                if (!Found || !(*Found)->GetStaticMesh() || (*Found)->GetAttachParent() != Room.GetRootComponent()) { return false; }
                const FBox Bounds = (*Found)->GetStaticMesh()->GetBoundingBox().TransformBy((*Found)->GetRelativeTransform());
                if (!Bounds.GetCenter().Equals(Centre, .1) || !Bounds.GetExtent().Equals(Extent, .1)) { return false; }
                OutPieces.Add(*Found);
            }
            return true;
        };
        const double Edge = HalfSpan - 20;
        const double Run = HalfSpan - 40;
        const FString Sides[] = { TEXT("East"), TEXT("North"), TEXT("West"), TEXT("South") };
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const FVector Normal = FRotator(0, Index * 90., 0).Vector();
            const FVector Along = FVector(Normal.Y, Normal.X, 0).GetAbs();
            const FVector Middle = Normal * Edge + FVector(0, 0, 175);
            const FVector Section = Normal.GetAbs() * 20 + FVector(0, 0, 175);
            const FString& Side = Sides[Index];
            if (Kinds[Index] == ESideKind::Solid)
            {
                if (!MatchPair(Side + TEXT("Wall"), Middle, Section + Along * Run)) { return false; }
            }
            else
            {
                const FVector Offset = Along * ((Run + 170) * .5);
                const FVector Jamb = Section + Along * ((Run - 170) * .5);
                if (!MatchPair(Side + TEXT("JambPositive"), Middle + Offset, Jamb)
                    || !MatchPair(Side + TEXT("JambNegative"), Middle - Offset, Jamb)
                    || !MatchPair(Side + TEXT("Lintel"), Middle + FVector(0, 0, 150),
                        Normal.GetAbs() * 20 + Along * 170 + FVector(0, 0, 25))) { return false; }
            }
        }
        for (int32 X : {-1, 1})
        {
            for (int32 Y : {-1, 1})
            {
                const FString Corner = Sides[Y > 0 ? 1 : 3] + Sides[X > 0 ? 0 : 2] + TEXT("Corner");
                if (!MatchPair(Corner, FVector(X * Edge, Y * Edge, 175), FVector(20, 20, 175))) { return false; }
            }
        }
        return true;
    }

    static void ReleaseParts(TArray<TObjectPtr<UPrimitiveComponent>>& Parts)
    {
        for (int32 Index = Parts.Num() - 1; Index >= 0; --Index)
        {
            if (IsValid(Parts[Index])) { Parts[Index]->DestroyComponent(); }
        }
        Parts.Reset();
    }
}

bool AGirlSaviorExpeditionRoomModule::TryInstallStoneWalls(const UStaticMeshComponent& Floor,
    const FGirlSaviorResolvedExpeditionRoom& Placement, const UGirlSaviorRoomConnectionStandard& Standard,
    const FGirlSaviorResolvedExpeditionLayout& Layout, bool bOpenOppositeEntry)
{
    using namespace GirlSavior::AbyssWall;
    const double HalfSpanCm = FootprintInGridSteps.X * Standard.GridStepCm * 0.5;
    if (!IsValid(WallMaterial) || Floor.GetOwner() != this || !Floor.GetStaticMesh()
        || FootprintInGridSteps.X != FootprintInGridSteps.Y
        || Standard.ClearWidthCm != 340 || Standard.ClearHeightCm != 300)
    {
        return false;
    }
    const FBox FloorBox = Floor.GetStaticMesh()->GetBoundingBox().TransformBy(Floor.GetRelativeTransform());
    if (!FloorBox.Max.Equals(FVector(HalfSpanCm, HalfSpanCm, 0), .1)
        || !FloorBox.Min.Equals(FVector(-HalfSpanCm, -HalfSpanCm, FloorBox.Min.Z), .1))
    {
        return false;
    }

    ESideKind Kinds[4] = {};
    int32 ActiveCount = 0;
    for (const auto& Opening : Openings)
    {
        FGirlSaviorRoomOpeningGeometry Geometry;
        if (!GirlSavior::RoomConnection::TryResolveOpeningGeometry(FootprintInGridSteps, FIntPoint::ZeroValue,
            0, Opening, Standard, Geometry)) { return false; }
        auto& Kind = Kinds[static_cast<uint8>(Opening.Side)];
        if (Kind != ESideKind::Solid) { return false; }
        const FGirlSaviorRoomOpeningRef End{Placement.SlotId, Opening.OpeningId};
        const auto* Link = Layout.Connections.FindByPredicate([&End](const auto& Connection)
        {
            return Connection.First == End || Connection.Second == End;
        });
        if (!Link)
        {
            if (!Layout.WallCaps.Contains(End)) { return false; }
            Kind = ESideKind::Capped;
            continue;
        }
        if (!Placement.ActiveOpeningIds.Contains(Opening.OpeningId) || Layout.WallCaps.Contains(End)) { return false; }
        Kind = Link->InsertKind == EGirlSaviorRoomInsert::Gate ? ESideKind::Gate : ESideKind::Passage;
        ++ActiveCount;
    }
    if (ActiveCount != Placement.ActiveOpeningIds.Num()) { return false; }

    TArray<UStaticMeshComponent*> Authored;
    if (!CollectKitPieces(*this, HalfSpanCm, Kinds, Authored)) { return false; }

    int32 PocketSide = INDEX_NONE;
    FName PocketCapId;
    if (Placement.RoleId == TEXT("RollingBoulder"))
    {
        FGirlSaviorSlimeLayout Frame;
        if (!GirlSavior::ExpeditionAssembly::TryResolveRollingBoulderLayout(Layout, Placement, HalfSpanCm * 2, Frame))
        {
            return false;
        }
        const FVector OuterNormal = -Frame.SlimeToRoom.GetUnitAxis(EAxis::X);
        const int32 RoomSide = FMath::RoundToInt(OuterNormal.Rotation().Yaw / 90.);
        PocketSide = (RoomSide - Placement.YawQuarterTurns + 8) % 4;
        if (!CanRecessBoulderPocket(Kinds[PocketSide])) { return false; }
        if (Kinds[PocketSide] == ESideKind::Capped)
        {
            const auto* PocketOpening = Openings.FindByPredicate([PocketSide](const auto& Opening)
            {
                return static_cast<int32>(Opening.Side) == PocketSide;
            });
            if (!PocketOpening) { return false; }
            PocketCapId = PocketOpening->OpeningId;
        }
        Kinds[PocketSide] = ESideKind::BoulderPocket;
    }

    int32 ExteriorSide = INDEX_NONE;
    if (bOpenOppositeEntry)
    {
        if (ActiveCount != 1) return false;
        for (int32 Index = 0; Index < 4; ++Index)
        {
            if (Kinds[Index] == ESideKind::Passage || Kinds[Index] == ESideKind::Gate)
            {
                ExteriorSide = (Index + 2) % 4;
                break;
            }
        }
        if (ExteriorSide == INDEX_NONE) return false;
        Kinds[ExteriorSide] = ESideKind::Passage;
    }

    const uint32 RoomSeed = FCrc::StrCrc32(*Placement.SlotId.ToString(), static_cast<uint32>(Layout.Request.Seed));
    FRandomStream Decoration(RoomSeed);
    // Keep at most one impossible bay in a room. All other walls retain a familiar rhythm.
    const int32 UnusualSide = Decoration.RandRange(0, 5);
    const auto Motif = static_cast<EMotif>(Decoration.RandRange(1, 4));
    TArray<TObjectPtr<UPrimitiveComponent>> Pending;
    for (int32 Side = 0; Side < 4; ++Side)
    {
        FMesh Data;
        if (!TryBuildSide(HalfSpanCm, Kinds[Side], Side == UnusualSide ? Motif : EMotif::Plain,
            Decoration.GetUnsignedInt(), Data))
        {
            ReleaseParts(Pending);
            return false;
        }
        const FRotator Rotation(0, 90.0 * (Side + 1), 0);
        auto* Surface = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
        Pending.Add(Surface);
        Surface->SetupAttachment(GetRootComponent());
        Surface->SetRelativeLocationAndRotation(Rotation.RotateVector(FVector(0, -HalfSpanCm, FloorBox.Max.Z)), Rotation);
        Surface->SetCanEverAffectNavigation(false);
        Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Surface->SetGenerateOverlapEvents(false);
        Surface->SetComponentTickEnabled(false);
        Surface->SetMaterial(0, WallMaterial);
        Surface->ComponentTags.Add(TEXT("CameraFade"));
        TArray<FProcMeshTangent> Tangents;
        Tangents.Reserve(Data.Normals.Num());
        for (const FVector& Normal : Data.Normals)
        {
            const FVector Axis = FMath::Abs(Normal.Z) < .99 ? FVector::UpVector : FVector::RightVector;
            Tangents.Emplace(FVector::CrossProduct(Axis, Normal).GetSafeNormal(), false);
        }
        Surface->CreateMeshSection_LinearColor(0, Data.Positions, Data.Indices, Data.Normals,
            Data.UVs, Data.Colors, Tangents, false, false);

        const auto AddProbe = [&](double Left, double Right, double Bottom)
        {
            auto* Probe = NewObject<UBoxComponent>(this, NAME_None, RF_Transient);
            Pending.Add(Probe);
            Probe->SetupAttachment(Surface);
            Probe->SetRelativeLocation(FVector((Left + Right) * .5, 20, (520 + Bottom) * .5));
            Probe->InitBoxExtent(FVector((Right - Left) * .5, 20, (520 - Bottom) * .5));
            Probe->SetCanEverAffectNavigation(false);
            Probe->SetGenerateOverlapEvents(false);
            Probe->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Probe->SetCollisionResponseToAllChannels(ECR_Ignore);
            Probe->SetCollisionResponseToChannel(GirlSaviorCamera::OcclusionChannel, ECR_Overlap);
            Probe->ComponentTags.Add(GirlSaviorCamera::FadeParentTag);
        };
        if (Kinds[Side] == ESideKind::Passage || Kinds[Side] == ESideKind::Gate)
        {
            AddProbe(-HalfSpanCm, -170, 0);
            if (Kinds[Side] == ESideKind::Gate) { AddProbe(-170, 170, 300); }
            else
            {
                // Conservative stair steps cover the curve without filling the centre of the vault.
                AddProbe(-170, -140, 300);
                AddProbe(-140, -85, 392);
                AddProbe(-85, 85, 445);
                AddProbe(85, 140, 392);
                AddProbe(140, 170, 300);
            }
            AddProbe(170, HalfSpanCm - 40, 0);
        }
        else if (Kinds[Side] == ESideKind::BoulderPocket)
        {
            constexpr double HalfWidth = BoulderPocketHalfWidthCm;
            constexpr double Top = BoulderPocketHeightCm;
            constexpr double Back = BoulderPocketBackDepthCm;
            const double End = HalfSpanCm - 40.;
            AddProbe(-HalfSpanCm, -HalfWidth, 0);
            AddProbe(HalfWidth, End, 0);
            AddProbe(-HalfWidth, HalfWidth, Top);

            const auto AddBlock = [&](FVector Min, FVector Max)
            {
                auto* Block = NewObject<UBoxComponent>(this, NAME_None, RF_Transient);
                Pending.Add(Block);
                Block->SetupAttachment(Surface);
                Block->SetRelativeLocation((Min + Max) * .5);
                Block->InitBoxExtent((Max - Min) * .5);
                Block->SetCollisionProfileName(TEXT("BlockAll"));
                Block->SetGenerateOverlapEvents(false);
            };
            // Restore the authored structural envelope except inside the visible pocket.
            const double Start = -HalfSpanCm + 40.;
            AddBlock({Start, 0, 0}, {-HalfWidth, 40, 520});
            AddBlock({HalfWidth, 0, 0}, {End, 40, 520});
            AddBlock({-HalfWidth, 0, Top}, {HalfWidth, 40, 520});
            AddBlock({-HalfWidth, 0, 0}, {HalfWidth, Back, Top});
        }
        else { AddProbe(-HalfSpanCm, HalfSpanCm - 40, 0); }
    }

    if (ExteriorSide != INDEX_NONE)
    {
        // The resident gate owns the centre. Retain the kit's collision on both sides of the exterior socket.
        const FRotator Rotation(0., ExteriorSide * 90., 0.);
        const double Span = HalfSpanCm - 40.;
        for (double Sign : {-1., 1.})
        {
            auto* Jamb = NewObject<UBoxComponent>(this, NAME_None, RF_Transient);
            Pending.Add(Jamb);
            Jamb->SetupAttachment(GetRootComponent());
            Jamb->InitBoxExtent(FVector(20., (Span - 170.) / 2., 175.));
            Jamb->SetRelativeLocationAndRotation(Rotation.RotateVector(
                FVector(HalfSpanCm - 20., Sign * (Span + 170.) / 2., 175.)), Rotation);
            Jamb->SetCollisionProfileName(TEXT("BlockAll"));
            Jamb->SetGenerateOverlapEvents(false);
        }
    }

    for (auto& Part : Pending)
    {
        Part->RegisterComponent();
        if (!Part->IsRegistered())
        {
            ReleaseParts(Pending);
            return false;
        }
    }
    ReleaseParts(StoneWallParts);
    StoneWallParts = MoveTemp(Pending);
    BoulderPocketCapId = PocketCapId;
    for (auto* Mesh : Authored)
    {
        const TCHAR* Names[] = { TEXT("EastWall"), TEXT("NorthWall"), TEXT("WestWall"), TEXT("SouthWall") };
        if ((ExteriorSide != INDEX_NONE && Mesh->GetName().StartsWith(Names[ExteriorSide]))
            || (PocketSide != INDEX_NONE && Mesh->GetName().StartsWith(Names[PocketSide])))
        {
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
        Mesh->SetVisibility(false);
        Mesh->SetCollisionResponseToChannel(GirlSaviorCamera::OcclusionChannel, ECR_Ignore);
    }
    return true;
}
