# Combat and presentation contracts

Shared runtime boundaries. Use the linked feature documents for tuning and verification. [Current project architecture](../Architecture.md)

## Input, movement and firing

- `CanUseGameplayInput()` checks the shared gameplay viewport and requires window focus. Fire presses use the same viewport eligibility checks and sample the constrained rectangle before focus acquisition completes. Full suspension uses `SetGameplayInputAvailable(false)` to clear movement and aim samples and cancel fire and dash. Movement-only locks leave aiming available. Mouse input uses GameAndUI with CaptureDuringMouseDown, a visible cursor, and DoNotLock.
- Aim ticks in `TG_PostUpdateWork` after camera evaluation and uses absolute viewport pixels with the constrained view rectangle. Consumers use `GetAimDirection()`. Fire ticks after aim, rechecks the gameplay gate, combat permission, and cursor inclusion, and cancels the series on failure.
- Fire uses one configurable mouse button (default LMB) routed through InputKey edges. A ready tap survives release until the firing tick. Cooldown taps do not queue. The double game-time deadline survives cancellation, pause, and rate changes. Successful launches use actual shot time plus 1 / ShotsPerSecond (initially 4). New presses are required after cancellation.
- `SetSafeAreaActive` tracks overlapping zones and cancels fire and dash on entry while walking remains available. Possession inside a zone synchronizes both registries. `SetFireAllowed` independently controls firing.
- Dash consumes a fresh Left Shift edge after Enhanced Input resolves the current WASD direction. The movement component snapshots speed and deadlines and commits short grounded capsule sweeps. The shared damage receiver queries `IsDashProtected()` at contact and blocks direct projectile, melee, and charge damage during the protection window. Area and floor damage use the usual resistance, barrier, and health calculation.

Use [weapon data and combat](../Weapons/WeaponDataAndCombat.md) for per-weapon intervals, the projectile launch snapshot and the switch contract. Default equipment, profile behavior and fixture arguments are in [weapon loadout](../Weapons/WeaponLoadout.md).

## Camera and occlusion

- The [gallery](../MagicShootingGallery/Runtime.md#curtain-timeline) borrows the puzzle focus with a local 1.30 distance multiplier to clear the two effects over the crest. The camera eases back to its normal distance on release. Hero margin correction uses the actual view offset. Other demonstrations use the default scale of one.

- Camera tuning belongs in `DA_CameraManager`. After same-pawn teleports, call `RequestFollowSnap()`.
- Room framing uses visible room footprints and `WallInset`. Side gaps within the inset can join across overlapping sides. The camera tracks room spawn and removal in its world, and checks loaded level visibility. It reuses framing until the eligible rooms, their geometry or the inset change. Room authoring supports yaw rotation and positive scale with world-up orientation.
- `CameraOcclusion` is `ECC_GameTraceChannel1`, default Ignore, configured in `Config/DefaultEngine.ini`. Fadeable components carry `CameraFade` and use custom primitive data slot 0. They overlap the channel directly or through `CameraFadeParent` boxes on [generated walls](EntryPoints.md#generated-stone-walls). The boxes and generated `CameraFadePanel` visuals respond to additional head and floor samples spanning the passage width. A hit on either can trigger a fade only when the camera and hero are on opposite sides of its [hit plane](../AbyssWalls/Assembly.md). Their shaders keep a solid base and shadow during fade. Gameplay blocking remains on separate geometry.

## Encounter and attack ownership

- The [Shieldbearer](../Shieldbearer/Execution.md) shares the Pursuer swipe, warning, lock, cancellation and recovery. Guard is derived from the live approach phase and actor facing, including after checkpoint restore. Projectile contact and Ida's turret test the incoming planar direction before dispatching physical damage. Only actual losses can trigger Static Trace. The disposable pose component moves with the body and has no collision.
- Shieldbearer is an opt-in wave role with one concurrent place. A profile referencing it needs a matching enemy class. Existing type rosters remain unchanged. Kill counters keep this role separate and use the Pursuer reward interval unless a table supplies its own.

- `PrototypeProjectile` and `EnemyProjectile` are object channels 2 and 3. Hero and enemy capsules block the opposing projectile channel in combat. The Demo projectile keeps its Pawn response. `CombatOccluder` is trace channel 4 for authored blockers and the safe boundary.
- The encounter activates when the hero leaves the safe pocket and reaches the first room. Terminal transitions close gameplay input and clear pending threats after the current dispatch. In standalone combat the outcome panel displays the lethal cause and reloads the current map on retry. Camp-managed expeditions use [terminal settlement and return](CampaignAndExpeditions.md#terminal-settlement-and-result-ui).
- Shooter and Charger reserve the encounter's dangerous slot only after a visible warning is possible. Only the matching attack ID and holder can transfer or release it. When a Shooter launches, the projectile takes ownership before it moves. Placed enemies only engage a hero within their assigned fixture bounds.
- Wave-enabled encounters count living and reserved enemies across all rooms. A wave commit uses current game time and the current constrained camera view. The hero can cross ordinary rooms with enemies alive. Door state blocks paths immediately while navigation updates its tiles. The protected pocket cancels pending reinforcements and holds enemies outside.

The [wave route contract](../ExpeditionCombat/WaveRouteAndLifecycle.md) owns rescue overrides, reservation invalidation and live enemy carryover. [Campfire combat rules](../TorchAndCampfires/CombatProtection.md) own ward admission, egress, attack and projectile cleanup.

Generated finite encounter halls reserve as many remaining roster members as one approach and the current limits allow. The commit rechecks camera, slots, wards, and shared and local capacity. The encounter publishes each successful batch and tracks the original roster indices. Failed staging rolls back that batch and leaves its members eligible. [Finite group lifecycle](../ExpeditionEncounterRebalance/GroupLifecycle.md)

The encounter applies the effective Torch radius when attaching the Torch, applying Clear Light or restoring a checkpoint. Cleanup restores the base radius. The expedition hearth uses its own light through ignition, fading, restore and stop. Its safe area owns the protection boundary. [Lighting baseline](../LightingBaseline.md)

## Presenter and combat HUD

- The encounter uses a weak warning-capability delegate from the registered feedback presenter. Detaching a presenter restores the authored mesh transform of a living posed enemy before a replacement takes ownership. The combat HUD retries incomplete viewport attachment during paused settlement and falls back to native widgets when an authored class fails. Only an attached action receives UI-only focus. [Outcome flow](../ExpeditionSettlement/ReturnFlow.md#recover-failures)

Use the [damage feedback contract](../ExpeditionCombat/DamageFeedback.md) for shot grouping, body reactions and detached threats. Weapon and XP projections are in [weapon feedback](../Weapons/WeaponFeedback.md) and [XP presentation](../HeroWeaponProgression/RunExperience.md#16b--hud-and-result-presentation).
