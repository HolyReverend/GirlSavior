#include "Expeditions/Puzzles/MagicShootingGallery.h"

namespace GirlSavior::Gallery
{
int32 TierForVariant(FName Variant)
{
    if (Variant == TEXT("Runtime.MagicShootingGallery") || Variant == TEXT("Runtime.Transit.MagicShootingGallery")) { return 1; }
    if (Variant == TEXT("Runtime.MagicShootingGalleryII") || Variant == TEXT("Runtime.Transit.MagicShootingGalleryII")) { return 2; }
    if (Variant == TEXT("Runtime.MagicShootingGalleryIII") || Variant == TEXT("Runtime.Transit.MagicShootingGalleryIII")) { return 3; }
    return 0;
}

double TravelCm(int32 Tier, int32 Index)
{
    return IsCart(Tier, Index) ? (Tier == 3 ? 64. : 36.) : 0.;
}

FVector TargetCenter(int32 Tier, int32 Pair, int32 Index, double Elapsed)
{
    const double Offset = TravelCm(Tier, Index) * FMath::Sin(Elapsed * (Index == 3 ? -2.35 : 1.94));
    if (Tier == 1) { return {200., (Index - 1) * 200., AimHeightCm}; }
    if (Tier == 2)
    {
        if (Index < 2) { return {200., Index == 0 ? -252. : 252., AimHeightCm}; }
        return {Index == 2 ? 252. : 198., (Index == 2 ? -82. : 82.) + Offset, AimHeightCm};
    }
    const int32 Lane = (Pair + (Index == 0 ? 0 : 2)) % 3;
    return {190., (Lane - 1) * 190. + Offset, AimHeightCm};
}

bool FRound::CanStart() const
{
    return Phase != EPhase::Countdown && Phase != EPhase::Live && Phase != EPhase::Solved;
}

bool FRound::IsInPlay() const
{
    return Phase == EPhase::Live || Phase == EPhase::Countdown || Phase == EPhase::Timeout;
}

double FRound::CurtainTravel(double Now) const
{
    if (Phase == EPhase::Live) { return 1.; }
    if (Now < CloseEnd && CloseEnd > PhaseStart)
    {
        return CloseFrom * FMath::Clamp((CloseEnd - Now) / (CloseEnd - PhaseStart), 0., 1.);
    }
    if (Phase != EPhase::Countdown) { return 0.; }
    return FMath::Clamp((Now - DrawStart) / (SignalAt - DrawStart), 0., 1.);
}

bool FRound::Start(double Now)
{
    if (!CanStart()) { return false; }
    // A retry consumes only the remaining travel. The old layout stays behind the moving cloth.
    CloseFrom = CurtainTravel(Now);
    CloseEnd = FMath::Max(Now, CloseEnd);
    DrawStart = CloseEnd;
    SignalAt = DrawStart + DrawSeconds;
    for (double& Time : HitAt) { Time = -1.; }
    LastKnock = -100.;
    bShowPeek = false;
    Phase = EPhase::Countdown;
    PhaseStart = Now;
    return true;
}

void FRound::Interrupt(double Now, bool bThreat)
{
    if (Phase == EPhase::Solved) { return; }
    const double Travel = CurtainTravel(Now);
    *this = FRound(Tier);
    CloseFrom = Travel;
    CloseEnd = Now + Travel * CloseSeconds;
    Phase = bThreat ? EPhase::Threat : EPhase::Left;
    PhaseStart = Now;
}

void FRound::Advance(double Now)
{
    if (Phase == EPhase::Countdown && Now >= SignalAt + SignalSeconds)
    {
        Phase = EPhase::Live;
        PhaseStart = SignalAt + SignalSeconds;
        LiveStart = PhaseStart;
    }
    if (Phase != EPhase::Live) { return; }
    if (Tier == 3 && !bPeekUsed && HitAt[1] < 0. && Now >= PhaseStart + 4.)
    {
        bPeekUsed = bShowPeek = true;
    }
    if (Now >= PhaseStart + Duration(Tier))
    {
        Phase = EPhase::Timeout;
        PhaseStart += Duration(Tier);
        CloseFrom = 1.;
        CloseEnd = PhaseStart + CloseSeconds;
    }
}

static bool IsShutterOpen(double Now, double Start)
{
    return (Now >= Start + 2. && Now < Start + 4.) || (Now >= Start + 5. && Now < Start + 7.);
}

EContact FRound::Contact(int32 Index, double LaunchSeconds, double Now)
{
    Advance(Now);
    if (Phase != EPhase::Live || Index < 0 || Index >= TargetCount(Tier) || HitAt[Index] >= 0.
        || !(LaunchSeconds >= PhaseStart && LaunchSeconds <= Now)) { return EContact::Ignored; }
    if (Tier == 3 && Index == 1 && !IsShutterOpen(Now, LiveStart))
    {
        if (Now - LastKnock < .12) { return EContact::Ignored; }
        LastKnock = Now;
        return EContact::Closed;
    }
    HitAt[Index] = Now;
    for (int32 I = 0; I < TargetCount(Tier); ++I)
    {
        if (HitAt[I] < 0.) { return EContact::Credited; }
    }
    if (Tier == 3 && Pair < 2)
    {
        ++Pair;
        Phase = EPhase::Ready;
        Start(Now);
        CloseFrom = 1.;
        CloseEnd = Now + PairCloseSeconds;
        DrawStart = CloseEnd + PairHoldSeconds;
        SignalAt = DrawStart + PairDrawSeconds;
        return EContact::NextPair;
    }
    Phase = EPhase::Solved;
    PhaseStart = Now;
    CloseFrom = 1.;
    CloseEnd = Now + CloseSeconds;
    return EContact::Solved;
}

FView FRound::View(double Now) const
{
    FView V;
    V.Tier = Tier;
    V.Pair = Pair;
    V.Phase = Phase;
    V.PhaseSeconds = FMath::Max(0., Now - PhaseStart);
    V.Elapsed = Phase == EPhase::Live ? V.PhaseSeconds : Phase == EPhase::Timeout ? Duration(Tier) : 0.;
    V.Seconds = Phase == EPhase::Solved ? 0 : FMath::Max(0, FMath::CeilToInt(Duration(Tier) - V.Elapsed));
    V.CurtainOpen = CurtainTravel(Now);
    if (Phase == EPhase::Countdown || Phase == EPhase::Live) { V.SignalAge = Now - SignalAt; }
    if (Phase == EPhase::Solved || Phase == EPhase::Timeout) { V.FinaleAge = Now - CloseEnd; }
    V.Score = Pair * 2;
    V.KnockAge = Now - LastKnock;
    for (int32 I = 0; I < TargetCount(Tier); ++I)
    {
        V.Hit[I] = HitAt[I] >= 0. || Phase == EPhase::Solved;
        if (V.Hit[I]) { ++V.Score; }
        if (HitAt[I] >= 0.) { V.HitAge[I] = Now - HitAt[I]; }
        const double Motion = V.Hit[I] ? FMath::Max(0., HitAt[I] - LiveStart) : V.Elapsed;
        V.Centers[I] = TargetCenter(Tier, Pair, I, Motion);
    }
    if (Tier == 3 && Phase == EPhase::Live && !V.Hit[1])
    {
        V.bOpen = IsShutterOpen(Now, LiveStart);
        V.bWarning = (Now >= LiveStart + 1.5 && Now < LiveStart + 2.) || (Now >= LiveStart + 4.5 && Now < LiveStart + 5.);
        V.bPeek = bShowPeek && Now >= LiveStart + 4. && Now < LiveStart + 4.5;
    }
    return V;
}
}
