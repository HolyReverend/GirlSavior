# Procedural expedition interactives

Following the [accepted chest family](PlayableBaseline.md#step-46) and [puzzle visuals](PlayableBaseline.md#step-47), step 48 gives small campfires a readable appearance in expedition rooms. Generate the visual parts in Unreal Engine with [girlsavior-procedural-objects](../../../.agents/skills/girlsavior-procedural-objects/SKILL.md) and follow the [interactive object pipeline](../../Pipelines/InteractiveObjects.md) for gameplay binding. Prefer reusable editor-generated geometry for fixed parts. Record the recipe revision and inputs, use separate components for moving parts and keep cosmetic seeds independent of mission, puzzle and reward data.

| Step | System and increment | Playable check |
| --- | --- | --- |
| <a id="step-48"></a>48 | **Procedural small campfire.** Make the expedition hearth easy to recognize before ignition and readable as it burns and goes out. Generate its base, bowl and ember geometry. Attach the existing flame, local light and protection marker to the authored transforms and drive their states from the small campfire actor. [Small campfire appearance](../../GameDesign/Mechanics/Lighting/CampfireLighting.md#малый-костёр-в-вылазке) · [Protection and ignition rules](../../GameDesign/Mechanics/Expeditions/SafeRooms.md#правила-для-первого-плейтеста) | Ignite from the ordinary route. Verify warning, extinguishing and return to the spent hearth. Check the real protection boundary and visible escape path with and without overlapping Torch light. Reload burning and spent checkpoints and compare the presentation with the saved state. [Campfire playtest](../../OpenItems/GS-026-TorchAndCampfires.md) |

Check repeat generation from the same inputs and the saved binding after reopening. Verify the chosen setup in rendered PIE and cooked Win64 Development before accepting the asset. Keep each object's access, reward and checkpoint rules with its owning mechanic. [Compatibility with gameplay](../../GameDesign/Mechanics/Expeditions/Interiors/Gameplay.md#интерьер-и-игровые-механики)

## Room shell control

For a reproducible placement check, assemble a straight room from the [accepted kit](AbyssRoomArt.md) using the existing template dimensions and two opposing opening transforms. Check floor continuity, navigation, gate clearance and camera fade at permitted rotations under the base Torch. Compare its footprint, bindings and usable joins before and after Continue on a generated Liora route. [Room pipeline](../../Pipelines/GeneratedRoomAssets.md) · [Runtime launch](RuntimeExpeditionGeneration.md#step-42)
