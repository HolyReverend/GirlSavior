# MetaSound signal flow examples

These diagrams describe the signal flow. Check the names and types of the corresponding nodes and pins in the installed UE version.

| Effect | Signal flow | Useful checks |
| --- | --- | --- |
| Short notification or warning | On play → trigger Attack/Decay envelope. Multiply a sine or filtered noise by the envelope. Send audio to the output and the envelope's completion to the one-shot finish output. | Audible onset, audible duration, clean end, separation from other warnings. |
| Sample-based impact | On play → Wave Player. Filter and level the audio output. Route the player's completion to one-shot finish unless a separate effect tail owns completion. | Imported wave assigned, consistent loudness across variations, tail stays audible. |
| Ambient loop | Loop a wave or generator. Use a slow low-frequency oscillator to vary filter cutoff within an audible range. Route stop to the component or graph fade chosen for the cue. | Smooth start and stop, continuity across loop boundaries, cleanup when changing maps. |

Use an audio-rate envelope to shape amplitude and a control-rate value for parameters such as a filter cutoff. Use only supported conversions between pin types. Check summed peak level when mixing layers.
