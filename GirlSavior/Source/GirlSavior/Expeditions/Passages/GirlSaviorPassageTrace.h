#pragma once

#include "CoreMinimal.h"
#include "Expeditions/Passages/GirlSaviorPassageSession.h"

struct FGirlSaviorPassageTrace
{
    FGuid TransitionId;
    double PrefetchTime = 0.;
    uint64 PrefetchFrame = 0;
    double PrefetchStation = 0.;
    bool bInbound = false;
    bool bRunning = false;
    double Station = 0.;
    TSet<FName> Recorded;

    void Prefetch()
    {
        PrefetchTime = FPlatformTime::Seconds();
        PrefetchFrame = GFrameCounter;
        PrefetchStation = Station;
    }

    void Begin(const GirlSavior::Passage::FTicket& Ticket, bool bReturning, bool bTerminal = false)
    {
        TransitionId = Ticket.TransitionId;
        bInbound = bReturning;
        bRunning = TransitionId.IsValid();
        Recorded.Reset();
        if (!bRunning) return;
        UE_LOG(LogTemp, Display, TEXT("Passage61 id=%s leg=%s mission=%s visit=%d run=%s generation=%lld type=%s"),
            *TransitionId.ToString(), bInbound ? TEXT("in") : TEXT("out"), *Ticket.Visit.Door.MissionId.ToString(),
            Ticket.Visit.Number, *Ticket.Visit.RunId.ToString(), Ticket.Generation,
            bInbound ? (bTerminal ? TEXT("final") : TEXT("deposit")) : Ticket.Visit.Number > 1 ? TEXT("resume") : TEXT("new"));
        if (!bInbound && PrefetchTime > 0.) Mark(TEXT("prefetch"), PrefetchTime, PrefetchFrame);
        PrefetchTime = 0.;
        Mark(bInbound ? TEXT("return") : TEXT("cross"));
    }

    void Mark(const TCHAR* Label, double Seconds = 0., uint64 Frame = MAX_uint64)
    {
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
        if (!bRunning) return;
        const FName Event(Label);
        if (Recorded.Contains(Event)) return;
        Recorded.Add(Event);
        UE_LOG(LogTemp, Display, TEXT("Passage61 id=%s leg=%s event=%s seconds=%.6f frame=%llu station=%.2f"),
            *TransitionId.ToString(), bInbound ? TEXT("in") : TEXT("out"), Label,
            Seconds > 0. ? Seconds : FPlatformTime::Seconds(), Frame != MAX_uint64 ? Frame : uint64(GFrameCounter),
            Frame != MAX_uint64 ? PrefetchStation : Station);
#endif
    }
};
