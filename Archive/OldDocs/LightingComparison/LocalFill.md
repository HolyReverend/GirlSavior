# Local material fill

Historical record of the Step 25 comparison. Procedures and settings below describe the experiment. Historical output paths identify the original local files. [Accepted baseline](../../../Docs/Technical/LightingBaseline.md) · [Retained material](../../LightingComparison/README.md)

Keep the existing dynamic source as the key light. Use a second, co-located shadow-casting point light with a shared Light Function material for the fill trial. This material modulates the additional light through Unreal's shadow pipeline and lets the same receivers work across room themes. A distance-only emissive contribution on floor and wall materials would reveal surfaces through solid barriers. Compared with bounced lighting, this candidate can soften edges and may still leave full occlusion dark. Judge depth behind the crate in the comparison.

## Unreal authoring and native integration

- Author `/Game/Art/Materials/Expeditions/LightingComparison/M_LocalLightFill` in the Light Function domain using `GirlSavior/Tests/AuthorLocalLightFill25.py`. Use the same neutral mask for each emitter. The editable initial mask is a scalar 1 with the fill intensity set to 20% of the key and maximum attenuation governed by the key's current radius. Use a 45 cm minimum source radius for the trial to widen the penumbra. Hold tint, direct source and exposure constant between profiles.
- Own Development-only behavior in `Source/GirlSavior/Lighting/GirlSaviorLocalLightFill.h` and `.cpp`. `Create(UPointLightComponent& KeyLight)` returns a transient, co-located child component using the same tint, units and shadowing. `Synchronize(const UPointLightComponent& KeyLight, UPointLightComponent* FillLight)` updates visibility, intensity and attenuation in one place. Require a valid Light Function material and log a missing asset. Include the asset in cooked comparison builds through the existing packaging path.
- In `GirlSaviorCombatEncounter.cpp`, create after the Torch is registered and destroy before removing the key. Route all radius writes through `SetExpeditionTorchRadius`, including Clear Light, run upgrade cleanup and `GirlSaviorCombatCheckpoint.cpp`. Checkpoint restore can apply the committed cards after the Torch exists.
- In `GirlSaviorExpeditionCampfire.cpp`, create after authored values are available in `BeginPlay`. Mirror the key at ignition, warning fade, checkpoint presentation and stop. Owner destruction releases the child. `AGirlSaviorSafeArea` remains solely responsible for protection. A campfire may illuminate beyond its protected floor area.
- The saved Camp has a Campfire upgrade station and a daylight blockout. Add a Development-only preview at the `Camp.Campfire.Upgrades` actor, 35 cm above its root. Start the fixed 1100 cm, 1800 lm source at zero on first Camp visit. At 300 cm from the local pawn, raise it smoothly over 1.2 game seconds. Keep later arrivals illuminated within the same game instance. The active renderer applies the same candidate rules as the other lights. Use the existing geometry and arrival path. The preview exercises the light transition with the placeholder hearth. The crystal sequence and permanent Camp progression are owned by later environment work.

## Focus checks

- Start with a hidden movable key of 1200 lm and radius 650 cm. Fill synchronizes to hidden, radius 650 cm and 240 lm. A visible key at 300 lm produces a visible fill at 60 lm with the same radius. A disabled shadow source is ineligible for fill.
- For the Torch, verify 950 cm base, 1250 cm Extended and the existing Clear Light multiplier. Confirm dash and hold, return cleanup and no extra source when the profile is absent.
- Check the closed door, open arch, rear crate contact and overlap at native resolution. Reject leaks or loss of the ward or combat cue.

## Required skills

- `ue-materials-rendering` and `ue-lighting-and-lumen` for the projected material and VSM.
- `ue-actor-component-architecture` for attachment, lifecycle and ownership.
- `unreal-engine-skills-for-codex:unreal-mcp` for editor readback and material authoring.

