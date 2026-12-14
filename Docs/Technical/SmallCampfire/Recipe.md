# Hearth recipe · revision 1

[Plan](ImplementationPlan.md) · [Concept](../../../Arts/Visions/Abyss/Environment/SmallCampfire-v1.png) · [Asset budget](../../GameDesign/ArtAndPerformance/AssetBudget.md)

## Construction

Under GirlSavior/Source/GirlSavior/Expeditions/Campfire, implement GirlSaviorCampfireRecipe.h and .cpp. Reuse the validated PuzzleArt::FMesh buffers and triangle helpers. BuildHearth(FMesh& Out, uint32 Seed, bool bSpent) fills one empty buffer in floor-local centimetres with Z up and XY centred. A nominal 118 cm square plinth rises about 50 cm. Set the bowl lip near 80 cm, radius about 51 cm and flame origin at Z 73. Keep the footprint within 130 cm and fuel below Z 115. The base is static for a given run. One bounded runtime build per appearance permits unique chipped silhouettes and changing fuel without a baked variant library. Rebuild only on change to spent fuel or a different seed.

- Use separate cap and footing stones, corner supports, inset dark panels and a raised lozenge frieze. Vary breaks, corner cuts, asymmetrical chips and relief motifs using local FRandomStream draws. Avoid thin coplanar overlays.
- Turn a bronze bowl with a thick rolled highlight, dark inside and continuous outward normals around curved spans. Split hard edges at the rim. Nest coals and crossed split wood inside. Spent shows short charred sticks with a lower pale ash bed. Retain the same base and bowl.
- Encode linear base tint in RGB, finish in alpha (stone .05, bronze .25, bark .45, cut end .55, coal .70, ash .85, raised ornament .95). UV0 is local cm, along grain on wood. [Material contract](FireAndSurface.md). Use one opaque slot and at most 3,000 triangles, targeting 2,000. Fire and protection are counted separately.
- Seed with the existing cosmetic hash of SourceId, anchor, recipe revision and persistent run GUID. Use separate cosmetic draws from gameplay. Confirm a replay preserves the same stamp, another run can vary it, and phase changes preserve the masonry.
- In Tests/CampfireRecipeTests.cpp cover extreme and typical seeds, finite attributes, index bounds, both sides of bevels, curved normals, stable repeated buffers, varied patterns and wear, spent silhouette and triangle count.

## Required skills

Use `girlsavior-procedural-objects` and `ue-procedural-generation` for local mesh construction, `girlsavior-art-direction-and-readability` for proportions and `ue-testing-debugging` for buffer validation.
