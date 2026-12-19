"""Build the two standalone combat starts from the original fixtures, preserving their navigation."""
import unreal as u

assets = u.get_editor_subsystem(u.EditorAssetSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
data = "/Game/Data/DataAssets/Combat/"
maps = "/Game/Maps/TestMaps/"
role = u.GirlSaviorEnemyRole.SHIELDBEARER


def copy_asset(source, dest):
    return assets.load_asset(dest) if assets.does_asset_exist(dest) else assets.duplicate_asset(source, dest)


enemy = copy_asset(data + "DA_EnemyPursuer", data + "DA_EnemyShieldbearer")
enemy.set_editor_property("role", role)
enemy.set_editor_property("walk_speed", 280.)
vitals = enemy.get_editor_property("vitals")
vitals.set_editor_property("max_health", 40.)
enemy.set_editor_property("vitals", vitals)
assert assets.save_loaded_asset(enemy, False)
bp = copy_asset("/Game/Blueprints/Combat/BP_EnemyPursuer", "/Game/Blueprints/Combat/BP_EnemyShieldbearer")
defaults = u.get_default_object(bp.generated_class())
defaults.set_editor_property("definition", enemy)
assert assets.save_loaded_asset(bp, False)

for solo in (True, False):
    name = "ShieldbearerSolo" if solo else "ShieldbearerBranch"
    profile = copy_asset(data + "DA_WaveProfile_Pursuer", data + "DA_WaveProfile_" + name)
    profile.set_editor_property("has_introduction", solo)
    profile.set_editor_property("introduction_role", role)
    profile.set_editor_property("target_count", 1 if solo else 2)
    profile.set_editor_property("refill_threshold", 0)
    recipe = u.GirlSaviorWaveRecipe()
    recipe.import_text("(Roles=(Shieldbearer,Pursuer))")
    profile.set_editor_property("recipes", [recipe])
    assert assets.save_loaded_asset(profile, False)
    destination = maps + name
    if assets.does_asset_exist(destination):
        continue
    assert levels.new_level_from_template(destination, maps + ("CombatPrototype" if solo else "ResourceGathering"))
    saved = {a.get_actor_label(): a for a in actors.get_all_level_actors()}
    encounter = next(a for a in saved.values() if isinstance(a, u.GirlSaviorCombatEncounter))
    source = saved["CP1_Pursuer" if solo else "Risk Pursuer 1"]
    guard = actors.spawn_actor_from_class(bp.generated_class(), source.get_actor_location(), u.Rotator(yaw=180))
    guard.set_actor_label("Shieldbearer")
    guard.set_editor_property("encounter", encounter)
    guard.set_editor_property("fixture_room_bounds", source.get_editor_property("fixture_room_bounds"))
    roster = [guard]
    if not solo:
        roster.append(saved["Risk Pursuer 2"])
        encounter.set_editor_property("expedition_route", None)
        encounter.set_editor_property("waves_enabled", False)
        saved["SupplyVault_PlayerStart"].set_actor_location(u.Vector(1450, -180, 95), False, True)
        entry = encounter.get_editor_property("first_room_volume")
        entry.set_world_location(u.Vector(2400, 0, 120), False, True)
        entry.set_box_extent(u.Vector(1170, 1170, 240))
        exit_box = encounter.get_editor_property("exit_volume")
        exit_box.set_world_location(u.Vector(2400, 1430, 120), False, True)
        exit_box.set_box_extent(u.Vector(320, 100, 240))
    encounter.set_editor_property("placed_enemies", roster)
    for a in saved.values():
        if isinstance(a, u.GirlSaviorEnemyCharacter) and a not in roster:
            assert actors.destroy_actor(a)
    assert levels.save_current_level()
    u.log_warning("Saved " + destination)

# A live wave route alongside the two repeatable placed starts.
destination = maps + "ShieldbearerWaves"
if not assets.does_asset_exist(destination):
    assert levels.new_level_from_template(destination, maps + "RescueLiora")
    saved = {a.get_actor_label(): a for a in actors.get_all_level_actors()}
    encounter = saved["SupplyVault_Encounter"]
    encounter.set_editor_property("expedition_route", None)
    classes = encounter.get_editor_property("enemy_classes")
    classes[role] = bp.generated_class()
    encounter.set_editor_property("enemy_classes", classes)
    branch = saved["Rescue.Liora.RiskBranch Combat bounds"]
    branch.set_editor_property("profile", assets.load_asset(data + "DA_WaveProfile_ShieldbearerBranch"))
    intro = saved["Rescue.Liora.IntroPursuer Combat bounds"]
    intro.set_editor_property("profile", assets.load_asset(data + "DA_WaveProfile_ShieldbearerSolo"))
    rooms = list(encounter.get_editor_property("rooms"))
    rooms.remove(branch)
    encounter.set_editor_property("rooms", [branch] + rooms)
    # Keep the first warned sector clear of the near wall when backing out of the attack.
    saved["SupplyVault_PlayerStart"].set_actor_location(u.Vector(2350, 100, 95), False, True)
    assert levels.save_current_level()

for name in ("ShieldbearerSolo", "ShieldbearerBranch", "ShieldbearerWaves"):
    assert levels.load_level(maps + name)
    encounter = next(a for a in actors.get_all_level_actors() if isinstance(a, u.GirlSaviorCombatEncounter))
    if name == "ShieldbearerWaves":
        assert encounter.get_editor_property("enemy_classes")[role] == bp.generated_class()
        assert encounter.get_editor_property("rooms")[0].get_editor_property("profile") == profile
    else:
        assert encounter.get_editor_property("placed_enemies")[0].get_editor_property("definition") == enemy
    u.log("Verified " + name)
