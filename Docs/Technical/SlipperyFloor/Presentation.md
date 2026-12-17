# Procedural surface and feedback

[Plan](ImplementationPlan.md) · [Three concepts and sound cues](../../GameDesign/Mechanics/Expeditions/Traps/SlipperyFloor.md#визуал-и-звук) · [Coordinates](Movement.md)

The procedural specialist owns UGirlSaviorSlipVisuals, procedural sections, material graph, instance and local animation. Build once from tier, seed and trial flag. Use the existing Abyss stone palette, large polished dark slabs with narrow warm torch reflections, cut diagonal trim, transverse bites and rough bypass paving. Keep the boundary exact and the trial distinct. Separate seeded streams for chipped bevels, pits, carved motifs, stains, abrasion and shader grain. UV0 follows stone distance, vertex masks select finish. Keep collision on slab and pillar only. Target under 20k triangles and 24 sections per room, pool short streaks and avoid per-frame mesh rebuilds.

Give the polished stone a thin wet film under torchlight, keeping the groove and dry rim legible. Drive pooled low spray, short water rings and streaks from grounded hero and eligible Pursuer contact and actual floor-relative motion. Use those same motion signals for bracing during braking or turns. Stop emission and fade the remaining effects on stop, exit or lost support. Compare both hero and Pursuer response in motion and under two light positions. Pulse ordered trial marks gently on crossing, retry and finish. Restore silently. Primary owns quiet spatial drips, first rustle, soft sustained glide, stopping creak and first dry step. Limit repeated voices, prioritize attack warnings and stop on teardown. No text, camera flashes or required color cues.

## Required skills

Use `girlsavior-procedural-objects` for mesh and finish, `girlsavior-visual-review` for captures and `ue-audio-system` for spatial sound.
