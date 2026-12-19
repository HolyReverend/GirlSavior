"""Author and reopen the Rift Weaver combat fixtures in Unreal Editor."""
import unreal as u

assets = u.get_editor_subsystem(u.EditorAssetSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
data = "/Game/Data/DataAssets/Combat/"
blueprints = "/Game/Blueprints/Combat/"
maps = "/Game/Maps/TestMaps/"
role = u.GirlSaviorEnemyRole.RIFT_WEAVER
old_role = u.GirlSaviorEnemyRole.STONEBREAKER
exit_offsets = [
    u.Vector(280, 0, 0), u.Vector(160, -240, 0), u.Vector(160, 240, 0),
    u.Vector(-280, 0, 0), u.Vector(-160, -240, 0), u.Vector(-160, 240, 0),
]


def copy_asset(source, target):
    asset = assets.load_asset(target) if assets.does_asset_exist(target) else assets.duplicate_asset(source, target)
    assert asset, target
    return asset


definition = copy_asset(data + "DA_EnemyPursuer", data + "DA_EnemyRiftWeaver")
definition.set_editor_property("role", role)
definition.set_editor_property("walk_speed", 370.0)
vitals = definition.get_editor_property("vitals")
vitals.set_editor_property("max_health", 160.0)
definition.set_editor_property("vitals", vitals)
assert assets.save_loaded_asset(definition, False)

blueprint = copy_asset(blueprints + "BP_EnemyPursuer", blueprints + "BP_EnemyRiftWeaver")
weaver_class = blueprint.generated_class()
u.get_default_object(weaver_class).set_editor_property("definition", definition)
assert assets.save_loaded_asset(blueprint, False)


def enemies(placed_actors, enemy_role):
    return [
        actor for actor in placed_actors
        if isinstance(actor, u.GirlSaviorEnemyCharacter)
        and actor.get_editor_property("definition")
        and actor.get_editor_property("definition").get_editor_property("role") == enemy_role
    ]


def author_arena(template, name, pursuer_count):
    destination = maps + name
    if assets.does_asset_exist(destination):
        assert levels.load_level(destination)
    else:
        assert levels.new_level_from_template(destination, maps + template)

    placed = actors.get_all_level_actors()
    existing = enemies(placed, role) or enemies(placed, old_role)
    assert len(existing) == 1
    old = existing[0]
    encounter = next(actor for actor in placed if isinstance(actor, u.GirlSaviorCombatEncounter))
    home = old.get_actor_location()
    bounds = old.get_editor_property("fixture_room_bounds")
    assert bounds
    # Fixed exposure keeps the very first floor warning readable during camera startup.
    volume = next((a for a in placed if a.get_actor_label() == "Weaver arena exposure"), None)
    if not volume:
        volume = actors.spawn_actor_from_class(u.PostProcessVolume, u.Vector(0, 0, 500))
        volume.set_actor_label("Weaver arena exposure")
    volume.set_editor_property("unbound", True)
    volume.set_editor_property("priority", 100.0)
    settings = volume.get_editor_property("settings")
    for field, value in [("min_brightness", 2.5), ("max_brightness", 2.5), ("bias", 0.0)]:
        settings.set_editor_property("override_auto_exposure_" + field, True)
        settings.set_editor_property("auto_exposure_" + field, value)
    volume.set_editor_property("settings", settings)
    start = next(actor for actor in placed if isinstance(actor, u.PlayerStart))
    # Start on open floor with the obstruction beside the approach.
    start.set_actor_location(u.Vector(home.x - 500, home.y, start.get_actor_location().z), False, True)
    # The template activates at its old western doorway. Match the playable arena instead.
    trigger = encounter.get_editor_property("first_room_volume")
    trigger.set_world_location(bounds.get_actor_location(), False, True)
    trigger.set_box_extent(u.Vector(790, 820, 180), True)
    u.log(f"RIFT_START {start.get_actor_location()} home={home} trigger={trigger.get_world_location()}")
    half_height = definition.get_editor_property("capsule_half_height")
    weaver_home = u.Vector(home.x, home.y, half_height + 2.0)
    facing = old.get_actor_rotation()
    roster = list(encounter.get_editor_property("placed_enemies"))
    assert actors.destroy_actor(old)
    weaver = actors.spawn_actor_from_class(weaver_class, weaver_home, facing)
    assert weaver
    weaver.set_actor_label("Rift Weaver")
    weaver.set_editor_property("encounter", encounter)
    weaver.set_editor_property("fixture_room_bounds", bounds)
    weaver.set_editor_property("rift_exit_offsets", exit_offsets)
    weaver.tags = [u.Name("CombatRetainFixture"), u.Name("DashHardBlocker")]
    classes = encounter.get_editor_property("enemy_classes")
    classes[role] = weaver_class
    encounter.set_editor_property("enemy_classes", classes)
    encounter.set_editor_property("placed_enemies", [actor for actor in roster if actor != old] + [weaver])
    assert levels.save_current_level()

    assert levels.load_level(maps + "RescueLiora")
    assert levels.load_level(destination)
    placed = actors.get_all_level_actors()
    saved = enemies(placed, role)
    assert len(saved) == 1 and not enemies(placed, old_role)
    assert len(enemies(placed, u.GirlSaviorEnemyRole.PURSUER)) == pursuer_count
    assert saved[0].get_editor_property("fixture_room_bounds")
    expected_coordinates = [(point.x, point.y, point.z) for point in exit_offsets]
    saved_coordinates = [(point.x, point.y, point.z) for point in saved[0].get_editor_property("rift_exit_offsets")]
    assert saved_coordinates == expected_coordinates
    u.log(f"RIFT_WEAVER_78_CONTENT_OK {destination}")


author_arena("StonebreakerArena", "RiftWeaverSolo", 0)
author_arena("StonebreakerMixedArena", "RiftWeaverMixed", 2)
