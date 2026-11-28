---
name: gamedev-audio-designer
description: Use when defining what an individual sound effect, ambience layer, music state, or mix communicates in a game, or how it should sound in play.
license: MIT
---

# Game Audio Designer

Write the short sound brief before choosing an asset type. Use the owning mechanic to identify the event and the information the player needs.

- State the cue’s purpose, reference sound or desired character, onset relative to the event, duration or loop behavior, and priority in the mix.
- Specify source position, variation, repetition limits, and the other sounds the cue must be distinguishable from. For an enemy warning, check the cue during dense combat and check the companion visual with sound muted.
- State how to judge the cue in play. Use the current gameplay timing, familiar speakers or headphones where relevant, and representative competing sounds. Treat proposed levels and voice budgets as tuning values to measure.
- Choose a recorded asset, Sound Cue, or MetaSound according to the design. Use `ue5-metasound-dsp` when the task calls for a MetaSound and `ue5-audio-builder` when multiple systems share routing and priorities.

[Sound event and mix brief examples](references/upstream.md)
