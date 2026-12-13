"""Remove superseded arrow art from the exact authored and generated rescue maps."""

import unreal


def load_cue_class():
    directory = "/Game/Blueprints/Expeditions/Navigation"
    asset_name = "BP_ExpeditionNavigationCue"
    asset_path = f"{directory}/{asset_name}"
    assets = unreal.EditorAssetLibrary
    if not assets.does_asset_exist(asset_path):
        factory = unreal.BlueprintFactory()
        factory.set_editor_property("parent_class", unreal.GirlSaviorExpeditionNavigationCue)
        blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(asset_name, directory, unreal.Blueprint, factory)
        assert blueprint and assets.save_loaded_asset(blueprint)
    cue_class = assets.load_blueprint_class(asset_path)
    assert cue_class
    return cue_class


def migrate_maps():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    assert not levels.is_in_play_in_editor()
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
    root = "/Game/Maps/TestMaps/"
    targets = ("RescueLiora", "RescueLioraGenerated", "RescueLioraGenerated11Fixture", "RescueLioraGenerated12Fixture")
    superseded = tuple(f"Rescue.Liora.Cue.{name}" for name in ("Return", "QuietArrow", "QuietLead", "RiskArrow", "RiskLead"))
    preview_tag = "RescueNavigation.RiskCachePreview"
    cue_class = load_cue_class()
    for name in targets:
        assert levels.load_level(root + name, unreal.LevelEditorUnsavedChangesPolicy.DISCARD)
        old_arrows = [actor for actor in actors.get_all_level_actors()
                      if isinstance(actor, unreal.StaticMeshActor) and actor.get_actor_label().startswith(superseded)]
        for actor in old_arrows:
            assert actors.destroy_actor(actor)
        route = next(actor for actor in actors.get_all_level_actors() if isinstance(actor, unreal.GirlSaviorExpeditionRoute))
        changed = bool(old_arrows)
        if route.get_editor_property("navigation_cue_class") != cue_class:
            route.set_editor_property("navigation_cue_class", cue_class)
            changed = True
        for actor in actors.get_all_level_actors():
            if actor.get_actor_label().startswith("Rescue.Liora.Cue.RiskChest") and not actor.actor_has_tag(preview_tag):
                actor.set_editor_property("tags", [*actor.get_editor_property("tags"), preview_tag])
                changed = True
        if changed:
            assert levels.save_current_level()
        assert levels.load_level("/Game/Maps/Demo", unreal.LevelEditorUnsavedChangesPolicy.DISCARD)
        assert levels.load_level(root + name, unreal.LevelEditorUnsavedChangesPolicy.DISCARD)
        cues = [actor for actor in actors.get_all_level_actors()
                if isinstance(actor, unreal.StaticMeshActor) and actor.get_actor_label().startswith("Rescue.Liora.Cue.")]
        assert cues and all(not cue.get_actor_label().startswith(superseded) for cue in cues)
        assert any(cue.actor_has_tag(preview_tag) for cue in cues)
        route = next(actor for actor in actors.get_all_level_actors() if isinstance(actor, unreal.GirlSaviorExpeditionRoute))
        assert route.get_editor_property("navigation_cue_class") == cue_class
        for cue in cues:
            mesh = cue.static_mesh_component
            assert str(mesh.get_collision_profile_name()) == "NoCollision", cue.get_actor_label()
            assert not mesh.get_editor_property("can_ever_affect_navigation"), cue.get_actor_label()
        unreal.log(f"GIRLSAVIOR_15A_MAP_OK {name} removed={len(old_arrows)} preserved={len(cues)}")
    unreal.log("GIRLSAVIOR_15A_MAPS_OK")


migrate_maps()
