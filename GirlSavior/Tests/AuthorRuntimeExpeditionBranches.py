"""Append dedicated runtime roles to the live catalogs. Previously serialized rows stay unchanged."""
import sys
from pathlib import Path

import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuthorRuntimeExpeditionReturns as returns


def ensure_settings(owner, catalog):
    # Seed new profiles once. Retain the designer's edits on subsequent catalog runs.
    defaults = {
        "Rescue.Liora": (16, 50, 12, 33, 2, 55, 1),
        "Hunt.Stonebreaker": (15, 46, 12, 31, 0, 0, 1),
        "Reconnaissance.Borderland": (13, 38, 10, 28, 0, 0, 1),
        "ResourceGathering.Weapon": (14, 33, 10, 23, 1, 45, 2),
        "ResourceGathering.Borderland": (14, 33, 10, 23, 2, 60, 2),
        "WeaponSearch.Shotgun": (13, 42, 10, 27, 0, 0, 1),
        "WeaponSearch.AssaultRifle": (13, 42, 10, 27, 0, 0, 1),
    }
    mission = str(catalog.mission_id)
    profiles = {"table_settings": defaults[mission]}
    if mission.startswith("WeaponSearch."):
        profiles["replay_settings"] = (13, 33, 10, 23, 0, 0, 2)
    changed = False
    for name, values in profiles.items():
        row = catalog.get_editor_property(name)
        if row.maximum_rooms == 0:
            assert returns.MODE == "Save", (mission, name)
            keys = ("minimum_rooms", "maximum_rooms", "minimum_path", "maximum_path",
                    "extra_leg_pairs", "risk_spur_percent", "supply_limit")
            for key, value in zip(keys, values):
                row.set_editor_property(key, value)
            row.set_editor_property("allow_floor", True)
            row.set_editor_property("allow_transit_puzzle", True)
            owner.modify()
            catalog.modify()
            catalog.set_editor_property(name, row)
            changed = True
        assert 1 <= row.minimum_rooms <= row.maximum_rooms <= 50
        assert 1 <= row.minimum_path <= row.maximum_path <= 50
    return changed


def prepare(owner, catalog, rescue):
    variants = list(catalog.variants)
    original_count = len(variants)
    original_digest = returns.row_digest(variants)
    for role, names in [
        ("SpurHost", ["Junction"]),
        ("Rest", ["MediumStraight"]),
        ("BetrayingFloor", ["MediumStraight"]),
        ("ThreeChests", ["End"]),
        ("MagicMirrors", ["End"]),
        ("SpurElite", ["End"]),
        ("SpurMiniBoss", ["End"]),
        ("Connector", ["SmallStraight", "SmallTurn"]),
    ]:
        key = "Runtime." + role
        row = ue.GirlSaviorExpeditionAssemblyVariant(
            variant_id=key, family_id=key, type=ue.GirlSaviorExpeditionRoomContentType.QUIET,
            allowed_slot_roles=[role], template_ids=["Rescue.Room." + name for name in names],
            room_capacity=0, approach_capacity=0)
        if role == "BetrayingFloor":
            row.type = ue.GirlSaviorExpeditionRoomContentType.TRAP
            row.contains_trap = True
            row.has_safe_trap_bypass = True
        returns.append_missing(variants, "variant_id", row, [])
    for role in ("Supplies", "ThreeChests", "MagicMirrors"):
        key = "Runtime.Transit." + role
        row = ue.GirlSaviorExpeditionAssemblyVariant(
            variant_id=key, family_id=key, type=ue.GirlSaviorExpeditionRoomContentType.QUIET,
            allowed_slot_roles=[role], template_ids=["Rescue.Room.Straight", "Rescue.Room.Turn"],
            room_capacity=0, approach_capacity=0)
        returns.append_missing(variants, "variant_id", row, [])
    for tier in ("I", "III"):
        source = next(v for v in rescue.variants if str(v.variant_id) == "Rescue.Liora.Variant.MusicalPlates" + tier)
        row = source.copy()
        row.variant_id = "Runtime.MusicalPlates" + tier
        row.allowed_slot_roles = ["SpurPuzzle"]
        row.template_ids = ["Rescue.Room.End"]
        row.allowed_yaw_quarter_turns = [0, 1, 2, 3]
        returns.append_missing(variants, "variant_id", row, [])
    # Keep historical 24 m placements readable. New routes use compact non-combat rooms.
    compact = {"QuietPassage": "MediumStraight", "SpurHost": "MediumJunction", "Supplies": "MediumStraight"}
    if str(catalog.mission_id) == "Hunt.Stonebreaker":
        compact["QuietApproach"] = "MediumStraight"
    for role, module in compact.items():
        key = "Runtime.Compact." + role
        row = ue.GirlSaviorExpeditionAssemblyVariant(
            variant_id=key, family_id=key, type=ue.GirlSaviorExpeditionRoomContentType.QUIET,
            allowed_slot_roles=[role], template_ids=["Rescue.Room." + module],
            room_capacity=0, approach_capacity=0)
        returns.append_missing(variants, "variant_id", row, [])
    if catalog == rescue:
        # Free halls can use any known recipe. Only the two lesson follow-ups require a specialist.
        row = next(v for v in variants if str(v.variant_id) == "Finite37.Rescue.Liora.Variant.RepeatShooter").copy()
        row.variant_id = "Runtime.Combat.Liora"
        row.allowed_slot_roles = ["Passage"]
        row.template_ids = ["Rescue.Room.Straight", "Rescue.Room.Turn"]
        returns.append_missing(variants, "variant_id", row, [])
    # Use the same validated musical-plate layout as the compact Liora pocket.
    templates = list(catalog.templates)
    added = []
    end = next(t for t in rescue.templates if str(t.template_id) == "Rescue.Room.MediumEnd").copy()
    end.region_id = catalog.region_id
    returns.append_missing(templates, "template_id", end, added)
    if added:
        owner.modify()
        catalog.modify()
        catalog.set_editor_property("templates", templates)
    for tier in ("I", "III"):
        row = next(v for v in variants if str(v.variant_id) == "Runtime.MusicalPlates" + tier).copy()
        row.variant_id = "Runtime.Compact.MusicalPlates" + tier
        row.template_ids = [end.template_id]
        returns.append_missing(variants, "variant_id", row, [])
    changed = bool(added) or returns.row_digest(variants) != original_digest
    if changed:
        assert returns.MODE == "Save", owner.get_name()
        owner.modify()
        catalog.modify()
        catalog.set_editor_property("variants", variants)
    errors = list(catalog.get_assembly_validation_errors())
    assert not errors, (catalog.get_name(), errors)
    assert returns.row_digest(list(catalog.variants)[:original_count]) == original_digest
    return ensure_settings(owner, catalog) or changed


def ensure_navigation(card):
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    path = card.destination_map.get_path_name().split(".")[0]
    assert levels.load_level(path), path
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    nav, = [actor for actor in actors if isinstance(actor, ue.NavMeshBoundsVolume)]
    center, extent = nav.get_actor_bounds(False)
    left, right = min(center.x - extent.x, -16600), max(center.x + extent.x, 90400)
    bottom, top = min(center.y - extent.y, -23400), max(center.y + extent.y, 24400)
    if right - left <= 2 * extent.x + 1 and top - bottom <= 2 * extent.y + 1:
        return
    assert returns.MODE == "Save", path
    nav.modify()
    loc, scale = nav.get_actor_location(), nav.get_actor_scale3d()
    nav.set_actor_location(ue.Vector((left + right) / 2, (bottom + top) / 2, loc.z), False, True)
    nav.set_actor_scale3d(ue.Vector(scale.x * (right - left) / (2 * extent.x),
                                   scale.y * (top - bottom) / (2 * extent.y), scale.z))
    assert levels.save_current_level(), path


def run():
    assert returns.MODE in ("Save", "Verify")
    missions = returns.load_generated_missions()
    _, rescue = missions["Rescue.Liora"]
    pending = [owner for owner, recipe in missions.values() if prepare(owner, recipe, rescue)]
    for owner in pending:
        assert returns.ASSETS.save_loaded_asset(owner, False), owner.get_path_name()
    for _, recipe in missions.values():
        ensure_navigation(recipe)
    ue.log(f"MAZE_{returns.MODE}_OK catalogs={len(missions)} saved={len(pending)}")


if __name__ == "__main__":
    run()
