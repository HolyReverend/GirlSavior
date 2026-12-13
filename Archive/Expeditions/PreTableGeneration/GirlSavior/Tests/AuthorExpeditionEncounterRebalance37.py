"""Author finite encounter content in UE with GS37_MODE=Catalogs, Activate or Verify."""

import json
import os
from pathlib import Path
import sys

import unreal as ue

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

from AuthorExpeditionRoomFormation36 import ASSEMBLY, DATA, SHELLS, STEMS, set_props, verify_saved_rows
from AuthorSharedRouteVariety33 import authored_file_hash


ASSETS = ue.EditorAssetLibrary
WAVES = "/Game/Data/DataAssets/Combat/"
SUFFIX = "EncounterRebalance"
REFERENCE = "generated_encounter_rebalance_assembly_catalog"
PACING_SUFFIX = SUFFIX + "Pacing"
PACING_REFERENCE = "generated_encounter_rebalance_pacing_assembly_catalog"
STARTING_GATHERING_STEM = "ResourceGathering"
WEAPON_STEMS = {"SupplyVault", "AbandonedGuardroom"}
PILOT_STEM = "RescueLiora"
PACING_STEMS = (STARTING_GATHERING_STEM, PILOT_STEM)
FINITE_ROLES = {
    "Approach", "HuntApproach", "Passage", "RepeatCharger", "RepeatShooter", "Risk", "Traverse", "Travel", "Variable",
}
REST_ROLES = {"EarlyExit", "Fork", "Merge", "QuietApproach", "SmallTransition"}


def load_asset(path):
    asset = ASSETS.load_asset(path)
    assert asset, path
    return asset


def duplicate(source, path):
    asset = load_asset(path) if ASSETS.does_asset_exist(path) else ASSETS.duplicate_asset(source.get_path_name(), path)
    assert asset, path
    return asset


def encounter_pool(mode, weapon=False):
    enum = ue.GirlSaviorEnemyRole
    if weapon:
        roster = [[enum.PURSUER] * size for size in (3, 4)]
        profile_path = WAVES + "DA_WaveProfile_FiniteWeaponEncounter"
    else:
        roster = [[enum.PURSUER] * (size - len(specialists)) + specialists for size in range(3, 7)
                  for specialists in ([], [enum.SHOOTER], [enum.CHARGER], [enum.SHOOTER, enum.CHARGER])]
        profile_path = WAVES + "DA_WaveProfile_FiniteExpeditionEncounter"
    if mode == "Catalogs":
        profile = duplicate(load_asset(WAVES + "DA_WaveProfile_Pursuer"), profile_path)
        profile.modify()
        set_props(profile, target_count=max(map(len, roster)), refill_threshold=0, interval=1.0,
                  has_introduction=False, accelerate_empty_frame=False,
                  recipes=[ue.GirlSaviorWaveRecipe(roles=roles) for roles in roster])
        assert ASSETS.save_loaded_asset(profile, False)
    else:
        profile = load_asset(profile_path)
    assert [list(recipe.roles) for recipe in profile.recipes] == roster
    return profile


def approach_after_rest(shape, slot_id, by_id):
    preceding = []
    for path in (shape.primary_path, shape.alternate_path):
        path_ids = list(map(str, path))
        if slot_id in path_ids and (index := path_ids.index(slot_id)) > 0:
            preceding.append(str(by_id[path_ids[index - 1]].role_id))
    return bool(preceding) and all(role in REST_ROLES for role in preceding)


def set_finite_variant(row, key, profile):
    set_props(row, variant_id=key, family_id=key, wave_mode=ue.GirlSaviorExpeditionWaveMode.ORDINARY,
              type=ue.GirlSaviorExpeditionRoomContentType.ORDINARY, wave_profile=profile, finite_encounter=True,
              pursuing_threat_ids=[], room_capacity=8, approach_capacity=6, usable_approaches=2,
              minimum_usable_approaches=2, closed_gate_approaches=1, tier=1)


def eligible_halls(shape, variants, large_templates, grid_step, weapon):
    by_id = {str(slot.slot_id): slot for slot in shape.slots}
    path = [str(room) for room in shape.primary_path if str(by_id[str(room)].role_id) != "SmallTransition"]
    late_rooms = set(path[-5:-2])
    halls = {}
    for slot_id, slot in by_id.items():
        role = str(slot.role_id)
        if (role not in FINITE_ROLES or str(slot.objective_id) != "None" or str(slot.teaching_threat_id) != "None"
                or slot_id == str(shape.optional_supply_room_id) or slot_id == str(shape.pocket_slot_id)
                or slot.requires_blocking_puzzle or slot.maximum_footprint.x * grid_step != 2400
                or slot.maximum_footprint.y * grid_step != 2400):
            continue
        previous = variants.get(str(slot.required_variant_id))
        if previous and (previous.puzzle_role != ue.GirlSaviorExpeditionPuzzleRole.NONE
                         or not set(map(str, previous.template_ids)) <= large_templates
                         or previous.mission_target or previous.boss):
            continue
        if sum(slot_id in (str(link.first_slot_id), str(link.second_slot_id)) for link in shape.links) > 3:
            continue
        repeat_lesson = role in ("RepeatShooter", "RepeatCharger")
        late_fight = slot.late_stage or (not repeat_lesson and slot_id in late_rooms)
        reinforced = (not weapon and (late_fight or slot.risk_branch)
                      and approach_after_rest(shape, slot_id, by_id))
        halls[slot_id] = reinforced
    return halls


def compile_catalog(source, profile, weapon):
    originals = {str(row.variant_id): row for row in source.variants}
    large_templates = {
        str(row.template_id) for row in source.templates
        if row.footprint_in_grid_steps.x * source.standard.grid_step_cm == 2400
        and row.footprint_in_grid_steps.y * source.standard.grid_step_cm == 2400
    }
    active_halls = {}
    core_halls = {}
    for shape in source.shapes:
        if not shape.allow_new_departures:
            continue
        halls = eligible_halls(shape, originals, large_templates, source.standard.grid_step_cm, weapon)
        assert halls, (source.get_path_name(), str(shape.shape_id), "no free combat hall")
        active_halls[str(shape.shape_id)] = halls
        core = str(shape.core_shape_id)
        if core != "None" and core in core_halls:
            assert set(core_halls[core]) == set(halls), (source.get_path_name(), core, "different finite slots")
            halls = {key: value and core_halls[core][key] for key, value in halls.items()}
        if core != "None":
            core_halls[core] = halls

    def finite_variant_id(previous, role, templates, variants):
        base_id = str(previous.variant_id) if previous else role
        key = "Finite37." + base_id
        if key not in variants:
            row = previous.copy() if previous else ue.GirlSaviorExpeditionAssemblyVariant(
                allowed_slot_roles=[role], template_ids=sorted(templates))
            set_finite_variant(row, key, profile)
            variants[key] = row
        return key

    variants = dict(originals)
    shapes = []
    for original in source.shapes:
        shape = original.copy()
        core = str(shape.core_shape_id)
        halls = core_halls.get(core) if str(shape.shape_id) in active_halls and core != "None" else (
            core_halls.get(str(shape.shape_id)) or active_halls.get(str(shape.shape_id), {}))
        rows = [slot.copy() for slot in shape.slots]
        for slot in rows:
            key = str(slot.slot_id)
            if key not in halls:
                continue
            previous = originals.get(str(slot.required_variant_id))
            variant_id = finite_variant_id(previous, str(slot.role_id), large_templates, variants)
            set_props(slot, finite_encounter=True, reinforced_encounter=halls[key], required_variant_id=variant_id)
        set_props(shape, slots=rows)
        shapes.append(shape)
    return shapes, list(variants.values()), active_halls


def compile_pacing_catalog(source, stem, profile):
    variants = {str(row.variant_id): row for row in source.variants}
    templates = {str(row.template_id): row for row in source.templates}
    grid_step = source.standard.grid_step_cm
    shapes = []
    changed = {}
    for original in source.shapes:
        shape = original.copy()
        slots = [slot.copy() for slot in shape.slots]
        finite_slots = {str(slot.slot_id): slot for slot in slots if slot.finite_encounter}
        if not finite_slots:
            assert not shape.allow_new_departures, shape.shape_id
            shapes.append(shape)
            continue
        if stem == PILOT_STEM:
            slot = finite_slots["Rescue.Liora.RiskShooter"]
            assert slot.reinforced_encounter and finite_slots["Rescue.Liora.RiskCharger"].reinforced_encounter
            set_props(slot, reinforced_encounter=False)
        else:
            slot, = [slot for slot in slots if str(slot.slot_id) == "ResourceGathering.Generated.ApproachPassage"]
            assert str(slot.role_id) == "ApproachPassage" and not slot.finite_encounter
            assert str(slot.objective_id) == str(slot.teaching_threat_id) == "None" and not slot.requires_blocking_puzzle
            assert slot.maximum_footprint.x * grid_step == slot.maximum_footprint.y * grid_step == 2400
            assert sum(slot.slot_id in (link.first_slot_id, link.second_slot_id) for link in shape.links) == 2
            previous = variants[str(slot.required_variant_id)]
            assert previous.puzzle_role == ue.GirlSaviorExpeditionPuzzleRole.NONE and previous.template_ids
            for template_id in previous.template_ids:
                footprint = templates[str(template_id)].footprint_in_grid_steps
                assert footprint.x * grid_step == footprint.y * grid_step == 2400
            key = "Finite37." + str(previous.variant_id)
            if key not in variants:
                row = previous.copy()
                set_finite_variant(row, key, profile)
                variants[key] = row
            set_props(slot, finite_encounter=True, reinforced_encounter=False, required_variant_id=key)
        set_props(shape, slots=slots)
        changed[str(shape.shape_id)] = str(slot.slot_id)
        shapes.append(shape)
    assert changed, source.get_path_name()
    return shapes, list(variants.values()), changed


def wire_pacing_shell(mode, stem, definition, source, catalog):
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    shell_path = SHELLS + stem + "Generated"
    assert levels.load_level(shell_path), shell_path
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    route, = [actor for actor in actors if isinstance(actor, ue.GirlSaviorExpeditionRoute)]
    assert route.get_editor_property(REFERENCE) == source, (shell_path, REFERENCE)
    if mode == "Activate":
        route.modify()
        set_props(route, **{PACING_REFERENCE: catalog})
        assert levels.save_current_level(), shell_path
        policy = definition.launch_policy
        assert policy.assembly_catalog in (source, catalog), definition.get_path_name()
        definition.modify()
        set_props(policy, assembly_catalog=catalog)
        set_props(definition, launch_policy=policy)
        assert ASSETS.save_loaded_asset(definition, False), definition.get_path_name()
    assert route.get_editor_property(PACING_REFERENCE) == catalog and definition.launch_policy.assembly_catalog == catalog


def author_pacing(mode, profile):
    report = {}
    for stem in PACING_STEMS:
        source = load_asset(ASSEMBLY + stem + SUFFIX)
        destination = ASSEMBLY + stem + PACING_SUFFIX
        shapes, variants, changed = compile_pacing_catalog(source, stem, profile)
        if mode == "Catalogs":
            catalog = duplicate(source, destination)
            catalog.modify()
            set_props(catalog, revision=source.revision + 1, shapes=shapes, variants=variants)
        else:
            catalog = load_asset(destination)
        assert catalog.use_finite_encounters and catalog.revision == source.revision + 1, destination
        errors = list(catalog.get_assembly_validation_errors())
        assert not errors, (destination, errors)
        verify_saved_rows(catalog, "shapes", shapes)
        verify_saved_rows(catalog, "variants", variants)
        verify_saved_rows(catalog, "templates", source.templates)
        definition = load_asset(DATA + "DA_Expedition_" + stem)
        fallback_map = definition.destination_map.get_path_name().split(".")[0]
        before = authored_file_hash(ue, fallback_map)
        if mode == "Catalogs":
            assert ASSETS.save_loaded_asset(catalog, False), destination
        else:
            wire_pacing_shell(mode, stem, definition, source, catalog)
        assert authored_file_hash(ue, fallback_map) == before, fallback_map
        report[stem] = {"catalog": catalog.get_path_name(), "previous_catalog": source.get_path_name(),
                        "fallback_sha256": before, "changed_halls": changed}
    return report


def wire_shell(mode, stem, definition, source, catalog):
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    shell_path = SHELLS + stem + "Generated"
    assert levels.load_level(shell_path), shell_path
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    route, = [actor for actor in actors if isinstance(actor, ue.GirlSaviorExpeditionRoute)]
    encounter, = [actor for actor in actors if isinstance(actor, ue.GirlSaviorCombatEncounter)]
    old_ref = "generated_medium_room_assembly_catalog" if stem == PILOT_STEM else "generated_room_formation_assembly_catalog"
    assert route.get_editor_property(old_ref) == source, (shell_path, old_ref)
    roles = ue.GirlSaviorEnemyRole
    wave_classes = {
        roles.PURSUER: "BP_EnemyPursuer",
        roles.SHOOTER: "BP_EnemyShooter",
        roles.CHARGER: "BP_EnemyCharger",
    }
    configured_classes = dict(encounter.get_editor_property("enemy_classes").items())
    if stem in PACING_STEMS:
        pacing = route.get_editor_property(PACING_REFERENCE)
        if pacing and definition.launch_policy.assembly_catalog == pacing:
            assert pacing.get_path_name().split(".")[0] == ASSEMBLY + stem + PACING_SUFFIX
            assert pacing.use_finite_encounters and pacing.revision == catalog.revision + 1
            assert route.get_editor_property(REFERENCE) == catalog, (shell_path, REFERENCE)
            assert encounter.wave_settings and all(configured_classes.get(role) for role in wave_classes), shell_path
            return
    if mode == "Activate":
        route.modify()
        set_props(route, **{REFERENCE: catalog})
        if stem in WEAPON_STEMS:
            encounter.modify()
            if not encounter.wave_settings:
                set_props(encounter, wave_settings=load_asset(WAVES + "DA_CombatWaveSettings"))
            for role, name in wave_classes.items():
                if not configured_classes.get(role):
                    configured_classes[role] = ASSETS.load_blueprint_class("/Game/Blueprints/Combat/" + name)
            set_props(encounter, enemy_classes=configured_classes)
        assert encounter.wave_settings and all(configured_classes.get(role) for role in wave_classes), shell_path
        assert levels.save_current_level(), shell_path
        policy = definition.launch_policy
        assert policy.assembly_catalog in (source, catalog), definition.get_path_name()
        definition.modify()
        set_props(policy, assembly_catalog=catalog)
        set_props(definition, launch_policy=policy)
        assert ASSETS.save_loaded_asset(definition, False), definition.get_path_name()
    assert route.get_editor_property(REFERENCE) == catalog and definition.launch_policy.assembly_catalog == catalog
    assert encounter.wave_settings and all(configured_classes.get(role) for role in wave_classes), shell_path


def main():
    mode = os.environ.get("GS37_MODE", "Verify")
    assert mode in ("Catalogs", "Activate", "Verify"), mode
    scope = os.environ.get("GS37_SCOPE", "Liora")
    assert scope in ("Liora", "Rollout", "All", "Pacing"), scope
    if scope == "Pacing":
        write_report(scope, mode, author_pacing(mode, encounter_pool("Verify")))
        return
    stems = ((PILOT_STEM,) if scope == "Liora" else tuple(STEMS.values()) if scope == "Rollout"
             else (PILOT_STEM, *STEMS.values()))
    report = {}
    profile = encounter_pool(mode)
    weapon_profile = encounter_pool(mode, weapon=True) if scope != "Liora" else None
    for stem in stems:
        source = load_asset(ASSEMBLY + stem + ("MediumRooms" if stem == PILOT_STEM else "RoomFormation"))
        destination = ASSEMBLY + stem + SUFFIX
        weapon = stem in WEAPON_STEMS
        shapes, variants, halls = compile_catalog(source, weapon_profile if weapon else profile, weapon)
        if mode == "Catalogs":
            catalog = duplicate(source, destination)
            catalog.modify()
            set_props(catalog, use_finite_encounters=True, revision=source.revision + 1, shapes=shapes, variants=variants)
        else:
            catalog = load_asset(destination)
        assert catalog.use_finite_encounters and catalog.revision == source.revision + 1, destination
        errors = list(catalog.get_assembly_validation_errors())
        assert not errors, (destination, errors)
        verify_saved_rows(catalog, "shapes", shapes)
        verify_saved_rows(catalog, "variants", variants)
        verify_saved_rows(catalog, "templates", source.templates)
        definition = load_asset(DATA + "DA_Expedition_" + stem)
        fallback_map = definition.destination_map.get_path_name().split(".")[0]
        before = authored_file_hash(ue, fallback_map)
        if mode == "Catalogs":
            assert ASSETS.save_loaded_asset(catalog, False), destination
        else:
            wire_shell(mode, stem, definition, source, catalog)
        assert authored_file_hash(ue, fallback_map) == before, fallback_map
        report[stem] = {"catalog": catalog.get_path_name(), "fallback_sha256": before, "finite_halls": halls}
    write_report(scope, mode, report)


def write_report(scope, mode, report):
    output = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "ExpeditionEncounterRebalance/37"
    output.mkdir(parents=True, exist_ok=True)
    (output / f"{scope}-{mode}.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    ue.log(f"GS37_{scope.upper()}_{mode.upper()}_OK")


main()
