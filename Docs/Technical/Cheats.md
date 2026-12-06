# Gameplay cheats

Open the Unreal console with the Tilde key during PIE or in a Development build. Enter the command without arguments. This list covers GirlSavior gameplay cheats.

| Command | Effect | Where to use it |
| --- | --- | --- |
| `sv_giveallweapon` | Fills empty expedition slots with the weapons missing from the current set. From a fresh start, slots 1–3 hold the pistol, shotgun and assault rifle. | In a local combat expedition with a living hero, including its safe starting area. |
| `sv_giveallheroines` | Saves every Camp heroine as rescued and opens her active and passive abilities at the Expedition Table. | On any map in a local PIE or Development game session. |
| `sv_savedelete` | Queues a reset of the current local campaign. Both save banks and any legacy banks eligible for reimport are cleared at normal session shutdown. The next launch starts with the default pistol. | In a local PIE or Development game session. Enter the command, then stop PIE or quit the game normally. |

Use `1`–`3` to select the granted weapons. The command keeps existing slot assignments, the active weapon and the current cooldown. If the slots already contain all weapons, entering the command again leaves the set as it is.

The grant lasts until leaving the current expedition world. Checkpoints keep the equipment admitted at launch. When the active slot came from the cheat, Continue selects the first saved weapon and carries over the shared firing cooldown. The command leaves the confirmed Camp loadout and weapon unlocks intact. Shipping builds omit the command.

`sv_giveallheroines` persists in the current campaign and can be repeated safely. The Expedition Table refreshes immediately in Camp. An expedition already in progress keeps its selected support. Choose the newly available heroines at the table for the next expedition.

The reset keeps the current progress available until the GameInstance shuts down. PIE and the packaged game use separate profiles. Other profiles and user settings are unaffected. An interrupted process exit can prevent the shutdown reset. [Campaign namespaces](SaveSystem/Storage.md#namespace-and-fault-isolation)
