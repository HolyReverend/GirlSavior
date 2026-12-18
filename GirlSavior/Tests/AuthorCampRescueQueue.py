"""Author the next two rescue objectives using the existing generated rescue shell."""
import unreal as ue

ASSETS = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
ROOT = "/Game/Data/DataAssets/Expeditions/"

def clone(source, target):
    return ASSETS.load_asset(target) if ASSETS.does_asset_exist(target) else ASSETS.duplicate_asset(source, target)

def map_with_route(source, target, mission):
    world = clone(source, target)
    assert world and LEVELS.load_level(target), target
    for actor in ACTORS.get_all_level_actors():
        if isinstance(actor, ue.GirlSaviorExpeditionRoute):
            actor.set_editor_property("mission_id", mission)
            actor.set_editor_property("generated_mission", card)
            assert LEVELS.save_current_level(), target
            return ASSETS.load_asset(target)
    raise RuntimeError(f"No rescue route in {target}")

catalog = ASSETS.load_asset(ROOT + "DA_ExpeditionCatalog")
cards = list(catalog.get_editor_property("expeditions"))
for heroine, name in (("Ida", "\u0418\u0434\u044b"), ("Saira", "\u0421\u0430\u0439\u0440\u044b")):
    mission = f"Rescue.{heroine}"
    card = clone(ROOT + "DA_Expedition_RescueLiora", ROOT + f"DA_Expedition_Rescue{heroine}")
    assert card, mission
    policy = card.get_editor_property("launch_policy")
    recipe = policy.generation
    assert recipe and recipe.get_outer() == card, mission
    policy.set_editor_property("policy", ue.GirlSaviorExpeditionLaunchPolicy.GENERATED)
    policy.set_editor_property("teaching_room_ids", [])
    card.set_editor_property("launch_policy", policy)
    map_with_route("/Game/Maps/Passages/LioraShell", f"/Game/Maps/Passages/{heroine}Shell", mission)
    target = map_with_route("/Game/Maps/TestMaps/RescueLioraGenerated",
                            f"/Game/Maps/TestMaps/Rescue{heroine}Generated", mission)
    card.set_editor_property("mission_id", mission)
    card.set_editor_property("display_name", "\u0421\u043f\u0430\u0441\u0435\u043d\u0438\u0435 " + name)
    card.set_editor_property("rescued_heroine_id", heroine)
    card.set_editor_property("destination_map", target)
    recipe.set_editor_property("mission_id", mission)
    recipe.set_editor_property("objective_id", heroine)
    recipe.set_editor_property("region_id", "Abyss.Start")
    templates = list(recipe.get_editor_property("templates"))
    for module in templates:
        module.set_editor_property("region_id", "Abyss.Start")
    recipe.set_editor_property("templates", templates)
    recipe.set_editor_property("destination_map", target)
    assert ASSETS.save_loaded_asset(card, False)
    if card not in cards:
        cards.append(card)
catalog.set_editor_property("expeditions", cards)
assert ASSETS.save_loaded_asset(catalog, False)
ue.log_warning("Shared camp rescue objectives authored: Liora, Ida, Saira")
