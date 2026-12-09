# Step 25 lighting comparison archive

Lumen Lite was selected on 9 December 2026. The active renderer settings and verification status are documented in the [lighting baseline](../../Docs/Technical/LightingBaseline.md). This directory holds the RTX 5080 comparison and its experimental implementation.

## RTX 5080 captures

Each comparison shows Direct, Lumen Lite and Local Fill from left to right.

- [Opaque door closed](Evidence/Screenshots/01-Closed-door.png)
- [Opaque door open](Evidence/Screenshots/02-Open-door.png)
- [Dash across the threshold](Evidence/Screenshots/03-Dash-threshold.png)
- [Shooter warning](Evidence/Screenshots/04-Shooter-warning.png)
- [Shooter projectile](Evidence/Screenshots/05-Shooter-shot.png)

| Profile | Door dash | Hearth attack |
| --- | --- | --- |
| Direct | [Video](Evidence/Video/Dash-Direct.mp4) | [Video](Evidence/Video/Overlap-Direct.mp4) |
| Lumen Lite | [Video](Evidence/Video/Dash-LumenLite.mp4) | [Video](Evidence/Video/Overlap-LumenLite.mp4) |
| Local Fill | [Video](Evidence/Video/Dash-LocalFill.mp4) | [Video](Evidence/Video/Overlap-LocalFill.mp4) |

The paired A2 traces capture [the 308 ms screenshot stall](Evidence/Runs/DoorTraceWithCapture/Run.log) and [the successful sidestep without the capture](Evidence/Runs/DoorTraceNoCapture/Run.log). Retained run logs, timing summaries and executable fingerprints live under [Evidence/Runs](Evidence/Runs/). [Historical execution record](../OldDocs/LightingComparison/Verification.md) · [Final Lumen Lite startup and door checks](Evidence/Runs/LumenLiteBaseline/)

## Experimental source

[Legacy](Legacy/) contains the Development-only source, material and launch and export tools. [Integration.patch](Legacy/Integration.patch) records the source modifications against `b3d5250`. The archived scripts and recorded commands use their original Unreal project paths. Generated launch profiles, shortcuts, cook and stage outputs, and executables were temporary review artifacts.
