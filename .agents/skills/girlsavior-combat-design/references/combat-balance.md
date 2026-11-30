# Combat balance

Choose the player decisions the numbers should preserve. For each candidate, compare trade-offs by range, enemy role, number and spacing of targets, time exposed, room or objective, and which other slots are available. A clear winner in its intended niche is useful. A winner across nearly every relevant situation deserves review for dominance. A balance table should show where each option earns its slot.

## Compare actual combat windows

| Question | What to record |
| --- | --- |
| How hard is the first action? | Damage after blocks, barriers and resistances, range and falloff, number of contacts per target, targets reached, and health breakpoints |
| How good is it over time? | Total resolved damage over full attack cycles including recovery, cooldown or reload where used, and time without a legal target |
| Does it change the fight? | Time to first kill and to clear, damage taken, time each side can act, and whether the player still needs to aim, move or switch |
| Is the synergy healthy? | Each option alone, both together, realistic uptime, allowed trigger chain, caps, and the price of taking the pairing |

Use damage per second as an estimate for equal windows. Keep a theoretical maximum and a representative estimate that accounts for accuracy, falloff and downtime. With burst attacks, step through discrete shots and their times for time-to-kill. For sustained control, measure the longest continuous lock and the actual free actions between locks. A single average can hide a lethal breakpoint or a permanent lock.

## Use GirlSavior's progression baselines

- For the permanent build cap, use the current [Hero Progression calculation](../../../../Docs/GameDesign/Mechanics/Progression/HeroProgression.md#как-проверить-предел-2). Compare the starter baseline to the fully ranked permanent build with support and expedition cards disabled. Include all pellets on one target and total damage on a representative group. Use the documented damage, effective survivability and movement multipliers. Then run support and temporary cards as separate in-run comparisons, including an attainable strong pairing.
- The [open progression check](../../../../Docs/OpenItems/GS-016-HeroProgressionPlaytest.md) records a mismatch between the current shotgun tuning and the permanent build target. Use the current value and the stated target as separate inputs. Record any proposed resolution for the controlling design or playtest card before treating the mismatch as settled.
- Change one key parameter or interaction per comparison. Use the same starting state, room, weapon rank, targets and loadout when that variable is not under test. Compare opening burst and sustained output, and report spread across representative attempts when accuracy or routing matters.
