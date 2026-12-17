"""Derive streamable Step 57 shells without changing the historical generated maps."""
import unreal as u

levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assets = u.get_editor_subsystem(u.EditorAssetSubsystem)
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
V = u.Vector


def settings():
    return editor.get_editor_world().get_world_settings()


def index():
    return {a.get_actor_label(): a for a in actors.get_all_level_actors()}


def build(destination, source):
    assert levels.new_level_from_template(destination, "/Game/Maps/TestMaps/" + source)
    saved = index()
    settings().set_editor_property("default_game_mode", None)
    spawn = saved["SupplyVault_PlayerStart"]
    ward = saved["SupplyVault_SafePocket"]
    entry = spawn.get_actor_transform()
    relative = u.MathLibrary.make_relative_transform(entry, ward.get_actor_transform())
    marker = actors.spawn_actor_from_class(u.GirlSaviorPassageMarker, spawn.get_actor_location(), spawn.get_actor_rotation())
    marker.set_actor_label("PassageArrival")
    marker.set_editor_property("ward", ward)
    marker.set_editor_property("ward_relative_entry", relative)
    marker.set_editor_property("nav_exclusion", saved["SupplyVault_SafeNavExclusion"])
    marker.set_editor_property("projectile_panel", saved["SupplyVault_SafeProjectilePanel"])
    for label, actor in saved.items():
        if isinstance(actor, (u.PlayerStart, u.DirectionalLight, u.SkyLight, u.PostProcessVolume,
                              u.RecastNavMesh)) or "holding" in label.lower():
            assert actors.destroy_actor(actor)
    assert actors.destroy_actor(saved["SupplyVault_NavBounds"])
    assert levels.save_current_level()


def verify(destination):
    assert levels.load_level(destination)
    saved = index()
    assert settings().get_editor_property("default_game_mode") is None
    if "SupplyVault_NavBounds" in saved:
        assert actors.destroy_actor(saved["SupplyVault_NavBounds"])
        for a in saved.values():
            if isinstance(a, u.RecastNavMesh):
                assert actors.destroy_actor(a)
        assert levels.save_current_level()
        assert levels.load_level(destination)
        saved = index()
    assert not any(isinstance(a, (u.PlayerStart, u.NavMeshBoundsVolume)) for a in saved.values())
    u.log(f"GS57 recast={sum(isinstance(a, u.RecastNavMesh) for a in saved.values())}")
    marker, = [a for a in saved.values() if isinstance(a, u.GirlSaviorPassageMarker)]
    assert marker.get_editor_property("ward") == saved["SupplyVault_SafePocket"]
    assert marker.get_editor_property("nav_exclusion") == saved["SupplyVault_SafeNavExclusion"]
    assert marker.get_editor_property("projectile_panel") == saved["SupplyVault_SafeProjectilePanel"]
    assert marker.get_editor_property("ward_relative_entry").translation == V(0, 0, -5)
    assert saved["SupplyVault_Encounter"].get_editor_property("expedition_route") == saved["SupplyVault_Route"]
    u.log(f"GS57 verified {destination} actors={len(saved)} marker={marker.get_actor_location()}")


for campaign, template in (("Gathering", "ResourceGatheringGenerated"), ("Liora", "RescueLioraGenerated")):
    target = "/Game/Maps/Passages/" + campaign + "Shell"
    if not assets.does_asset_exist(target):
        build(target, template)
    verify(target)

assert levels.load_level("/Game/Maps/SeamlessWorld")
nav, = [a for a in index().values() if isinstance(a, u.NavMeshBoundsVolume)]
extent = nav.get_actor_bounds(False)[1]
if extent.x < 53000:
    scale = nav.get_actor_scale3d()
    nav.set_actor_location(V(44500, 245, 40), False, True)
    nav.set_actor_scale3d(V(scale.x * 54000 / extent.x, scale.y * 48000 / extent.y, scale.z))
    assert levels.save_current_level()
for path in ("Camp/BP_CampPlayerController", "Core/BP_PlayerController", "Combat/BP_CombatCharacter", "Characters/BP_Character"):
    default = u.get_default_object(assets.load_blueprint_class("/Game/Blueprints/" + path))
    for prop in (("gameplay_mapping_context", "expedition_weapon_mapping_context", "weapon_slot_actions",
                  "expedition_interaction_mapping_context", "expedition_interaction_action",
                  "expedition_bag_action", "expedition_upgrades_action") if "Controller" in path else ("combat_vitals", "torch_settings")):
        u.log(f"GS57 {path} {prop} {default.get_editor_property(prop)}")
