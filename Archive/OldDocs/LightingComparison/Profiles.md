# Renderer comparison profiles

Historical record of the Step 25 comparison. Procedures and settings below describe the experiment. Historical output paths identify the original local files. [Accepted baseline](../../../Docs/Technical/LightingBaseline.md) · [Retained material](../../LightingComparison/README.md)

Use the same executable, map, settings, source state and camera in four launches. `Saved` records the baseline. Use Direct as the experimental control and switch one rendering mechanism at a time.

| Profile | Lumen diffuse | Final Gather | Reflections | Fill |
| --- | --- | --- | --- | --- |
| `Saved` | Existing project and preset | Existing project and preset | Existing project and preset | Off |
| `Direct` | Off | Inactive | Common SSR | Off |
| `LumenLite` | On, software tracing | Irradiance Volume, equivalent to UE 5.9 GI Medium | Common SSR | Off |
| `LocalFill` | Off | Inactive | Common SSR | On |

## Implementation

- `GirlSavior/Tests/InvokeLightingComparison.ps1` accepts `-Executable`, `-Profile`, `-Scenario`, `-Label`, `-Preset` and `-Torch`. Keep each launch under `GirlSavior/Saved/LightingComparison/<Label>`. Write the executable SHA-256, revision and complete launch arguments to `Launch.json`. Use a unique `-GirlSaviorWeaponTestProfile`, `-UserDir`, `-abslog` and evidence folder, and record the real exit status. Reject an existing label.
- For controlled launches, keep the same GI and reflection scalability inputs, set `r.Lumen.DiffuseIndirect.Allow` to 0/1, `r.Lumen.FinalGatherMethod=0`, `r.Lumen.HardwareRayTracing=0`, `r.Lumen.Reflections.Allow=0`, use SSR and disable ray-traced shadows. Confirm the effective modes via the running log and GPU passes. The project rendering settings remain the source of the Saved control. Fix internal scale at 100%, disable dynamic resolution, VSync and frame caps. Use `-GirlSaviorExtendedTorch` only for the Extended sample.
- Keep 1440p Maximum and 1080p Low as separate groups. The controlled Low candidates use Medium shadows because UE's stock Low disables both spatial shadows and Light Functions. Keep that exception in the manifest and run Saved Low separately to expose any difference in visibility. For paired candidate captures use the same camera and post-process settings with adaptation disabled (`r.EyeAdaptationQuality=0`). Repeat with `-LiveExposure` and while changing quality to find jumps. The Saved reference retains authored exposure. Record any differences before pairing results.
- Expose the local candidate only in Development through `-GirlSaviorLightingLocalFill`. A normal launch follows the existing profile. Selection and application to normal play follow 25D and require matched evidence.

## Required skills

- `ue-lighting-and-lumen` for platform rendering methods, scalability and exposure.
- `ue5-performance-packaging` for executable identity, startup settings and profile isolation.

