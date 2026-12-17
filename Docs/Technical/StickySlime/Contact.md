# Contact and trial

[Plan](ImplementationPlan.md) · [Movement rules](../../GameDesign/Mechanics/Expeditions/Traps/StickySlime.md#механика)

## Shared patch

Under GirlSavior/Source/GirlSavior/Expeditions/Traps, keep one FGirlSaviorSlimeGeometry in AGirlSaviorStickySlime. Define the origin on stone, +X along the entry to exit chord, +Y toward the props. Generate a closed, ordered local XY boundary in cm once. Use that exact loop for triangles and a point-in-polygon test at the foot centre. Reject other elevations. Keep the centre line clear. The 17 December size revision doubles both local axes of the entire contour, including the tongue, for four times the wet area before obstacles. I is a roughly 600 × 1160 cm oval with an entry tongue. II bends round a solid column corner. III stretches diagonally across the straight chord. Keep room for a capsule on either end. Use the loop bounds for the broad phase and add 50 cm for the query-only contact volume. Keep the hero, props and footprint pitch at their original scale. Place the trial pads at X=±495 cm and reserve a dry reward point at (580,−145) on I or (580,−355) on II. Give solid stone its own matching simple blocker and navigation. Leave the wet floor walkable.

## Speed

Sample current ground at walking velocity calculation and cap selection. Multiply the hero's existing expedition cap including bonuses, or a living Pursuer's current supported walking cap, by 0.65 exactly once. Clamp incoming excess walking speed. Keep input acceleration and recovery on the existing path. Do not write a remembered dry speed back on exit. Exclude falling, flying, custom dash, attack displacement and other roles. Re-evaluate on landing and the first step after a full or interrupted dash. Do not change damage, fire, charges, items or support actions. Use world-local references with teardown and no actor searches per movement substep.

## Optional crossing

On trial variants, entering the distinct dry start from the approach arms the lane. Track successive grounded hero positions including dash segments. Sweep the middle on slime, then the dry finish, in forward order. Ignore reverse and premature crossings with a short correction. Retreat through start, leave the lane for the dry bypass or leave the room to cancel. A fresh approach can retry immediately. Prevent teleport credit. A finish latches exactly once, reveals the closed cache and leaves the surface active. Only normal manual interaction claims it. [Persistence](Routes.md)

## Required skills

Use `ue-character-movement` for speed and dash handoff, `ue-physics-collision` for support and obstacle clearance and `ue-actor-component-architecture` for lifetime.
