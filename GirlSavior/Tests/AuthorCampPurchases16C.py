"""Audit ordinary material sources and author or reopen the 16C Camp and training cache."""

import json
import os
from pathlib import Path

import unreal


ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
CAMP_MAP = "/Game/Maps/TestMaps/CampPrototype"
CAMP_DATA = "/Game/Data/DataAssets/Camp/DA_CampPrototype"
SUPPLY_MAP = "/Game/Maps/TestMaps/SupplyVault"
HUNT_MAP = "/Game/Maps/TestMaps/HuntStonebreaker"
MATERIAL_TABLE = "/Game/Data/DataTables/DT_UpgradeMaterials"
TRAINING_CACHE_ID = "SupplyVault.TrainingCache"
TRAINING_CACHE_PATH = "/Game/Data/DataAssets/Expeditions/Loot/DA_LootCache_SupplyVaultTraining"
STATIONS = (
    ("Campfire", "CAMPFIRE", "Camp.Campfire.Upgrades", (20, -50, 90)),
    ("Workshop", "WORKSHOP", "Camp.Workshop.Upgrades", (-550, 435, 90)),
)


def get(obj, name):
    return obj.get_editor_property(name)


def asset(path):
    result = ASSETS.load_asset(path)
    assert result, path
    return result


def open_level(path):
    assert LEVELS.load_level(path), path
    return ACTORS.get_all_level_actors()


def point(vector):
    return [round(vector.x, 2), round(vector.y, 2), round(vector.z, 2)]


def describe_actor(actor):
    location = actor.get_actor_location()
    center, extent = actor.get_actor_bounds(False)
    return dict(label=actor.get_actor_label(), cls=actor.get_class().get_name(),
                location=point(location), center=point(center), extent=point(extent))


def awards(values):
    return {str(get(row, "material_id")): get(row, "count") for row in values}


def describe_cache(actor):
    config = get(actor, "cache_definition")
    return dict(describe_actor(actor), id=str(get(actor, "cache_id")), room=str(get(actor, "required_room_id")),
                gated=get(actor, "requires_objective"), definition=config.get_path_name(),
                fixed=awards(get(config, "fixed_awards")),
                random=[str(value) for value in get(config, "random_material_pool")])


def audit():
    camp = asset(CAMP_DATA)
    catalog = get(camp, "expedition_catalog")
    missions = []
    for spec in get(catalog, "expeditions"):
        profile = get(spec, "combat_loot_profile")
        mission = dict(id=str(get(spec, "mission_id")), map=str(get(spec, "destination_map")),
                       profile=profile.get_path_name() if profile else None,
                       ordinary=str(get(profile, "ordinary_material_id")) if profile else None,
                       rescue_awards=awards(get(spec, "rescue_objective_awards")))
        if mission["id"] == "Hunt.Stonebreaker":
            hunt = get(spec, "hunt")
            mission["hunt_requires_rescue"] = str(get(hunt, "required_rescued_heroine_id"))
        missions.append(mission)

    maps = {}
    for path in (SUPPLY_MAP, HUNT_MAP, "/Game/Maps/TestMaps/RescueLiora",
                 "/Game/Maps/TestMaps/AbandonedGuardroom"):
        actors = open_level(path)
        route = next(actor for actor in actors if isinstance(actor, unreal.GirlSaviorExpeditionRoute))
        caches = [describe_cache(actor) for actor in get(route, "loot_caches")]
        maps[path] = dict(caches=caches)
        if path == SUPPLY_MAP:
            maps[path]["near_reward"] = [
                describe_actor(actor) for actor in actors if actor.get_actor_location().y >= 4250
                and actor.get_actor_location().y <= 6000
            ]
    camp_actors = [describe_actor(actor) for actor in open_level(CAMP_MAP)]
    return dict(missions=missions, maps=maps, camp=camp_actors,
                materials=[str(row) for row in unreal.DataTableFunctionLibrary.get_data_table_row_names(asset(MATERIAL_TABLE))])


def record(name, values):
    folder = Path(os.environ["GIRLSAVIOR_16C_OUTPUT"])
    folder.mkdir(parents=True, exist_ok=True)
    (folder / name).write_text(json.dumps(values, indent=2, ensure_ascii=False), encoding="utf-8")


def ensure_blueprint(path, parent, widget=False):
    if ASSETS.does_asset_exist(path):
        return asset(path)
    factory = unreal.WidgetBlueprintFactory() if widget else unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent.static_class())
    directory, name = path.rsplit("/", 1)
    blueprint = TOOLS.create_asset(name, directory, unreal.WidgetBlueprint if widget else unreal.Blueprint, factory)
    assert blueprint
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    assert ASSETS.save_loaded_asset(blueprint)
    return blueprint


def spawn(cls, label, coords, rotation=None):
    actor = ACTORS.spawn_actor_from_class(cls, unreal.Vector(*coords), rotation or unreal.Rotator())
    assert actor, label
    actor.set_actor_label(label)
    return actor


def award(material_id, count):
    result = unreal.GirlSaviorMaterialAward()
    result.set_editor_property("material_id", material_id)
    result.set_editor_property("count", count)
    return result


def offer(upgrade, weapon_id, price):
    result = unreal.GirlSaviorProgressionOffer()
    for field, value in (("upgrade", upgrade), ("weapon_id", weapon_id), ("required_hero_level", 2),
                         ("effect_multiplier", 1.05), ("cost", price)):
        result.set_editor_property(field, value)
    return result


def author_camp():
    camp = asset(CAMP_DATA)
    rules = get(camp, "progression_rules")
    rules.modify()
    rules.set_editor_property("purchase_material_table", asset(MATERIAL_TABLE))
    rules.set_editor_property("purchase_offers", [
        offer(unreal.GirlSaviorProgressionUpgrade.MAXIMUM_HEALTH, "None", [award("PracticeStone", 3)]),
        offer(unreal.GirlSaviorProgressionUpgrade.WEAPON_DAMAGE, "Pistol",
              [award("TwilightAlloyShard", 8), award("WatchmanFiringPin", 1)]),
    ])
    assert ASSETS.save_loaded_asset(rules)
    widget_path = "/Game/Blueprints/Camp/UI/WBP_CampUpgrade"
    ensure_blueprint(widget_path, unreal.GirlSaviorCampUpgradeWidget, widget=True)
    camp.modify()
    camp.set_editor_property("progression_widget_class", ASSETS.load_blueprint_class(widget_path))
    assert ASSETS.save_loaded_asset(camp)

    camp_actors = open_level(CAMP_MAP)
    for label, kind, interaction_id, coords in STATIONS:
        bp_path = f"/Game/Blueprints/Camp/BP_{label}UpgradeStation"
        bp = ensure_blueprint(bp_path, unreal.GirlSaviorCampUpgradeStation)
        station_class = ASSETS.load_blueprint_class(bp_path)
        station_type = getattr(unreal.GirlSaviorCampProgressionStation, kind)
        defaults = unreal.get_default_object(station_class)
        defaults.modify()
        defaults.set_editor_property("station", station_type)
        assert ASSETS.save_loaded_asset(bp)
        matching = [actor for actor in camp_actors if isinstance(actor, unreal.GirlSaviorCampUpgradeStation)
                    and str(get(actor, "interaction_id")) == interaction_id]
        assert len(matching) <= 1, interaction_id
        instance = matching[0] if matching else spawn(station_class, f"{label} Upgrade Station", coords)
        instance.modify()
        instance.set_editor_property("interaction_id", interaction_id)
        instance.set_editor_property("station", station_type)
    assert LEVELS.save_current_level()


def author_training_cache():
    actors = open_level(SUPPLY_MAP)
    route = next(actor for actor in actors if isinstance(actor, unreal.GirlSaviorExpeditionRoute))
    caches = list(get(route, "loot_caches"))
    assert any(str(get(cache, "cache_id")) == "SupplyVault.FinalCache" for cache in caches)
    existing = [cache for cache in caches if str(get(cache, "cache_id")) == TRAINING_CACHE_ID]
    assert len(existing) <= 1
    if existing:
        return
    if ASSETS.does_asset_exist(TRAINING_CACHE_PATH):
        definition = asset(TRAINING_CACHE_PATH)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.GirlSaviorLootCacheDefinition.static_class())
        directory, name = TRAINING_CACHE_PATH.rsplit("/", 1)
        definition = TOOLS.create_asset(name, directory, unreal.DataAsset, factory)
    assert definition
    definition.set_editor_property("display_name", "Тайник с тренировочными камнями")
    definition.set_editor_property("fixed_awards", [award("PracticeStone", 3)])
    definition.set_editor_property("random_material_pool", [])
    assert ASSETS.save_loaded_asset(definition)
    cls = ASSETS.load_blueprint_class("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache")
    cache = spawn(cls, "SupplyVault_TrainingCache", (-240, 5160, 0), unreal.Rotator(yaw=0))
    for field, value in (("cache_id", TRAINING_CACHE_ID), ("required_room_id", "Supply.Cache"),
                         ("requires_objective", True), ("cache_definition", definition)):
        cache.set_editor_property(field, value)
    route.set_editor_property("loot_caches", [*caches, cache])
    assert LEVELS.save_current_level()


def verify_authored():
    camp = asset(CAMP_DATA)
    rules = get(camp, "progression_rules")
    assert get(rules, "purchase_material_table") == asset(MATERIAL_TABLE)
    assert get(camp, "progression_widget_class").get_name() == "WBP_CampUpgrade_C"
    offers = [{
        "upgrade": str(get(value, "upgrade")), "weapon": str(get(value, "weapon_id")),
        "level": get(value, "required_hero_level"), "multiplier": get(value, "effect_multiplier"),
        "cost": awards(get(value, "cost")),
    } for value in get(rules, "purchase_offers")]
    assert [offer["cost"] for offer in offers] == [
        {"PracticeStone": 3}, {"TwilightAlloyShard": 8, "WatchmanFiringPin": 1}
    ]
    assert all(offer["level"] == 2 and abs(offer["multiplier"] - 1.05) < 0.0001 for offer in offers)
    stations = {}
    station_types = {}
    for instance in open_level(CAMP_MAP):
        if isinstance(instance, unreal.GirlSaviorCampUpgradeStation):
            interaction_id = str(get(instance, "interaction_id"))
            assert interaction_id not in stations
            station_types[interaction_id] = get(instance, "station")
            stations[interaction_id] = dict(describe_actor(instance), station=str(station_types[interaction_id]))
    for label, kind, interaction_id, coords in STATIONS:
        assert stations[interaction_id]["cls"] == f"BP_{label}UpgradeStation_C"
        expected = getattr(unreal.GirlSaviorCampProgressionStation, kind)
        assert station_types[interaction_id] == expected, (interaction_id, station_types[interaction_id], expected)
        assert stations[interaction_id]["location"] == list(coords)
    data = audit()
    supply = {cache["id"]: cache for cache in data["maps"][SUPPLY_MAP]["caches"]}
    assert supply[TRAINING_CACHE_ID]["fixed"] == {"PracticeStone": 3}
    assert supply[TRAINING_CACHE_ID]["gated"] and supply[TRAINING_CACHE_ID]["room"] == "Supply.Cache"
    assert len(supply["SupplyVault.FinalCache"]["random"]) == 9
    hunt = {cache["id"]: cache for cache in data["maps"][HUNT_MAP]["caches"]}
    assert hunt["Hunt.Stonebreaker.FinalCache"]["fixed"] == {"WatchmanFiringPin": 1}
    record("VerifiedContent.json", dict(offers=offers, stations=stations, supply=supply, hunt=hunt,
                                        missions=data["missions"]))
    unreal.log("GIRLSAVIOR_16C_SAVED_CONTENT_VERIFIED")


mode = os.environ.get("GIRLSAVIOR_16C_MODE", "audit")
if mode == "audit":
    data = audit()
    record("SavedContent.json", data)
    assert {"PracticeStone", "TwilightAlloyShard", "WatchmanFiringPin"} <= set(data["materials"])
    unreal.log("GIRLSAVIOR_16C_SAVED_CONTENT_AUDITED")
elif mode == "author":
    data = audit()
    assert all(mission["ordinary"] != "PracticeStone" and "PracticeStone" not in mission["rescue_awards"]
               for mission in data["missions"])
    assert all("PracticeStone" not in cache["fixed"] or cache["id"] == TRAINING_CACHE_ID
               for route in data["maps"].values() for cache in route["caches"])
    author_training_cache()
    author_camp()
    verify_authored()
elif mode == "readback":
    verify_authored()
else:
    raise ValueError(f"Unknown 16C mode {mode}")
