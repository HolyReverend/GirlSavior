"""Create missing musical finishes once. Verify the saved parent chains on every run."""
import unreal as ue

assets = ue.EditorAssetLibrary
graph = ue.MaterialEditingLibrary
folder = "/Game/Art/Materials/Expeditions/Puzzles"
write = "-WriteMusicalMaterials52" in ue.SystemLibrary.get_command_line()
for name, parent_path in (
    ("MI_MusicalPlatesSurface", folder + "/M_AbyssPuzzleSurface"),
    ("MI_MusicalPlatesCue", "/Game/Art/Materials/Expeditions/M_ExpeditionHearthWard"),
):
    path = folder + "/" + name
    parent = assets.load_asset(parent_path)
    assert isinstance(parent, ue.Material), parent_path
    if not assets.does_asset_exist(path):
        assert write, path
        instance = ue.AssetToolsHelpers.get_asset_tools().create_asset(
            name, folder, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
        graph.set_material_instance_parent(instance, parent)
        assert assets.save_loaded_asset(instance, False), path
    instance = assets.load_asset(path)
    assert isinstance(instance, ue.MaterialInstanceConstant), path
    assert instance.get_editor_property("parent") == parent, path
    if name.endswith("Cue"):
        assert parent.get_editor_property("used_with_instanced_static_meshes")
        assert "Tint" in [str(v) for v in graph.get_vector_parameter_names(parent)]
    else:
        assert "FinishSeed" in [str(v) for v in graph.get_scalar_parameter_names(parent)]
    ue.log(f"GS52_FINISH_OK {path} parent={parent_path}")
ue.log("GS52_MATERIALS_VERIFIED")
