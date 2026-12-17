"""Read the actual Camp catalog and generated source maps before authoring entrances."""
import unreal as u
import json
from pathlib import Path

camp = u.load_asset("/Game/Data/DataAssets/Camp/DA_CampPrototype")
catalog = u.load_asset("/Game/Data/DataAssets/Expeditions/DA_ExpeditionCatalog")
assert camp and catalog and camp.get_editor_property("expedition_catalog") == catalog
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
data = dict(camp=camp.get_path_name(), catalog=catalog.get_path_name(), missions=[], maps={})
for definition in catalog.get_editor_property("expeditions"):
    row = {}
    for prop in ("mission_id", "region_id", "mode", "display_name", "reward_weapon_id", "rescued_heroine_id", "rescue_objective_awards",
                 "launch_policy", "resource_gathering", "hunt", "reconnaissance"):
        value = definition.get_editor_property(prop)
        row[prop] = value.export_text() if hasattr(value, "export_text") else str(value)
    loot = definition.get_editor_property("combat_loot_profile")
    if loot:
        table = loot.get_editor_property("material_table")
        row["materials"] = [str(x) for x in u.DataTableFunctionLibrary.get_data_table_row_names(table)]
        row["material_table"] = table.get_path_name()
    data["missions"].append(row)
    u.log("GS60 mission " + row["mission_id"] + " " + row["region_id"] + " " + row["mode"])
for name in ("SeamlessCamp","TestMaps/ResourceGatheringBorderlandGenerated","TestMaps/HuntStonebreakerGenerated",
             "TestMaps/ReconnaissanceBorderlandGenerated","TestMaps/SupplyVaultGenerated","TestMaps/AbandonedGuardroomGenerated"):
    assert levels.load_level("/Game/Maps/" + name)
    data["maps"][name] = [[a.get_actor_label(),a.get_class().get_name(),str(a.get_actor_location())]
                          for a in actors.get_all_level_actors()]
target = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "Saved/Step60Evidence/Roster.json"
target.write_text(json.dumps(data, ensure_ascii=False, indent=2),encoding="utf-8")
u.log("GS60 verified catalog and maps")
