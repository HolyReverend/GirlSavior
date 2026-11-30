# GirlSavior two-branch rescue route

This is a paper example for the project skill. Door links are two-way here. `RescueComplete` represents the successful rescue action in the arena. The graph checker models its result as the item required to open the forward door.

```mermaid
flowchart LR
    Entry["Entry {start}"] --> FirstFight["Introduce a pursuer"]
    FirstFight --> EarlyExit["Early extraction room {hub}"]
    EarlyExit --> Fork["Choose risk and reward"]
    Fork --> Quiet["Quiet detour"]
    Fork --> Risky["Mixed fight with an extra cache"]
    Quiet --> Approach["Quiet approach"]
    Risky --> Approach
    Approach --> Rescue["Rescue arena"]
    Rescue --> RescueComplete["Complete the rescue {item:RescueComplete}"]
    Rescue -->|req:RescueComplete| FinalPassage["Quiet passage"]
    FinalPassage --> FinalExit["Final extraction {goal}"]
```

With the forward gate closed, the return paths from the arena are Rescue → Approach → Quiet or Risky → Fork → EarlyExit. On completion, Rescue → FinalPassage → FinalExit becomes available. For a failing example, make Approach → Rescue one-way and run the checks again. The bundled graph checker can still reach FinalExit, and the project return check must fail.

## Risky branch beat chart

| Beat | Intensity | New concepts | Duration | Choice |
| --- | ---: | --- | --- | --- |
| Entry | 1 | 0 | 15s | No |
| First fight | 3 | Pursuer | 35s | No |
| Early extraction room | 1 | Early extraction | 20s | Extract or continue |
| Fork | 2 | 0 | 10s | Quiet or risky |
| Risky branch | 3 | 0 | 45s | Take the cache or proceed |
| Quiet approach | 1 | 0 | 20s | No |
| Rescue arena | 5 | Rescue | 55s | Charge the portal or retreat |
| Final passage and exit | 1 | 0 | 20s | Extract |

For the quiet branch, substitute a 30-second detour at intensity 2 for the risky-branch row. The durations and intensities are example inputs.

Run from the skill directory. Validate the second beat chart by applying the substitution to a temporary copy.

```powershell
python -I -X utf8 scripts/graph_check.py assets/girlsavior-two-branch-route.md
python -I -X utf8 scripts/beat_lint.py assets/girlsavior-two-branch-route.md
```

See [the GirlSavior extraction checks](../references/girlsavior-expeditions.md#extraction-checks) for the separate checks in each door state.
