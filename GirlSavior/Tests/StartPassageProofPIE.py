"""Run in an isolated rendered Editor opened directly on the passage fixture."""
import unreal as ue

editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
world = editor.get_editor_world()
assert world.get_path_name() == "/Game/Maps/TestMaps/SeamlessPassageProof.SeamlessPassageProof"
assert not levels.is_in_play_in_editor()
assert "Passage54Walk" in ue.SystemLibrary.get_command_line()
levels.editor_request_begin_play_with_settings(levels.get_play_settings())
ue.EditorPythonScripting.set_keep_python_script_alive(True)
