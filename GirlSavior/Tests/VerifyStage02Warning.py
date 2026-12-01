"""Run in an active PIE session with Unreal Editor Python to observe warning timing."""
import json
from contextlib import ExitStack
from pathlib import Path

import unreal


world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
assert world, 'Start PIE before running the probe'
hero = unreal.GameplayStatics.get_player_pawn(world, 0)
camera = unreal.GameplayStatics.get_player_camera_manager(world, 0)
fixtures = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.GirlSaviorPrototypeWarningFixture)
assert hero and camera and len(fixtures) == 1, 'Expected a player, camera and one warning fixture'
warning = fixtures[0]
assert warning.get_editor_property('hidden'), 'The warning fixture is already active'
movement = hero.get_movement_component()
assert movement
output = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / 'Stage2' / 'WarningTiming.json'
output.parent.mkdir(parents=True, exist_ok=True)

state = {'frames': 0, 'last': 0, 'max_dt': 0}
result = {'samples': []}
cleanup = ExitStack()
cleanup.callback(camera.request_follow_snap)
cleanup.callback(movement.set_editor_property, 'velocity', movement.get_editor_property('velocity').copy())
cleanup.callback(movement.set_movement_mode, movement.movement_mode, movement.custom_movement_mode)
cleanup.callback(hero.set_actor_transform, hero.get_actor_transform(), False, True)


def observe(delta_seconds):
    try:
        state['frames'] += 1
        elapsed = unreal.GameplayStatics.get_time_seconds(world) - start
        state['max_dt'] = max(state['max_dt'], elapsed - state['last'])
        state['last'] = elapsed
        cue = any(actor.get_life_span() > 0 for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor))
        result['samples'].append({'elapsed': elapsed, 'hidden': warning.get_editor_property('hidden'), 'impact': cue})
        if elapsed < 1.2 and state['frames'] < 600:
            return
        tolerance = state['max_dt'] + .01
        hidden = next((sample['elapsed'] for sample in result['samples'] if sample['hidden']), None)
        impact = next((sample['elapsed'] for sample in result['samples'] if sample['impact']), None)
        clear = next((sample['elapsed'] for sample in result['samples']
                      if impact is not None and sample['elapsed'] > impact and not sample['impact']), None)
        result.update({'hidden_at': hidden, 'impact_at': impact, 'impact_cleared_at': clear, 'max_dt': state['max_dt']})
        result['passed'] = bool(result['trigger_active_immediately'] and hidden is not None and impact is not None
                                and .8 - tolerance <= hidden <= .8 + tolerance and .8 - tolerance <= impact <= .8 + tolerance
                                and clear is not None and .15 - tolerance <= clear - impact <= .15 + tolerance)
    except Exception as error:
        result.update({'passed': False, 'error': str(error)})
    try:
        cleanup.close()
    except Exception as error:
        result.update({'passed': False, 'restore_error': str(error)})
    output.write_text(json.dumps(result, indent=2), encoding='utf-8')
    unreal.log('Stage2 warning timing passed=' + str(result['passed']))


try:
    movement.stop_movement_immediately()
    movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
    hero.set_actor_location(unreal.Vector(900, 0, 90), False, True)
    camera.request_follow_snap()
    start = unreal.GameplayStatics.get_time_seconds(world)
    hero.set_actor_location(unreal.Vector(1170, 0, 90), False, True)
    result['trigger_active_immediately'] = not warning.get_editor_property('hidden')
    cleanup.callback(unreal.unregister_slate_post_tick_callback, unreal.register_slate_post_tick_callback(observe))
except BaseException:
    cleanup.close()
    raise
