"""Author and reopen the standalone Summoner starts using the saved Rescue Liora room."""
import math
import unreal as u

assets = u.get_editor_subsystem(u.EditorAssetSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
data = "/Game/Data/DataAssets/Combat/"
maps = "/Game/Maps/TestMaps/"
role = u.GirlSaviorEnemyRole.SUMMONER


def copy_asset(source, destination):
    if assets.does_asset_exist(destination):
        return assets.load_asset(destination)
    return assets.duplicate_asset(source, destination)


enemy = copy_asset(data + "DA_EnemyPursuer", data + "DA_EnemySummoner")
enemy.set_editor_property("role", role)
enemy.set_editor_property("walk_speed", 300.)
vitals = enemy.get_editor_property("vitals")
vitals.set_editor_property("max_health", 35.)
enemy.set_editor_property("vitals", vitals)
assert assets.save_loaded_asset(enemy, False)

blueprints = "/Game/Blueprints/Combat/"
summoner_bp = copy_asset(blueprints + "BP_EnemyPursuer", blueprints + "BP_EnemySummoner")
summoner_class = summoner_bp.generated_class()
u.get_default_object(summoner_class).set_editor_property("definition", enemy)
assert assets.save_loaded_asset(summoner_bp, False)


def room_fixture(name, target, refill, with_pursuer):
    destination = maps + name
    profile = copy_asset(data + "DA_WaveProfile_Pursuer", data + "DA_WaveProfile_" + name)
    profile.set_editor_property("allow_summon_ritual", True)
    profile.set_editor_property("has_introduction", False)
    profile.set_editor_property("target_count", target)
    profile.set_editor_property("refill_threshold", refill)
    profile.set_editor_property("interval", 5.)
    profile.set_editor_property("accelerate_empty_frame", False)
    recipe = u.GirlSaviorWaveRecipe()
    recipe.import_text("(Roles=(Pursuer,Pursuer))")
    profile.set_editor_property("recipes", [recipe])
    assert assets.save_loaded_asset(profile, False)

    if assets.does_asset_exist(destination):
        assert levels.load_level(destination)
    else:
        assert levels.new_level_from_template(destination, maps + "RescueLiora")
    saved = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
    encounter = saved["SupplyVault_Encounter"]
    start = saved["SupplyVault_PlayerStart"]
    branch = saved["Rescue.Liora.RiskBranch Combat bounds"]
    branch.set_editor_property("profile", profile)
    assert branch.get_editor_property("allows_reinforcements")
    entrances = branch.get_editor_property("entrances")
    entrance_count = len(entrances)
    assert entrances and all(len(entrance.get_editor_property("slots")) >= 2 for entrance in entrances)

    encounter.set_editor_property("expedition_route", None)
    encounter.set_editor_property("waves_enabled", True)
    classes = encounter.get_editor_property("enemy_classes")
    pursuer_class = classes[u.GirlSaviorEnemyRole.PURSUER]
    classes[role] = summoner_class
    encounter.set_editor_property("enemy_classes", classes)
    rooms = list(encounter.get_editor_property("rooms"))
    rooms.remove(branch)
    encounter.set_editor_property("rooms", [branch] + rooms)

    # Use the known clear camera start and put the targets on different firing lines.
    hero = u.Vector(2350, 100, 95)
    ritual = u.Vector(hero.x + 65, hero.y + 580, 95)
    pursuer_location = u.Vector(hero.x + 250, hero.y + 85, 95)
    start.set_actor_location(hero, False, True)
    for actor in saved.values():
        if isinstance(actor, u.GirlSaviorEnemyCharacter):
            assert actors.destroy_actor(actor)

    def place(enemy_class, location, label):
        yaw = math.degrees(math.atan2(hero.y - location.y, hero.x - location.x))
        placed = actors.spawn_actor_from_class(enemy_class, location, u.Rotator(yaw=yaw))
        assert placed
        placed.set_actor_label(label)
        placed.set_editor_property("encounter", encounter)
        placed.tags = [u.Name("CombatRetainFixture")]
        return placed

    roster = [place(summoner_class, ritual, "Summoner")]
    if with_pursuer:
        roster.append(place(pursuer_class, pursuer_location, "Pursuer"))
    encounter.set_editor_property("placed_enemies", roster)
    assert levels.save_current_level()

    assert levels.load_level(destination)
    encounter = next(actor for actor in actors.get_all_level_actors() if isinstance(actor, u.GirlSaviorCombatEncounter))
    assert encounter.get_editor_property("rooms")[0].get_editor_property("profile") == profile
    assert encounter.get_editor_property("enemy_classes")[role] == summoner_class
    roster = encounter.get_editor_property("placed_enemies")
    assert len(roster) == (2 if with_pursuer else 1)
    assert roster[0].get_editor_property("definition") == enemy
    u.log_warning(f"Saved and reopened {destination}. Entry banks={entrance_count}.")


room_fixture("SummonerSolo", 6, 4, False)
room_fixture("SummonerBranch", 6, 4, True)
room_fixture("SummonerLimited", 3, 2, True)
