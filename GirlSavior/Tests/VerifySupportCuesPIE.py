"""Replay confirmed 9C combat cues with the saved presenter in rendered PIE."""

import json
import time
import traceback
from pathlib import Path

import unreal


LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
GAME = unreal.GameplayStatics
OUTPUT = Path(__file__).resolve().parents[1] / "Saved" / "MixedCombatSupport" / "9C" / "PIE1280"


def command(world, text):
    unreal.SystemLibrary.execute_console_command(world, text)


def cue(world, text):
    command(world, f"GirlSavior.TestSupportCues {text}")


def feedback(world, text):
    command(world, f"GirlSavior.TestFeedback {text}")


def saira(world, text):
    command(world, f"GirlSavior.TestSairaRecovery {text}")


def now(world):
    return GAME.get_time_seconds(world)


def wait_until(predicate, label, timeout=8):
    deadline = time.monotonic() + timeout
    while not predicate():
        if time.monotonic() >= deadline:
            raise RuntimeError(f"Timed out waiting for {label}")
        yield


def at(world, game_time):
    yield from wait_until(lambda: now(world) >= game_time, f"game time {game_time:.3f}")


def snapshot(world, name, capture=False):
    cue(world, f"Snapshot {name}")
    if capture:
        path = (OUTPUT / f"{name}.png").resolve()
        command(world, f'Shot showui -nosuffix filename="{path}"')
        # A capture needs a render frame before the next fixture mutation.
        yield


def hero_in(world):
    hero = GAME.get_player_character(world, 0)
    if not hero:
        raise RuntimeError("The live PIE hero was lost")
    return hero


def aim(world, x=220.0, y=0.0):
    start = hero_in(world).get_actor_location()
    feedback(world, f"Aim {start.x + x} {start.y + y}")


def slot(world, number):
    fire = hero_in(world).get_fire_component()
    feedback(world, f"Slot {number} Down")
    yield from wait_until(lambda: fire.get_active_weapon_slot() == number - 1, f"slot {number}")
    feedback(world, f"Slot {number} Up")
    yield


def fire(world, duration=0.05):
    stop = now(world) + duration
    feedback(world, "Fire Down")
    yield from at(world, stop)
    feedback(world, "Fire Up")
    yield


def presenter(world):
    actors = GAME.get_all_actors_of_class(world, unreal.GirlSaviorCombatFeedbackPresenter)
    return actors[0] if len(actors) == 1 else None


def accelerator_lane(world, encounter):
    cue(world, "Setup Ida")
    aim(world)
    yield from at(world, now(world) + 0.1)
    yield from snapshot(world, "IdaIdle", True)
    yield from fire(world, 0.045)
    yield from snapshot(world, "IdaPistolPeak", True)
    yield from at(world, now(world) + 0.3)
    yield from slot(world, 2)
    yield from snapshot(world, "IdaShotgunIdle")
    yield from fire(world, 0.045)
    yield from snapshot(world, "IdaShotgunPeak", True)
    yield from at(world, now(world) + 0.72)
    yield from slot(world, 3)
    yield from snapshot(world, "IdaRifleIdle")
    feedback(world, "Fire Down")
    end = now(world) + 0.55
    tick = now(world) + 0.04
    for index in range(4):
        yield from at(world, tick)
        yield from snapshot(world, f"IdaRifle{index}", index == 0)
        tick += 0.13
    yield from at(world, end)
    feedback(world, "Fire Up")
    feedback(world, "Move Down")
    yield
    feedback(world, "DashKey Down")
    yield
    yield from snapshot(world, "IdaDash", True)
    feedback(world, "DashKey Up")
    feedback(world, "Move Up")
    cue(world, "HideWeapon")
    yield
    yield from snapshot(world, "IdaHidden", True)
    cue(world, "ShowWeapon")
    yield
    yield from snapshot(world, "IdaShown")
    previous_pawn = encounter.get_hero()
    saira(world, "Detach")
    yield from wait_until(lambda: not encounter.get_hero(), "Ida pawn unbind")
    yield from snapshot(world, "IdaUnbound")
    saira(world, "Reattach")
    yield from wait_until(lambda: encounter.get_hero() == previous_pawn, "Ida pawn rebind")
    yield
    yield from snapshot(world, "IdaRebound")
    saira(world, "Hit 500")
    assert encounter.get_run_state() == unreal.GirlSaviorRunState.DEFEATED
    yield
    yield from snapshot(world, "IdaDefeat", True)


def turret_lane(world, _encounter):
    cue(world, "Setup Ida")
    center = hero_in(world).get_actor_location()
    started = now(world)
    cue(world, "Target")
    yield from at(world, started + 0.18)
    yield from snapshot(world, "TurretPlaced", True)
    cue(world, "LatePresenter")
    yield
    yield from snapshot(world, "TurretLate")
    yield from at(world, started + 1.045)
    yield from snapshot(world, "TurretRound", True)
    yield from at(world, started + 1.106)
    yield from snapshot(world, "TurretImpact", True)
    cue(world, "TargetAway")
    saira(world, "PauseExtraction")
    assert GAME.is_game_paused(world)
    yield from snapshot(world, "TurretSavePause", True)
    saira(world, "ResumeExtraction")
    assert not GAME.is_game_paused(world)
    yield
    yield from snapshot(world, "TurretSaveResumed")
    hero_in(world).set_actor_location(center + unreal.Vector(62, -62, 0), False, True)
    feedback(world, "Focus Background")
    feedback(world, "Move Down")
    while now(world) < started + 2.35 and hero_in(world).get_actor_location().x > center.x - 45:
        yield
    feedback(world, "Move Up")
    yield from snapshot(world, "TurretWalkedAcross")
    location = hero_in(world).get_actor_location()
    results["walked_across_turret"] = location.x <= center.x - 45 and location.y >= center.y + 38
    yield from at(world, started + 2.27)
    yield from snapshot(world, "TurretMissedTwo", True)
    cue(world, "TargetBack")
    yield from at(world, started + 3.045)
    yield from snapshot(world, "TurretRoundThree", True)
    cue(world, "NextRoom")
    yield from at(world, now(world) + 0.1)
    yield from snapshot(world, "TurretRoomExit", True)


def liora_lane(world, _encounter):
    cue(world, "Setup Liora")
    aim(world)
    yield from slot(world, 2)
    volley = now(world)
    yield from fire(world)
    yield from at(world, volley + 0.22)
    yield from snapshot(world, "TraceTwo", True)
    cue(world, "LatePresenter")
    yield
    yield from snapshot(world, "TraceLateTwo")
    yield from slot(world, 3)
    yield from at(world, volley + 0.96)
    yield from fire(world)
    yield from at(world, volley + 1.13)
    yield from snapshot(world, "TraceRefreshed")
    cue(world, "Threat Shooter")
    yield from at(world, now(world) + 0.06)
    cue(world, "Saturation")
    cue(world, "ArmLightning")
    yield from at(world, now(world) + 0.065)
    yield from snapshot(world, "LightningShooterOverlap", True)
    for index in range(8):
        yield from at(world, volley + 1.50 + index * 0.045)
        yield from snapshot(world, f"TraceExpiry{index}")
    yield from snapshot(world, "TraceOnlyA", True)
    cue(world, "RetireA")
    yield
    yield from snapshot(world, "TraceRetired", True)


def saira_lane(world, encounter):
    original = encounter.get_hero()
    saira(world, "Setup 5")
    yield from wait_until(lambda: encounter.get_hero() and encounter.get_hero() != original, "Saira fixture bind")
    original.set_actor_hidden_in_game(True)
    yield from at(world, now(world) + 0.3)
    saira(world, "Hit 4")
    yield from at(world, now(world) + 0.23)
    yield from snapshot(world, "SairaPartial", True)
    saira(world, "Hit 6")
    yield from at(world, now(world) + 0.37)
    yield from snapshot(world, "SairaEmptyWithBase", True)
    cue(world, "Threat Charger")
    yield from at(world, now(world) + 0.065)
    cue(world, "Saturation")
    seal = now(world)
    saira(world, "Hit 43")
    yield from at(world, seal + 0.40)
    yield from snapshot(world, "SairaSealChargerOverlap", True)
    cue(world, "RetireThreat")
    yield from at(world, seal + 2.13)
    yield from snapshot(world, "SairaSealExpired", True)
    yield from at(world, seal + 6.18)
    yield from snapshot(world, "SairaRefilled", True)


def fallback_lane(world, _encounter):
    cue(world, "MissingMeshes")
    cue(world, "Setup Ida")
    started = now(world)
    cue(world, "Target")
    yield from at(world, started + 1.075)
    enemies = GAME.get_all_actors_of_class(world, unreal.GirlSaviorEnemyCharacter)
    target = next(enemy for enemy in enemies if enemy.actor_has_tag("CueTurret"))
    assert abs(target.get_damage_receiver().get_health() - 194.0) < 0.001
    hud = GAME.get_player_controller(world, 0).get_hud().get_vitals_widget()
    assert hud.is_in_viewport()
    yield from snapshot(world, "MissingMeshes")


def lane(name, scenario):
    settings = LEVELS.get_play_settings()
    settings.set_editor_property("play_number_of_clients", 1)
    LEVELS.editor_request_begin_play_with_settings(settings)
    yield from wait_until(lambda: EDITOR.get_game_world() is not None, f"{name} PIE world", 20)
    world = EDITOR.get_game_world()
    assert "UEDPIE" in world.get_path_name()
    encounters = GAME.get_all_actors_of_class(world, unreal.GirlSaviorCombatEncounter)
    assert len(encounters) == 1
    encounter = encounters[0]
    original = hero_in(world)
    yield from wait_until(lambda: encounter.get_hero() == original, "encounter binding")
    loc = encounter.get_editor_property("rooms")[0].get_editor_property("volume").get_world_location()
    original.set_actor_location(unreal.Vector(loc.x, loc.y, original.get_actor_location().z), False, True)
    yield from wait_until(lambda: encounter.get_run_state() == unreal.GirlSaviorRunState.ACTIVE, "first room")
    feedback(world, "Viewport 1280 720")
    feedback(world, "Focus Background")
    yield from at(world, now(world) + 0.9)
    assert presenter(world)
    feedback(world, "MeasureView")
    unreal.log(f"9C lane begin {name}")
    yield from scenario(world, encounter)
    results["lanes"].append(name)
    unreal.log(f"9C lane end {name}")
    LEVELS.editor_request_end_play()
    yield from wait_until(lambda: not LEVELS.is_in_play_in_editor(), "PIE teardown")
    yield


def run():
    for name, scenario in (("accelerator", accelerator_lane), ("turret", turret_lane), ("liora", liora_lane),
                           ("saira", saira_lane), ("fallback", fallback_lane)):
        yield from lane(name, scenario)
    results["recorded"] = True


def finish():
    (OUTPUT / "Replay.json").write_text(json.dumps(results, ensure_ascii=False, indent=2), encoding="utf-8")
    unreal.SystemLibrary.quit_editor()


def tick(_delta):
    try:
        next(replay)
        return
    except StopIteration:
        pass
    except Exception:
        results["error"] = traceback.format_exc()
        unreal.log_error(results["error"])
    unreal.unregister_slate_post_tick_callback(handle)
    finish()


OUTPUT.mkdir(parents=True, exist_ok=True)
results = {"recorded": False, "lanes": []}
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
try:
    assert unreal.EditorLoadingAndSavingUtils.load_map("/Game/Maps/TestMaps/CombatPrototypeRoute")
    replay = run()
    handle = unreal.register_slate_post_tick_callback(tick)
except Exception:
    results["error"] = traceback.format_exc()
    unreal.log_error(results["error"])
    finish()
