# 8A · Expedition Torch

The Torch lights the world around the expedition pawn. Combat admission, enemy detection, the wave scheduler and safe-area state continue to use their existing inputs. [Torch design](../../GameDesign/Mechanics/Expeditions/Torch.md) · [CP4 fixture](../CombatPrototype/CombatFeedback.md#cp4-authored-setup)

## Required skills

Use `ue-lighting-and-lumen` for the light and shadows, `ue-actor-component-architecture` for attachment and teardown, `ue-data-assets-tables` for the authored profiles, `ue-blueprint-fundamentals` for saved pawn defaults, and `ue-testing-debugging` and `ue-pie-python` for lifecycle and camera checks.

## Ownership and defaults

- The encounter owns the bound pawn's lamp and restores the holder's body shadow on unbind. The feedback presenter owns audio, warnings, cosmetics and the hero's dark body material. The authored expeditions and standalone combat fixtures share a combat pawn. [Current code and assets](../Architecture.md#entry-points-and-assets)
- `UGirlSaviorTorchSettings` defines the common intensity, color, offset and source size and the two attenuation radii. It validates finite positive intensity and radii, finite vector and color values, a finite nonnegative source radius and `ExtendedRadiusCm > BaseRadiusCm`.
- `BP_CombatCharacter` assigns `/Game/Data/DataAssets/Combat/DA_ExpeditionTorchSettings`. Authored routes use `Base` by default. Launch an Editor Development session with `-GirlSaviorExtendedTorch` to select `Extended` at combat bind. The log records the effective preset, attenuation radius and tuning source on each fresh binding.

| Parameter | Authored comparison value |
| --- | --- |
| Base attenuation radius | 950 cm from the CP4 fixture |
| Extended attenuation radius | 1,250 cm, proposed for the A/B test |
| Both profiles | 3,600 lm, linear color `(1, 0.72, 0.43)`, source radius 22 cm, local offset `(0, 0, 110)` cm, movable point light with shadows |

## Binding and migration

- [x] Read back the saved presenter defaults and instance overrides before editing. The saved CP4 settings supply the fallback for a missing or invalid asset. See the migration record below.
- [x] Bind one pawn-owned `UPointLightComponent` to the root through `AttachExpeditionTorch` after combat-pawn setup and before `OnHeroChanged`. Route replacement, partial initialization failure and teardown through `UnbindHero`. Keep the same light through the defeat pose.
- [x] Remove the former Torch settings and dynamic light from the feedback presenter. Keep its dark-body material, warning and audio lifecycle. Read back the migrated presenter and shared pawn Blueprints after saving.
- [x] Add `GirlSavior.Expeditions.Torch` coverage for one point light without a presenter, malformed and missing settings, idempotence, pawn replacement, defeat and failed placed-enemy validation. Check the Camp and Demo entry points and read back the saved profile and pawn Blueprint in the catalog test.
- [x] Compare the two presets at the same camera position and exposure in the saved Quiet room. Verify walking, aiming, dashing, the defeat pose and Retry in rendered PIE. Check the light edge by opening and closing the Quiet–Mixed door from the same observation point. [Integrated comparison checklist](Acceptance.md#rendered-pie-and-manual-checks)

## 8A execution record · 2026-12-01

The worktree started at `f327a41` with local Step 8 planning documents, roadmap and GS-026 edits, and an untracked archive. The Editor uses UE 5.9.0, CL 60738873.

The readback found one uniform presenter Blueprint default across all five saved maps with a presenter. The effective value was 3,600 lm, 950 cm, linear color `(1, 0.78, 0.50)`, and offset `(0, 0, 110)` cm. CP4 code set the source radius to 22 cm. `CombatPrototype` used the shared combat pawn without a presenter. Camp and Demo used the regular pawn. The two authored presets use the first comparison tint `(1, 0.72, 0.43)`. The fallback preserves the saved CP4 tint. [Baseline readback](../../../GirlSavior/Saved/TorchAndCampfires/8A/Baseline/SavedTorchBaseline.json) · [Saved profiles and Blueprint readback](../../../GirlSavior/Saved/TorchAndCampfires/8A/Assets/SavedTorchMigrationReadback.json)

| Check | Observed result |
| --- | --- |
| Editor build and Automation | The test written before the transfer expected one light on the bound hero and found zero. The final Editor build succeeded. The full Base run passed 83 tests, including the saved Liora catalog and all three focused Torch cases, with zero failures or unfinished tests. The seven warning-bearing cases and their 26 warnings match the prior baseline. The three focused Extended cases passed without warnings. [Initial failure](../../../GirlSavior/Saved/TorchAndCampfires/8A/Baseline/Red/index.json) · [Build](../../../GirlSavior/Saved/TorchAndCampfires/8A/Assets/BuildFinal.log) · [Base Automation](../../../GirlSavior/Saved/TorchAndCampfires/8A/FinalAutomationBase/index.json) · [Extended Automation](../../../GirlSavior/Saved/TorchAndCampfires/8A/FinalAutomationExtended/index.json) |
| Rendered PIE | Four isolated runs passed at 1,280 × 720 and 1,920 × 1,080. The hero walked, changed aim, fired one shot cue and completed a 300 cm dash. The same light followed the hero through the fall. The focused Retry button reloaded the map with one new light and the old component was released. Each recorded camera position, rotation and 45° field of view matched across the door captures. [Base 720p](../../../GirlSavior/Saved/TorchAndCampfires/8A/PIE/Base1280/Results.json) · [Extended 720p](../../../GirlSavior/Saved/TorchAndCampfires/8A/PIE/Extended1280/Results.json) · [Base 1080p](../../../GirlSavior/Saved/TorchAndCampfires/8A/PIE/Base1920/Results.json) · [Extended 1080p](../../../GirlSavior/Saved/TorchAndCampfires/8A/PIE/Extended1920/Results.json) |
| Light edge and door | The scripted comparison held the hero 700 cm from the door in the saved `CombatPrototypeRoute` room and hid the enemies for those frames. Extended reveals more of the far wall and floor seams. Closing the door keeps the area beyond it dark in both captures. [Base open](../../../GirlSavior/Saved/TorchAndCampfires/8A/PIE/Base1920/DoorOpen.png) · [Extended open](../../../GirlSavior/Saved/TorchAndCampfires/8A/PIE/Extended1920/DoorOpen.png) · [Base closed](../../../GirlSavior/Saved/TorchAndCampfires/8A/PIE/Base1920/DoorClosed.png) · [Extended closed](../../../GirlSavior/Saved/TorchAndCampfires/8A/PIE/Extended1920/DoorClosed.png) |
| Combat cues and managed travel | The previous five-pellet barrier volley and moving hero hurt, recovery and lethal fall checks passed at both resolutions. The scripted Table launch completed the saved Liora route and returned to Camp with a verified rescue report. The live pawn had zero point lights before launch, one 950 cm Torch in Liora's expedition and zero on return. The expedition component was released. [Cues 720p](../../../GirlSavior/Saved/TorchAndCampfires/8A/Regressions/Feedback1280/Results.json) · [Cues 1080p](../../../GirlSavior/Saved/TorchAndCampfires/8A/Regressions/Feedback1920/Results.json) · [Torch travel](../../../GirlSavior/Saved/TorchAndCampfires/8A/Regressions/LioraTravel/TorchTravel.json) · [Liora run](../../../GirlSavior/Saved/TorchAndCampfires/8A/Regressions/LioraTravel/Run.log) |

Use the [integrated playtest](Acceptance.md) to choose the starting radii and check warnings at the light edge on Liora's route. The Win64 cook and the manual refuge acceptance belong to 8D.
