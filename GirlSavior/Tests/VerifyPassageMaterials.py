"""Run via the Unreal Python commandlet. Saving requires an explicit authoring flag."""
import unreal as ue

author = "AuthorPassageUsage" in ue.SystemLibrary.get_command_line()
for path in ("/Game/Art/Materials/Camp/M_CampStone", "/Game/Art/Materials/Combat/M_CombatEnemySurface"):
    material = ue.load_asset(path)
    assert isinstance(material, ue.Material), path
    if author and not material.get_editor_property("used_with_nanite"):
        material.set_editor_property("used_with_nanite", True)
        ue.MaterialEditingLibrary.recompile_material(material)
        assert ue.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False), path
    assert material.get_editor_property("used_with_nanite"), path
    ue.log("PASSAGE61 Nanite usage verified " + path)
