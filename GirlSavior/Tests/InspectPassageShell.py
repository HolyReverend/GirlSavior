"""Print saved placement and owner data for the Step 57 source fixtures."""
import unreal as u
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
for name in ("ResourceGatheringGenerated", "RescueLioraGenerated"):
    assert levels.load_level("/Game/Maps/TestMaps/" + name)
    for a in actors.get_all_level_actors():
        p = a.get_actor_location()
        e = a.get_actor_bounds(False)[1]
        u.log(f"GS57 {name} {a.get_actor_label()} {a.get_class().get_name()} {p.x:.0f},{p.y:.0f},{p.z:.0f} {e.x:.0f},{e.y:.0f},{e.z:.0f} yaw={a.get_actor_rotation().yaw:.0f}")
