#pragma once

namespace GirlSavior::MusicalPlates
{
inline constexpr float TransitionSeconds = .25f;
inline constexpr float ErrorRedSeconds = .5f;
inline constexpr float ErrorWaitSeconds = 1.5f;
inline constexpr float RecoverySeconds = ErrorRedSeconds + ErrorWaitSeconds;
}
