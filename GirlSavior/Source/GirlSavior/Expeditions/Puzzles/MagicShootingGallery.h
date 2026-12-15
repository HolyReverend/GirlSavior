#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::Gallery
{
enum class EPhase : uint8 { Ready, Countdown, Live, Timeout, Left, Threat, Solved };
inline const FRotator BoardRotation(0, 45, 0);
inline const FVector Mark(-240, 0, 0);
inline const FVector Chest(-240, 220, 0);
inline constexpr double DiscRadiusCm = 48.;
inline constexpr double AimHeightCm = 96.;
int32 TierForVariant(FName Variant);
inline int32 TargetCount(int32 Tier) { return Tier == 1 ? 3 : Tier == 2 ? 4 : 2; }
inline int32 Total(int32 Tier) { return Tier == 3 ? 6 : TargetCount(Tier); }
inline int32 Duration(int32 Tier) { return Tier == 1 ? 12 : Tier == 2 ? 18 : 8; }
inline bool IsCart(int32 Tier, int32 Index) { return Tier == 2 ? Index >= 2 : Tier == 3 && Index == 0; }
FVector TargetCenter(int32 Tier, int32 Pair, int32 Index, double Elapsed);
double TravelCm(int32 Tier, int32 Index);

inline constexpr double DrawSeconds = 1.;
inline constexpr double SignalSeconds = .14;
inline constexpr double CloseSeconds = .62;
inline constexpr double PairCloseSeconds = .34;
inline constexpr double PairHoldSeconds = .06;
inline constexpr double PairDrawSeconds = .44;
inline constexpr double FinaleSeconds = 2.;

struct FView
{
    int32 Tier = 1;
    int32 Pair = 0;
    EPhase Phase = EPhase::Ready;
    int32 Score = 0;
    int32 Seconds = 0;
    double PhaseSeconds = 0.;
    double Elapsed = 0.;
    double CurtainOpen = 0.;
    double SignalAge = -1.;
    double FinaleAge = -1.;
    bool bOpen = false;
    bool bWarning = false;
    bool bPeek = false;
    bool bClaimed = false;
    double KnockAge = 100.;
    FVector Centers[4]{};
    bool Hit[4]{};
    double HitAge[4]{100.,100.,100.,100.};
};

enum class EContact : uint8 { Ignored, Closed, Credited, NextPair, Solved };
struct FRound
{
    explicit FRound(int32 InTier = 1) : Tier(InTier) {}
    int32 Tier;
    int32 Pair = 0;
    EPhase Phase = EPhase::Ready;
    double PhaseStart = 0.;
    double LiveStart = 0.;
    double CloseFrom = 0.;
    double CloseEnd = 0.;
    double DrawStart = 0.;
    double SignalAt = 0.;
    double HitAt[4]{-1.,-1.,-1.,-1.};
    double LastKnock = -100.;
    bool bPeekUsed = false;
    bool bShowPeek = false;

    bool CanStart() const;
    bool IsInPlay() const;
    bool Start(double Now);
    double CurtainTravel(double Now) const;
    void Interrupt(double Now, bool bThreat);
    void Advance(double Now);
    EContact Contact(int32 Index, double LaunchSeconds, double Now);
    FView View(double Now) const;
};
}
