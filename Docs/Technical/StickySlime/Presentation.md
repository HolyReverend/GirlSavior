# Procedural surface and feedback

[Plan](ImplementationPlan.md) · [Contact](Contact.md) · [Deep Masonry](../../../Arts/Visions/Abyss/Walls/01-DeepMasonry-v1.png) · [Torch](../../../Arts/Visions/Abyss/FirstEncounter/AbyssHallFirstEncounter-Chibi-TorchOnly-v1.png) · [Spill](../../../Arts/Visions/Abyss/Traps/StickySlime-01-v1.png) · [Column](../../../Arts/Visions/Abyss/Traps/StickySlime-02-v1.png) · [Pursuit](../../../Arts/Visions/Abyss/Traps/StickySlime-03-v1.png)

The procedural specialist owns UGirlSaviorSlimeVisuals, its geometry helpers and Tests/AuthorSlimeMaterial.py. Generate M_StickySlime and editable MI_StickySlime under /Game/Art/Materials/Expeditions/Puzzles. Bind each section through the instance, with reusable MIDs only where needed. Keep normal stone beyond the rim. Use a dark olive body, honey highlights, a thick scalloped lip, sparse bubbles, softened ripples and a testing tongue. Use the same polygon for the complete outer lip and movement. Keep the material inside it. Let Torch highlights travel without global bloom.

Build recognizable tipped cleaning cart, pail, broom, dry prints and chipped banded masonry where appropriate. Vary relief, geometric bands, material pattern, grime, abrasions and pits from stable independent cosmetic streams. Use local coordinates and wear masks. Protect the walkable seams and markers. Budget initially below 25k fixed triangles and 24 fixed sections per room. Group by finish, disable cosmetic collision, avoid rebuilding geometry per tick and bound contact effects to nearby pawns.

| Event | Diegetic response |
| --- | --- |
| Approach | Continuous dry footprints, a domed wet rim, swelling bubbles and a quiet spatial pop on rupture |
| Ground contact | Local pressure hollow, displaced ridge and trailing wakes for the hero and Pursuers, sticky foot shape plus stretching filaments, one squelch and softer distance-based steps |
| Release | Remove speed sign immediately, peel a first thread with a soft pop, suppress repeated pops |
| Start and middle | Close the current relief, indicate the next by shape and restrained light, short rising sound |
| Wrong direction or retreat | Leave target hollow, point back to the required mark, soften to ready on cancel |
| Finish and claim | Fill final sign, reveal chest, preserve the normal opening and loot feedback |

Keep signals recognizable without hue, audio or decorative motion. Use short eased envelopes in game time. Keep combat warnings dominant. Restore settled states silently. No explanatory HUD, floating text or added prompts.

On II and III the plinth and upper courses use separate sections. Move the upper part below the plinth when it obscures the player, with a 0.10 s retreat and 0.25 s return. Leave the collision box at full height, including during dash impact. [Camera check](Execution.md#column-visibility)

## Surface motion

The [liquid surface](../../../GirlSavior/Source/GirlSavior/Expeditions/Traps/SlimeVisualSurface.cpp) builds 26 rings of 96 vertices and a second section for 15 independently phased bubbles. The nominal liquid height is 11.6 cm and the lip reaches about 20 cm. Keep the last ring fixed at the actual wet boundary. The opaque material uses the curved surface normals and camera vector for glints on crests and bubble shoulders. The underlying floor still supports the character.

Five contact slots supply pressure points and 18 transient waves reuse a circular buffer. Advance the surface in gameplay time up to 30 Hz within 23.5 m of the player or during contact. A foot depresses the surface by up to 7.7 cm, with a surrounding ridge and a wave emitted about every 48 cm of travel. Release clears the marker immediately while displaced liquid settles. At rupture the dome drops under the surface and a ring expands and subsides. OnBubbleBurst supplies local coordinates to the actor. Distance, repetition and recent steps govern the sound. Reuse section indices and update positions, normals and the pool's vertex colors. Alpha values 204–227 supply interpolated contact pressure for the material. The crest and trough share the color upload. Do not recook collision.

## Required skills

Use `girlsavior-procedural-objects` and `ue-procedural-generation` for meshes, `ue-materials-rendering` for shading, `girlsavior-art-direction-and-readability` and `girlsavior-game-feel-and-juice` for responses and `ue-audio-system` for spatial sound.
