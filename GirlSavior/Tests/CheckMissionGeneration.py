"""Read the saved generation recipes in an isolated Unreal editor."""
import json
from pathlib import Path
import unreal as ue

ROOT = "/Game/Data/DataAssets/Expeditions/"
FIELDS = ("table_settings", "replay_settings", "mission_id", "objective_id", "profile", "region_id",
          "required_weapon_encounter_ids", "revision", "use_finite_encounters", "standard",
          "destination_map", "templates", "variants")
SHELLS = {"Rescue.Ida": "Ida", "Rescue.Saira": "Saira", "Rescue.Liora": "Liora", "Hunt.Stonebreaker": "Hunt", "Reconnaissance.Borderland": "Recon",
          "ResourceGathering.Weapon": "Gathering", "ResourceGathering.Borderland": "Borderland",
          "WeaponSearch.Shotgun": "Vault", "WeaponSearch.AssaultRifle": "Guardroom"}
evidence = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / "Saved/ExpeditionRefactorEvidence"


def value(item):
    if isinstance(item, ue.Object):
        return item.get_path_name()
    if isinstance(item, ue.Array):
        return [value(v) for v in item]
    if hasattr(item, "export_text"):
        return item.export_text()
    return str(item)


def snapshot():

    result = {}
    for card in ue.load_asset(ROOT + "DA_ExpeditionCatalog").get_editor_property("expeditions"):
        mission = str(card.get_editor_property("mission_id"))
        recipe = card.get_editor_property("launch_policy").generation
        assert recipe and mission in SHELLS, mission
        row = {k: value(recipe.get_editor_property(k)) for k in FIELDS}
        assert row["mission_id"] == mission
        row["card"] = card.get_path_name()
        row["asset"] = recipe.get_path_name()
        result[mission] = row
        ue.log(f"MISSION {mission} {row['asset']} templates={len(row['templates'])} variants={len(row['variants'])}")
    assert len(result) == len(SHELLS)
    file = evidence / "EmbeddedRecipes.json"
    evidence.mkdir(parents=True, exist_ok=True)
    file.write_text(json.dumps(result, indent=2, ensure_ascii=False), encoding="utf-8")
    if (evidence / "LegacyRecipes.json").exists():
        old = json.loads((evidence / "LegacyRecipes.json").read_text(encoding="utf-8"))
        for mission, row in result.items():
            assert row["asset"] == row["card"] + ":Generation", row["asset"]
            if mission in ("Rescue.Ida", "Rescue.Saira"):
                assert row["objective_id"] == mission.split(".")[1] and row["region_id"] == "Abyss.Start"
                continue
            for field in FIELDS:
                assert old[mission][field] == row[field], (mission, field)
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    for mission, row in result.items():
        for package in (row["destination_map"].split(".")[0], "/Game/Maps/Passages/" + SHELLS[mission] + "Shell"):
            assert levels.load_level(package), package
            route, = [a for a in actors.get_all_level_actors() if isinstance(a, ue.GirlSaviorExpeditionRoute)]
            assert str(route.get_editor_property("mission_id")) == mission
            assert route.get_editor_property("generated_mission").get_path_name() == row["card"]
            ue.log("MISSION BINDING " + package)
    ue.log("MISSION DATA PASS")


snapshot()
