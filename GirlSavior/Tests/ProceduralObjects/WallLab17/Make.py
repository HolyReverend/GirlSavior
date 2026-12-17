import unreal as u,runpy,os
from pathlib import Path
r=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).parent
assert (r/'Lab/Lab.uproject').is_file()
if not u.EditorAssetLibrary.does_asset_exist('/Game/WallLab/SM_Ashlar'):
 u.SystemLibrary.execute_console_command(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),'Lab.Bake')
runpy.run_path(str(r/'Art/Author.py'),run_name='__main__')
