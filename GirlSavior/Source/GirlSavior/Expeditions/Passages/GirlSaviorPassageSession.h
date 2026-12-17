#pragma once

#include "CoreMinimal.h"
#include "Expeditions/Passages/GirlSaviorEntranceRoster.h"

namespace GirlSavior::Passage
{
enum class EPhase : uint8 { Camp, Outbound, IsolatedEntry, Active, IsolatedReturn, Inbound };

struct FTicket
{
    TWeakObjectPtr<UWorld> World;
    FGuid TransitionId;
    FGuid CampaignId;
    int64 Generation = 0;
    FGirlSaviorVisitKey Visit;
    bool operator==(const FTicket&) const = default;
};

struct FSession
{
    EPhase Phase() const { return CurrentPhase; }
    const FTicket& Ticket() const { return Current; }

    bool Begin(UWorld& World, const FGirlSaviorDoorProjection& Door, FName ExpectedDoor, bool bRescueControl = false)
    {
        const bool bResume = Door.Availability == EGirlSaviorVisitAvailability::Suspended;
        if (CurrentPhase != EPhase::Camp || (!bResume && Door.Availability != EGirlSaviorVisitAvailability::Available)
            || !Door.CampaignId.IsValid() || Door.Generation < 0 || Door.bPendingTransfer
            || (bResume ? (!Door.RunId.IsValid() || Door.VisitNumber < 1 || Door.VisitNumber == MAX_int32)
                : (Door.RunId.IsValid() || Door.VisitNumber != 0))
            || ExpectedDoor.IsNone() || ExpectedDoor != Door.Door.DoorId || Door.Door.MissionId != ExpectedDoor
            || !IsPlayableDoor(Door.Door) || (bRescueControl && Door.Door.Mode != EMode::HeroineRescue))
        {
            return false;
        }
        Current = {&World, FGuid::NewGuid(), Door.CampaignId, Door.Generation,
            {Door.Door, bResume ? Door.RunId : FGuid::NewGuid(), Door.VisitNumber + 1}};
        CurrentPhase = EPhase::Outbound;
        return true;
    }

    bool Accepts(const FTicket& Callback, const UWorld& World, FGuid CampaignId, int64 Generation) const
    {
        return (CurrentPhase == EPhase::Outbound || CurrentPhase == EPhase::IsolatedEntry)
            && Current.World.Get() == &World && Current == Callback
            && Current.CampaignId == CampaignId && Current.Generation == Generation;
    }

    bool RestoreActive(const FTicket& Saved)
    {
        if (CurrentPhase != EPhase::Camp || !Saved.World.IsValid() || !Saved.TransitionId.IsValid()
            || !Saved.CampaignId.IsValid() || !Saved.Visit.RunId.IsValid() || Saved.Visit.Number < 1) return false;
        Current = Saved;
        CurrentPhase = EPhase::Active;
        return true;
    }

    bool Advance(EPhase Next)
    {
        const bool bAllowed = (Next == EPhase::Outbound && CurrentPhase == EPhase::IsolatedEntry)
            || (Next == EPhase::IsolatedEntry && CurrentPhase == EPhase::Outbound)
            || (Next == EPhase::Active && CurrentPhase == EPhase::IsolatedEntry)
            || (Next == EPhase::IsolatedReturn && CurrentPhase == EPhase::Active)
            || (Next == EPhase::Inbound && (CurrentPhase == EPhase::IsolatedReturn
                || CurrentPhase == EPhase::Outbound || CurrentPhase == EPhase::IsolatedEntry));
        if (bAllowed) { CurrentPhase = Next; }
        return bAllowed;
    }

    void Invalidate(const UWorld& World)
    {
        if (Current.World.GetEvenIfUnreachable() == &World)
        {
            Current = {};
            CurrentPhase = EPhase::Camp;
        }
    }

private:
    FTicket Current;
    EPhase CurrentPhase = EPhase::Camp;
};

inline bool CrossesOpening(FVector2D Previous, FVector2D Current, double RadiusCm)
{
    if (Previous.X > 0. || Current.X <= 0.) return false;
    const double LateralAtPlane = FMath::Lerp(Previous.Y, Current.Y, -Previous.X / (Current.X - Previous.X));
    return FMath::Abs(LateralAtPlane) + RadiusCm <= 170.1;
}

inline bool CanSeal(double DistanceCm, double RadiusCm, double HalfDepthCm)
{
    return FMath::Abs(DistanceCm) > RadiusCm + HalfDepthCm + 2.;
}

inline FTransform AttachSecondGallery(const FTransform& First, bool bTurn)
{
    return FTransform(FRotator(0., bTurn ? 90. : 0., 0.), FVector(2400., 0., 0.)) * First;
}
}
