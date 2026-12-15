"""Check actual saved controls, defaults and material overrides without saving a level."""
import unreal as ue

assets = ue.EditorAssetLibrary
folder = "/Game/Art/Materials/Expeditions/Puzzles/"
cue = assets.load_asset(folder + "MI_MusicalPlatesCue")
surface = assets.load_asset(folder + "MI_MusicalPlatesSurface")
assert isinstance(cue, ue.MaterialInstanceConstant) and isinstance(surface, ue.MaterialInstanceConstant)
blueprint = assets.load_blueprint_class("/Game/Blueprints/Expeditions/Puzzles/BP_Puzzle_MusicalPlates")
levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
assert levels.load_level("/Game/Maps/TestMaps/RescueLioraPuzzleSide")
puzzle, = [a for a in actors.get_all_level_actors() if isinstance(a, ue.GirlSaviorMusicalPlates)]
assert puzzle.get_class() == blueprint and len(puzzle.plates) == 4
assert str(puzzle.show_point.source_id) == "MusicalPlates.Show"
assert str(puzzle.hint_point.source_id) == "MusicalPlates.Hint"
assert puzzle.show_point != puzzle.hint_point and puzzle.reward_cache.cache_definition
objects = [ue.get_default_object(blueprint), ue.get_default_object(ue.GirlSaviorMusicalPlate),
           ue.get_default_object(ue.GirlSaviorMusicalPlatesDisplay), puzzle, *puzzle.plates]
objects += [a for a in actors.get_all_level_actors() if isinstance(a, ue.GirlSaviorMusicalPlatesDisplay)]
slots = 0
errors = []
for obj in objects:
    for piece in obj.get_components_by_class(ue.MeshComponent):
        procedural = isinstance(piece, ue.ProceduralMeshComponent)
        if procedural and piece.get_num_sections() == 0:
            continue
        for slot in range(piece.get_num_materials()):
            slots += 1
            mat = piece.get_material(slot)
            parent = mat.get_editor_property("parent") if isinstance(mat, ue.MaterialInstanceDynamic) else mat
            if parent != (surface if procedural else cue):
                errors.append(f"{obj.get_name()}.{piece.get_name()}[{slot}]={mat}")
for error in errors:
    ue.log_warning("GS52_SLOT " + error)
ue.log(f"GS52_READBACK objects={len(objects)} slots={slots} mismatches={len(errors)}")
assert not errors, "unexpected musical slot parent"
