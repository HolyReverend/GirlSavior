# Gallery art and response

[Plan](ImplementationPlan.md) · [I](../../../Arts/Visions/Abyss/Puzzles/MagicShootingGallery-01-v1.png) · [II](../../../Arts/Visions/Abyss/Puzzles/MagicShootingGallery-02-v1.png) · [III](../../../Arts/Visions/Abyss/Puzzles/MagicShootingGallery-03-v1.png) · [Deep Masonry](../../../Arts/Visions/Abyss/Walls/01-DeepMasonry-v1.png) · [Torch](../../../Arts/Visions/Abyss/FirstEncounter/AbyssHallFirstEncounter-Chibi-TorchOnly-v1.png)

## Recipe

Build GalleryArt in Expeditions/Puzzles/Presentation. Use the existing FMesh pipeline and editable MI finishes, procedural colour, roughness and grime masks. Derive independent ornament and wear streams from run seed, room and part. Cut real edge chips and vary dull patina, scratches, pits, inset masonry and scrollwork. Protect the concentric red and ivory rings, X marks, digits and joints. Use smooth analytical normals on revolved pieces, cubic Hermite profiles for curved brass and curls, hard splits on chips. Aim for 0.8–3k triangles per prop and review above 5k. Generate once, separate pivots, reuse sections and MIDs, no decorative collision, navigation, scene captures or new shadow lights.

I frames three brass-bound discs on hinged feet beneath segmented arches. II adds stepped pedestals, wheeled carts on parallel tracks and a scalloped awning. III adds a sunburst header, crossed wooden shutter and one mischievous face. Keep the clock and score mounted into the proscenium. Locate the chest to the side of the floor ring. Preserve dark margins and the fixed camera.

## Mounting details

In GalleryArtGeometry.cpp use the MI_MusicalPlatesSurface instance of M_AbyssPuzzleSurface. The finish uses local centimetre UVs, per-part primitive data and vertex alpha to vary the tooling and protect the signs. The final II track centres use local X 198 and 252 cm. Extend the rear wall by 38 cm for the folded rim. Run the geometry checks after changing either anchor.

GalleryDisplay mounts clock, score and notices on the housing with world-space widget components. Redraw on content changes. Give the shutter label its own opaque widget surface. UE 5.9 masks the background to zero alpha on a masked widget even when the requested background colour is opaque. Check the lettering against the brass strip when the mask leans out.

## Velvet and finales

[Closed](../../../Arts/Visions/Abyss/Puzzles/MagicShootingGallery-Closed-v1.png) · [Open](../../../Arts/Visions/Abyss/Puzzles/MagicShootingGallery-Open-v1.png) · [Fireworks](../../../Arts/Visions/Abyss/Puzzles/MagicShootingGallery-Fireworks-v1.png) · [Smoke](../../../Arts/Visions/Abyss/Puzzles/MagicShootingGallery-Smoke-v1.png)

Use GalleryCurtain under Presentation for a pair of overlapping pleated velvet panels. Match the top scallops, wine shadows, ruby crests, gold diamond hem and tied corner folds. Animate a fixed grid, with smooth normals, continuous local UVs and eased Hermite profiles. Lead with the upper seam, delay the hem and let it settle onto the deck. Check side clearance against the outer II discs and the III mask. GalleryDisplay rolls the clock number and keeps the count outside. Leave the round and X examples and missed-lane crosses on fixed trim, with three external pair lamps on III.

Use GalleryFinale for two staggered gold and vermilion fans with arcing spark trails and star points, or two asymmetric soot curls with a cool feathered edge and a sagging second puff. Place both behind the shoulders, never over the dial. Reuse mounted sections and drive any animated shader via retained MIDs under editable MI assets in /Game/Art/Materials/Expeditions/Puzzles. Author and independently read back new material graphs by commandlet. No global lighting changes or per-particle actors. Ease the local gallery view out enough for headroom and return it through the existing camera manager. Preserve the mark, reward and hero margins.

At the clock play a short metallic bell and mechanical click only after the cloth parts. Keep the current impact taps and reward chime. Accompany the failed close with a soft local sigh. Suppress stale voices on retry, interruption and silent projection.

## Feedback

| Event | On the stage |
| --- | --- |
| Ready and start | Show count and seconds, round disc and closed shutter samples, inlaid floor ring and tier at approach. Draw the curtains and give the visible start signal. |
| Live | Show remaining whole seconds, score and pair progress. Lift a warning half a second before each opening. Reveal the round face only for the valid interval. |
| Contact | Fold a credited disc on its axle with a brief tap and persistent check. Knock and show closure on the shutter without score. First missed opening gets a sideways look around the edge. Repeated misses keep the cross and short knock. |
| Timeout and interruption | Hold crosses by remaining lanes and show expiry or retry at the stand. Indicate departure or pursuit there. Show smoke on timeout only. Clear stale effects on retry. |
| Solve | Lock the full tally, ease a coordinated warm crest across the stage, close the curtain, launch the two spark fans, light a path to the appearing chest and chime once. Keep the result visible after claim. |

Use bounded, interruptible game-time easing. Check without colour and audio. Keep reactions local and below combat priority. Reuse short spatial puzzle sounds and suppress repeated pellet chatter. No solution banner or new screen widget.

## Required skills

Use `girlsavior-procedural-objects`, `ue-procedural-generation` and `ue-materials-rendering` for construction, `girlsavior-art-direction-and-readability` and `girlsavior-visual-review` for camera checks, `girlsavior-game-feel-and-juice`, `rng-vfx`, `gamedev-audio-designer` and `ue-audio-system` for event responses. Use `ue-material-graph-effects` for velvet and translucent effects and `ue-gameplay-cameras` for the local framing.
