# Procedural stone surface

[Plan](ImplementationPlan.md) · [Masonry](Masonry.md) · [Torch](../../GameDesign/Mechanics/Lighting/Lighting.md#стены-препятствия-и-высота)

Author /Game/Art/Materials/Expeditions/M_AbyssWall and MI_AbyssWall via GirlSavior/Tests/AuthorAbyssWall.py and AbyssWall.ush in UE 5.9 Editor Python. Use the floor authoring pattern, a rendered Material run and independent Verify process. Save the graph source inside the asset. Retain existing instance overrides when rebuilding. Expose charcoal-plum tint, value variation, roughness, dirt, pits, scuffing and chipped edges on the instance. Use restrained specular, zero metal and no emission. Wear is sparse, broad enough to read and derivative-filtered at distance. Darken near the foot. Keep black joints distinct under warm light without competing with warnings.

UV0 carries face cm. Linear vertex RGBA encodes per-block variation seed, bevel highlight, relief class brightness and local height fraction. Read custom primitive slot 0 as camera fade only. Lower the masked cut edge as the fade increases. Limit dithering to that edge, retain a low opaque boundary and preserve shadow casting independently of the visible fade. Update existing graph nodes in place because startup class references can root the graph in a commandlet. Confirm lit faces, contact and restoration at the same camera pose. Reopen the parent, verify pins, instance and saved room references, and inspect compiler logs for fallback. No runtime Python or generated texture files.

## Closed panel

The current rectangular gate needs a separate masked surface so fading the foreground does not remove its Torch shadow. Author `M_AbyssClosedPanel` in the same folder and bind the module's hard reference at connection creation. The existing 300 cm leaf uses world height relative to its centre. Keep the low strip visible, with constant opaque coverage on the shadow pass. The generated gate visual probes only CameraOcclusion when closed and stops querying when open. Compare the blocked pose with a temporary hidden-panel control and verify restoration. Step 45 owns the final gate art and motion.

## Required skills

Use `ue-master-material-authoring` for shared controls, `ue-materials-rendering` for masks and lighting, `girlsavior-visual-review` for the comparison.
