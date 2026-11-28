# Blueprint playback patterns

| Event | Native Unreal pattern |
| --- | --- |
| Confirmed menu action | Play a non-positional one-shot with Play Sound 2D. |
| Confirmed impact or attack signal | Play at the committed world location with the chosen attenuation and concurrency. Keep timing and priority in the sound brief. |
| Ambience zone entry or exit | Own an Audio Component and fade it in or out. Define how repeated or overlapping entries affect that component. |
| Committed state change with a parameterized sound | Set the named Float, Int, or Trigger parameter on the owning Audio Component at the point specified by the cue. Check the corresponding MetaSound graph input and behavior in PIE. |

Use the Asset Registry or editor search to locate existing sound assets. For Blueprint graphs use the available Epic Unreal MCP toolset or the Blueprint editor. Check the operation and asset before editing.

