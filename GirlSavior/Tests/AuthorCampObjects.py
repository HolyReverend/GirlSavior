"""Migrate only the streamed Camp. Keep the historical standalone map usable."""
import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
tools = ue.AssetToolsHelpers.get_asset_tools()
folder = "/Game/Art/Materials/Expeditions/Campfire"
for suffix in ("Hearth", "Flame"):
    name = "MI_Camp" + suffix
    parent = ue.load_asset(folder + "/M_Abyss" + suffix)
    assert parent
    if not assets.does_asset_exist(folder + "/" + name):
        mi = tools.create_asset(name, folder, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
        ue.MaterialEditingLibrary.set_material_instance_parent(mi, parent)
        assert assets.save_loaded_asset(mi, only_if_is_dirty=False)
    assert ue.load_asset(folder + "/" + name).get_editor_property("parent") == parent

# Reuse the platform's height mask with the existing timber and cloth finish channels.
sail_path = "/Game/Art/Materials/Camp/MI_CampSail"
masonry = ue.load_asset("/Game/Art/Materials/Camp/M_CampMasonry")
if not assets.does_asset_exist(sail_path):
    sail = tools.create_asset("MI_CampSail", "/Game/Art/Materials/Camp",
                              ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
    ue.MaterialEditingLibrary.set_material_instance_parent(sail, masonry)
    assert assets.save_loaded_asset(sail, only_if_is_dirty=False)
assert ue.load_asset(sail_path).get_editor_property("parent") == masonry

assert levels.load_level("/Game/Maps/SeamlessCamp")
camp = {a.get_actor_label(): a for a in actors.get_all_level_actors()}
table = camp["ExpeditionTable"]
site = camp["LivingShelterSite"]
assert table.get_editor_property("living_shelter_site") == site
for actor, key in ((table, "survey_details"), (site, "built_pieces")):
    actor.set_editor_property(key, [])
table.set_editor_property("construction_sign", None)
site.set_editor_property("site_sign", None)
for name in ("ExpeditionTable", "LivingShelterSite", "Workshop Upgrade Station",
             "Campfire Upgrade Station", "Campfire_EmberLight"):
    actor = camp[name]
    tags = list(actor.get_editor_property("tags"))
    if "CampObjectsV1" not in [str(tag) for tag in tags]:
        actor.set_editor_property("tags", tags + ["CampObjectsV1"])
for label, actor in camp.items():
    if ((label.startswith(("Table_", "Campfire_", "Workshop_", "Shelter_")) and
         isinstance(actor, ue.StaticMeshActor)) or
            label in {"Sign_Table", "Sign_Campfire", "Sign_Workshop", "Sign_Shelter"}):
        assert actors.destroy_actor(actor)
# Short, shadowless bounce on the working side. The central fire remains the only shadow source.
for label, position, lumens in (("Camp.ChestBounce", (-495,-430,182), 115),
                                ("Camp.BenchBounce", (-648,397,242), 235),
                                ("Camp.SailBounce", (370,-450,274), 205)):
    actor = camp.get(label) or actors.spawn_actor_from_class(ue.PointLight, ue.Vector(*position))
    actor.set_actor_label(label)
    light = actor.get_component_by_class(ue.PointLightComponent)
    light.set_mobility(ue.ComponentMobility.MOVABLE)
    actor.set_actor_location(ue.Vector(*position), False, True)
    light.set_editor_property("intensity_units", ue.LightUnits.LUMENS)
    light.set_editor_property("intensity", lumens)
    light.set_editor_property("attenuation_radius", 405)
    light.set_editor_property("light_color", ue.Color(r=255, g=187, b=128, a=255))
    light.set_editor_property("source_radius", 48)
    light.set_editor_property("cast_shadows", False)
assert levels.save_current_level()
ue.log("CAMP74 migrated streamed landmarks")
