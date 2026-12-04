"""Wire the saved generated shell to the saved catalog in an isolated editor."""

import os
import unreal


MAP = "/Game/Maps/TestMaps/RescueLioraGenerated"
SOURCE = "/Game/Maps/TestMaps/RescueLiora"
CATALOG = "/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLiora"
FORK_TAG = "GeneratedRescue.Cue.Fork"
MERGE_TAG = "GeneratedRescue.Cue.Merge"
STAGING_Z = -14000
SUPERSEDED_CUES = tuple(f"Rescue.Liora.Cue.{name}" for name in ("Return", "QuietArrow", "QuietLead", "RiskArrow", "RiskLead"))
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert not levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert levels.load_level(SOURCE, unreal.LevelEditorUnsavedChangesPolicy.DISCARD)
cues = []
for actor in actors.get_all_level_actors():
    label = actor.get_actor_label()
    if not isinstance(actor, unreal.StaticMeshActor) or not label.startswith("Rescue.Liora.Cue."):
        continue
    if label.startswith(SUPERSEDED_CUES):
        continue
    position = actor.get_actor_location()
    rotation = actor.get_actor_rotation()
    tag = FORK_TAG
    mesh = actor.static_mesh_component
    tags = [tag]
    if actor.actor_has_tag("RescueNavigation.RiskCachePreview"):
        tags.append("RescueNavigation.RiskCachePreview")
    cues.append((label, position + unreal.Vector(0, 0, STAGING_Z), rotation,
                 actor.get_actor_scale3d(), mesh.static_mesh, mesh.get_material(0), tags))
assert cues
assert levels.load_level(MAP, unreal.LevelEditorUnsavedChangesPolicy.DISCARD)
catalog = unreal.EditorAssetLibrary.load_asset(CATALOG)
assert catalog and not list(catalog.get_assembly_validation_errors())
routes = [actor for actor in actors.get_all_level_actors()
          if isinstance(actor, unreal.GirlSaviorExpeditionRoute)]
assert len(routes) == 1
routes[0].set_editor_property("generated_assembly_catalog", catalog)
for actor in actors.get_all_level_actors():
    if isinstance(actor, unreal.StaticMeshActor) and actor.get_actor_label().startswith(SUPERSEDED_CUES):
        assert actors.destroy_actor(actor)
existing_cues = {actor.get_actor_label() for actor in actors.get_all_level_actors()
                 if actor.actor_has_tag(FORK_TAG) or actor.actor_has_tag(MERGE_TAG)}
for label, position, rotation, scale, shape, material, tags in cues:
    if label in existing_cues:
        continue
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, position, rotation)
    assert actor
    actor.set_actor_label(label)
    actor.set_editor_property("tags", tags)
    actor.set_actor_scale3d(scale)
    mesh = actor.static_mesh_component
    mesh.set_mobility(unreal.ComponentMobility.MOVABLE)
    assert mesh.set_static_mesh(shape)
    mesh.set_material(0, material)
    mesh.set_collision_profile_name("NoCollision")
    mesh.set_editor_property("can_ever_affect_navigation", False)
    mesh.set_editor_property("cast_shadow", False)
assert levels.save_current_level()
assert levels.load_level("/Game/Maps/Demo", unreal.LevelEditorUnsavedChangesPolicy.DISCARD)
assert levels.load_level(MAP, unreal.LevelEditorUnsavedChangesPolicy.DISCARD)
routes = [actor for actor in actors.get_all_level_actors()
          if isinstance(actor, unreal.GirlSaviorExpeditionRoute)]
assert len(routes) == 1
assert routes[0].get_editor_property("generated_assembly_catalog") == catalog
assert sum(actor.actor_has_tag(FORK_TAG) or actor.actor_has_tag(MERGE_TAG)
           for actor in actors.get_all_level_actors()) == len(cues)
unreal.log("GIRLSAVIOR_14C_SHELL_OK")
if os.environ.get("GS_14C_QUIT_EDITOR") == "1":
    unreal.SystemLibrary.quit_editor()
