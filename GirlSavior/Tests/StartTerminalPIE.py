"""Launch the saved main menu for a disposable Step 59 PIE session."""
import unreal as ue

editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert editor.get_editor_world().get_path_name() == "/Game/Maps/MainMenu.MainMenu"
assert not levels.is_in_play_in_editor()
assert "Passage59Walk" in ue.SystemLibrary.get_command_line()
levels.editor_request_begin_play_with_settings(levels.get_play_settings())
ue.EditorPythonScripting.set_keep_python_script_alive(True)
