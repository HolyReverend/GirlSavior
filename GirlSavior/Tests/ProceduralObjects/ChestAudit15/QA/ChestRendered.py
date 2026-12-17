"""Step 46 rendered gameplay witness. All writes stay in the assigned QA run."""
import os
from pathlib import Path

reuse = Path(os.environ["GS46_REUSE"])
definitions = reuse.read_text(encoding="utf-8-sig").rsplit(
    "unreal.EditorPythonScripting.set_keep_python_script_alive(True)", 1)[0]
exec(compile(definitions, str(reuse), "exec"), globals())

FIXED = MAPS + "ResourceGathering"
GENERATED = MAPS + "ResourceGatheringGenerated"
MISSION_ID = "ResourceGathering.Weapon"
PREFIX = "ResourceGathering.Cache."
FIXTURE = os.environ["GS46_CASE"]
PROTECT_WALK = os.environ.get("GS46_PROTECT_WALK") == "1"
ADMISSION = re.compile(
    r"Runtime Table departure admitted run=(\S+) mission=(\S+) profile=(\S+) revision=(\d+) "
    r"primary=(\d+) alternate=(\d+) rooms=(\d+) spurs=(\d+) seed=(-?\d+)")
CHEST = re.compile(
    r"Chest46 id=(\S+) style=(\d+) seed=(\d+) mesh=([0-9a-fA-F]+) finish=(\S+) "
    r"opened=([01]) hinge=(.*?) moving=([01]) hidden=([01]) body=(\S+) lid=(\S+)")
ID_FIELDS = ("id", "style", "seed", "mesh", "finish", "body", "lid")
CHEST_FIELDS = ("id", "style", "seed", "mesh", "finish", "opened", "hinge", "moving", "hidden", "body", "lid")
ALL_FIXED_IDS = {PREFIX + part for part in ("Early", "Shared", "Final")}
prior_live_layout = live_layout
ordinary_walk = walk
parked_names = set()


def reduce_fixture_pressure(play):
    for enemy in G.get_all_actors_of_class(play[0], unreal.GirlSaviorEnemyCharacter):
        name = enemy.get_path_name()
        controller = enemy.get_controller()
        if not controller or name in parked_names or not enemy.get_damage_receiver().is_alive():
            continue
        controller.stop_movement()
        controller.set_actor_tick_enabled(False)
        enemy.get_movement_component().stop_movement_immediately()
        enemy.set_actor_tick_enabled(False)
        parked_names.add(name)
        REPORT.setdefault("fixtureParkedEnemyAI", []).append({"actor": name, "location": vector(enemy.get_actor_location())})


def walk(play, location, name, radius=65):
    work = ordinary_walk(play, location, name, radius)
    for _ in work:
        if PROTECT_WALK and REPORT.get("fixturePressureEnabled"):
            reduce_fixture_pressure(play)
        yield


def live_layout(play):
    if FIXTURE == "Fixed":
        return actor(play[0], unreal.GirlSaviorRoomConnectionLayout)
    return prior_live_layout(play)


def objective_gate(play):
    route = actor(play[0], unreal.GirlSaviorExpeditionRoute)
    binding = route.get_editor_property("fixed_resource_gathering_route")
    connection = str(binding.get_editor_property("final_gate_connection_id"))
    gate = live_gates(play)[connection]
    assert isinstance(gate, unreal.GirlSaviorCombatDoor)
    return gate


def open_table(camp, label):
    table_actor = actor(camp[0], unreal.GirlSaviorExpeditionTable)
    anchor = table_actor.get_editor_property("interaction_anchor").get_world_location()
    start = camp[2].get_actor_location()
    held = set()
    deadline = time.monotonic() + 20
    try:
        while distance_2d(camp[2].get_actor_location(), anchor) > 160:
            assert time.monotonic() < deadline and state(CAMP) == camp, (label, start, anchor, camp[2].get_actor_location())
            delta = anchor - camp[2].get_actor_location()
            yaw = math.radians(camp[1].player_camera_manager.get_camera_rotation().yaw)
            distance = math.hypot(delta.x, delta.y)
            forward = (delta.x * math.cos(yaw) + delta.y * math.sin(yaw)) / distance
            across = (delta.y * math.cos(yaw) - delta.x * math.sin(yaw)) / distance
            desired = {key for key, amount in (("W", forward), ("S", -forward),
                                               ("D", across), ("A", -across)) if amount > 0.38}
            for key in sorted(held - desired):
                command(camp, f"GirlSavior.TestUpgradeFlow GameKey {key} Up")
            for key in sorted(desired - held):
                command(camp, f"GirlSavior.TestUpgradeFlow GameKey {key} Down")
            held = desired
            yield
    finally:
        for key in sorted(held):
            command(camp, f"GirlSavior.TestUpgradeFlow GameKey {key} Up")
    command(camp, "GirlSavior.TestUpgradeFlow GameKey E Down")
    yield from delay(0.13)
    command(camp, "GirlSavior.TestUpgradeFlow GameKey E Up")
    table = yield from wait(lambda: widget(camp, unreal.GirlSaviorCampPreparationWidget), label + " mapped E opens Table", 15)
    REPORT["inputs"].append([label + " Table", "Mapped walk and E"])
    mark(label + "CampTable", {"start": vector(start), "approach": vector(camp[2].get_actor_location()), "anchor": vector(anchor)})
    return table


def torch_and_camera(play):
    torch = play[2].get_editor_property("torch_settings")
    radii = [light.get_editor_property("attenuation_radius") for light in
             play[2].get_components_by_class(unreal.PointLightComponent)]
    assert torch and torch.base_radius_cm == 950 and 950 in radii, (torch, radii)
    camera = play[1].player_camera_manager
    rotation = camera.get_camera_rotation()
    return {"radiusCm": radii, "settings": torch.get_path_name(),
            "camera": vector(camera.get_camera_location()), "rotation": [rotation.pitch, rotation.yaw, rotation.roll],
            "pawn": vector(play[2].get_actor_location())}


def fresh_departure():
    global MISSION, mission_log_start
    MISSION = FIXED if FIXTURE == "Fixed" else GENERATED
    mission_log_start = len(log())
    camp = yield from wait(lambda: state(CAMP), "Camp pawn", 60)
    yield from delay(0.65)
    table = yield from open_table(camp, "Departure")
    card, text, button = table_card(camp, table, "сбор ресурсов")
    title = field(table, "CampMissionName")
    yield from click(card, button.get_name(), "ActivateCard", lambda: str(title.get_text()) in text and str(title.get_text()))
    mark("Card", {"labels": text, "title": str(title.get_text())})
    yield from capture(camp, "TableCard")
    yield from click(table, "MissionConfigureButton", "RequestPreparationPage",
                     lambda: field(table, "CampPageSwitcher").get_active_widget_index() == 1)
    preparation = leaf_texts(table)
    assert any("Пистолет" in line for line in preparation), preparation
    assert "Выбрано 0 из 2" in preparation, preparation
    mark("Preparation", preparation)
    yield from capture(camp, "TablePreparation")

    definition = None
    if FIXTURE == "Fixed":
        definition = unreal.load_asset("/Game/Data/DataAssets/Expeditions/DA_Expedition_ResourceGathering")
        assert definition and definition.get_editor_property("launch_policy").policy == unreal.GirlSaviorExpeditionLaunchPolicy.GENERATED
        original_policy = definition.get_editor_property("launch_policy").copy()
        definition.set_editor_property("launch_policy", unreal.GirlSaviorExpeditionLaunchPolicySpec())
        mark("FixedFixture", "Temporary in-memory Authored policy for the real Table. No assets saved.")
    try:
        before = bank_state()
        yield from click(table, "LaunchButton", "RequestLaunch", lambda: state(MISSION))
        play = yield from go_live()
    finally:
        if definition:
            definition.set_editor_property("launch_policy", original_policy)
    route = actor(play[0], unreal.GirlSaviorExpeditionRoute)
    assert str(route.mission_id) == MISSION_ID
    run, trigger, marker = yield from wait(lambda: next((row for row in checkpoints() if row[1] == "0"), None),
                                           "Verified initial Table checkpoint", 20)
    assert trigger == "0" and generation(bank_state()) == generation(before) + 1, checkpoints()
    layout = snapshot(play, route)
    trace = log()[mission_log_start:]
    if FIXTURE == "Fixed":
        assert f"Authored departure mission={MISSION_ID} run={run}" in trace
        assert len(layout["rooms"]) == 9, layout
    else:
        admission = ADMISSION.search(trace)
        assert admission and admission[1] == run and admission[2] == MISSION_ID, trace[-4500:]
        profile, revision, primary, alternate, rooms, spurs, seed = admission.groups()[2:]
        assert int(rooms) == len(layout["rooms"]), (admission.groups(), layout)
        mark("GeneratedAdmission", {"profile": profile, "revision": int(revision), "seed": int(seed),
                                    "primary": int(primary), "alternate": int(alternate), "rooms": int(rooms), "spurs": int(spurs)})
    mark("Arrival", {**layout, "run": run, "marker": marker, "banks": bank_state(), "view": torch_and_camera(play)})
    yield from capture(play, "ArrivalBaseTorch")
    return play, route, run


def lid_orientation(cache):
    relative = cache.get_editor_property("LidHinge").get_editor_property("RelativeRotation")
    pitch, yaw, roll = map(math.radians, (relative.pitch, relative.yaw, relative.roll))
    sp, cp = math.sin(pitch), math.cos(pitch)
    sy, cy = math.sin(yaw), math.cos(yaw)
    sr, cr = math.sin(roll), math.cos(roll)
    forward = (cp * cy, cp * sy, sp)
    up = (-cr * sp * cy - sr * sy, cy * sr - cr * sp * sy, cr * cp)
    return forward, up


def lid_matches(cache, opened):
    expected = math.radians(105 if opened else 0)
    forward, up = lid_orientation(cache)
    target_forward = (math.cos(expected), 0, math.sin(expected))
    target_up = (-math.sin(expected), 0, math.cos(expected))
    return (not cache.is_actor_tick_enabled() and math.dist(forward, target_forward) < 0.002
            and math.dist(up, target_up) < 0.002)


def chest_sample(cache, style, opened, historical=False):
    cache_id = str(cache.cache_id)
    rows = [dict(zip(CHEST_FIELDS, m.groups())) for m in CHEST.finditer(log()) if m[1] == cache_id]
    row = rows[-1] if rows else None
    assert row and row["style"] == str(style) and row["finish"] == "MI_AbyssChest", (cache_id, row)
    assert row["opened"] == str(int(opened)) and row["moving"] == "0" and row["hidden"] == "0", row
    expected_primitive_data = f"{(int(row['seed']) % 65536) / 64:.6f}/{style}"
    assert row["body"] == row["lid"] == expected_primitive_data, (row, expected_primitive_data)
    forward, up = lid_orientation(cache)
    assert lid_matches(cache, opened), (forward, up, row)
    parts = {tag: part for part in cache.get_components_by_class(unreal.ProceduralMeshComponent)
             for tag in ("AbyssChestBody", "AbyssChestLid") if part.component_has_tag(tag)}
    assert len(parts) == 2 and len(cache.get_components_by_class(unreal.ProceduralMeshComponent)) == 2, parts
    hinge = cache.get_editor_property("LidHinge")
    assert parts["AbyssChestLid"].get_attach_parent() == hinge
    for part in parts.values():
        assert part.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION
        assert part.get_material(0).get_name() == row["finish"]
    boxes = cache.get_components_by_class(unreal.StaticMeshComponent)
    assert len(boxes) >= 10 and sum(not box.is_visible() for box in boxes) >= 10, (cache_id, boxes)
    sample = {**row, "forward": [round(x, 6) for x in forward], "up": [round(x, 6) for x in up],
              "parts": sorted(parts), "nativeBoxesHidden": sum(not box.is_visible() for box in boxes)}
    if historical:
        sample["movingRows"] = [record for record in rows if record["moving"] == "1"]
    return sample


def cache_ready(play, cache, label, prompt=CACHE_PROMPT):
    yield from navigate(play, interaction_center(cache), label)
    yield from wait(lambda: has_text(play, prompt), label + " prompt", 6)


def capture_approach(play, cache, name, match=None):
    target = interaction_center(cache)
    if match:
        point = unreal.Vector(*REPORT["samples"][match + "View"]["pawn"])
    else:
        away = play[2].get_actor_location() - target
        radius = math.hypot(away.x, away.y)
        if radius < 20:
            away = unreal.Vector(-100, 0, 0)
            radius = 100
        point = target + away * (240 / radius)
    yield from walk(play, point, name, 25)
    measured = distance_2d(play[2].get_actor_location(), target)
    assert 180 <= measured <= 270, (name, measured)
    yield from delay(0.7)
    mark(name + "View", {**torch_and_camera(play), "interactionDistanceCm": round(measured, 1)})
    yield from capture(play, name)


def caches_of(route):
    caches = {str(cache.cache_id): cache for cache in route.loot_caches}
    assert ALL_FIXED_IDS <= caches.keys(), caches.keys()
    return tuple(caches[PREFIX + role] for role in ("Early", "Shared", "Final"))


def hidden_rewards(route):
    results = {}
    for cache in route.loot_caches:
        cache_id = str(cache.cache_id)
        if cache_id in ALL_FIXED_IDS:
            continue
        definition = cache.get_editor_property("cache_definition")
        if not definition:
            continue
        row = next((match for match in reversed(list(CHEST.finditer(log()))) if match[1] == cache_id), None)
        if row and row[2] == "4":
            hidden = cache.get_editor_property("hidden")
            assert hidden and row[6] == "0", (cache_id, row.groups())
            results[cache_id] = {"hidden": hidden, "opened": False, "definition": definition.get_path_name()}
    return results


def navigate(play, target, label):
    modules, adjacent = graph(play)
    start = nearest(modules, play[2].get_actor_location())
    stop = nearest(modules, target)
    path = shortest(adjacent, start, stop)
    assert path is not None, (label, start, stop)
    yield from walk_path(play, modules, adjacent, path, label)
    yield from reach(play, target, label + " approach")


def early_claim(play, route, run):
    early, shared, _ = caches_of(route)
    gate = objective_gate(play)
    assert not gate.is_open()
    yield from leave_ward(play, route, "Gathering")
    yield from wait(lambda: objective(play, 0), "Active Gathering 0/2", 12)
    assert ui(play)["bag"] == {}
    mark("UnsolvedPuzzleRewards", hidden_rewards(route))
    yield from cache_ready(play, early, "Early cache")
    early_closed = chest_sample(early, 0, False)
    mark("EarlyClosed", {"chest": early_closed, "hud": hud(play), "bag": ui(play)["bag"], "view": torch_and_camera(play)})
    yield from capture(play, "EarlyClosed")
    yield from capture_approach(play, early, "EarlyClosedAt240Cm")
    yield from cache_ready(play, early, "Early cache after comparison")
    mark("SharedInitialAtZero", chest_sample(shared, 1, False))
    if FIXTURE == "BlockedShared":
        if PROTECT_WALK:
            REPORT["fixturePressureEnabled"] = "Live enemy AI parked after observing the unclaimed Early cache to reach the blocked Shared cache."
            reduce_fixture_pressure(play)
        yield from cache_ready(play, shared, "Blocked Shared cache", RETURN_HINT)
        assert not has_text(play, CACHE_PROMPT)
        yield from capture(play, "SharedBlockedAtZero")
        yield from interact(play, "Attempt to open Shared before Early")
        assert objective(play, 0) and ui(play)["bag"] == {} and not gate.is_open()
        mark("SharedDenied", {"chest": chest_sample(shared, 1, False), "hud": hud(play), "bag": {}})
        return

    yield from interact(play, "Claim Early via mapped E")
    yield from wait(lambda: objective(play, 1) and lid_matches(early, True),
                    "Early exactly one claim and completed hinge", 10)
    view = ui(play)
    assert view["bag"] == EARLY_AWARD and not gate.is_open(), view
    spent = chest_sample(early, 0, True, True)
    assert len(spent["movingRows"]) == 1, spent
    assert all(spent[key] == early_closed[key] for key in ID_FIELDS), (spent, early_closed)
    mark("EarlySpent", {"chest": spent, "hud": hud(play), "bag": view["bag"], "view": torch_and_camera(play)})
    yield from capture(play, "EarlySpent")
    before = bank_state()
    assert not has_text(play, CACHE_PROMPT) and not has_text(play, EXTRACT), hud(play)
    yield from interact(play, "Repeat E at the spent Early cache")
    assert objective(play, 1) and ui(play)["bag"] == EARLY_AWARD and bank_state() == before and not gate.is_open()
    assert chest_sample(early, 0, True, True) == spent
    mark("EarlyRepeatDenied", {"bank": before, "bag": ui(play)["bag"], "hud": hud(play)})
    if PROTECT_WALK:
        REPORT["fixturePressureEnabled"] = "Live enemy AI parked after the first claim and repeat attempt. Geometry, collision and mapped input remain active."
        reduce_fixture_pressure(play)
    if FIXTURE == "Fixed" or PROTECT_WALK:
        yield from capture_approach(play, early, "EarlySpentAt240Cm", "EarlyClosedAt240Cm")
    if FIXTURE == "Fixed":
        return

    yield from navigate(play, interaction_center(route.early_extraction), "Return point independent of the Early cache")
    yield from wait(lambda: has_text(play, EXTRACT), "Early extraction still available with gate closed", 6)
    assert objective(play, 1) and not gate.is_open()
    yield from capture(play, "EarlyReturnAvailable")
    modules, adjacent = graph(play)
    start = nearest(modules, early.get_actor_location())
    stop = nearest(modules, shared.get_actor_location())
    path = shortest(adjacent, start, stop)
    assert path and len(path) >= 3, (start, stop, path)
    checkpoint_count = len(checkpoints())
    for origin, target in zip(path, path[1:]):
        yield from walk_seam(play, modules, adjacent, origin, target, "Cross toward a new checkpoint")
        durable = yield from wait(lambda: next((row for row in checkpoints()[checkpoint_count:]
                                              if row[0] == run and row[1] == "1"), None),
                                  "A new first-room arrival checkpoint", 1.8, optional=True)
        if durable:
            assert bank_state() != before and objective(play, 1) and ui(play)["bag"] == EARLY_AWARD
            mark("ActiveSnapshot", {**snapshot(play, route), "run": run, "marker": durable, "banks": bank_state(),
                                    "bag": ui(play)["bag"], "chest": chest_sample(early, 0, True), "path": path})
            yield from capture(play, "CheckpointAtOneOfTwo")
            return
    raise AssertionError(("No durable first-room entry with 1/2", path, checkpoints()))


def resume_and_finish():
    global MISSION, mission_log_start
    MISSION = GENERATED
    mission_log_start = len(log())
    prior = json.loads(Path(os.environ["GS46_PRIOR"]).read_text(encoding="utf-8-sig"))
    saved = prior["samples"]["ActiveSnapshot"]
    before = bank_state()
    assert prior["verified"] and saved["map"] == MISSION and saved["banks"] == before
    camp = yield from wait(lambda: state(CAMP), "Cold Camp pawn", 60)
    yield from delay(0.65)
    table = yield from open_table(camp, "Continue")
    yield from capture(camp, "ColdTableContinue")
    yield from click(table, "ResumeCheckpoint", "RequestResume", lambda: state(MISSION))

    def held_pause():
        current = state(MISSION)
        return current and G.is_game_paused(current[0]) and widget(current, unreal.GirlSaviorCampPauseMenuWidget)

    paused = yield from wait(held_pause, "Cold checkpoint restored paused", 30)
    play = state(MISSION)
    route = actor(play[0], unreal.GirlSaviorExpeditionRoute)
    live = snapshot(play, route)
    assert f"Checkpoint restored and paused Run={saved['run']}" in log()
    assert all(live[key] == saved[key] for key in ("map", "mission", "rooms", "links", "gates", "cacheLids"))
    assert bank_state() == before and not play[1].get_gameplay_input_available()
    early, shared, final = caches_of(route)
    restored = chest_sample(early, 0, True, True)
    assert restored["movingRows"] == [] and all(restored[key] == saved["chest"][key] for key in (*ID_FIELDS, "forward", "up"))
    mark("RestoredPaused", {"marker": saved["marker"], "run": saved["run"], "banks": before, "chest": restored})
    yield from capture(play, "ColdRestoredPause")
    yield from click(paused, "PrimaryButton", "RequestPrimary",
                     lambda: not G.is_game_paused(play[0]) and play[1].get_gameplay_input_available())
    play = yield from go_live()
    mark("ResumeHudInitial", {"view": ui(play), "count": objective(play, 1), "banks": bank_state()})
    yield from wait(lambda: objective(play, 1) and ui(play)["bag"] == saved["bag"],
                    "Restored HUD projects the verified 1/2 objective and identical bag", 12)
    restored_ui = ui(play)
    assert bank_state() == before and not restored_ui["feed"], (restored_ui, before, bank_state())
    mark("ResumedActive", {"bag": restored_ui["bag"], "hud": restored_ui["vitals"], "feed": restored_ui["feed"], "banks": bank_state()})
    if PROTECT_WALK:
        REPORT["fixturePressureEnabled"] = "Live enemy AI parked after confirming the restored 1/2 state. Geometry, collision and mapped input remain active."
        reduce_fixture_pressure(play)
    yield from navigate(play, interaction_center(early), "Return to the same restored Early cache")
    mark("RestoredEarly", {"chest": chest_sample(early, 0, True), "bag": ui(play)["bag"], "view": torch_and_camera(play)})
    yield from capture(play, "EarlyRestoredSpent")
    yield from capture_approach(play, early, "EarlyRestoredAt240Cm")

    gate = objective_gate(play)
    assert not gate.is_open()
    yield from cache_ready(play, shared, "Shared cache at 1/2")
    shared_closed = chest_sample(shared, 1, False)
    mark("SharedClosed", {"chest": shared_closed, "bag": ui(play)["bag"], "view": torch_and_camera(play)})
    yield from capture(play, "SharedClosed")
    yield from capture_approach(play, shared, "SharedClosedAt240Cm")
    yield from cache_ready(play, shared, "Shared cache after comparison")
    before_shared = bank_state()
    yield from interact(play, "Claim Shared via mapped E")
    yield from wait(lambda: objective(play, 2) and gate.is_open() and lid_matches(shared, True),
                    "Shared committed, gate open and lid spent", 15)
    assert checkpoints()[-1][1:] == ("3", "ObjectiveComplete") and generation(bank_state()) == generation(before_shared) + 1
    assert ui(play)["bag"] == FULL_AWARD, ui(play)
    shared_spent = chest_sample(shared, 1, True, True)
    assert all(shared_spent[key] == shared_closed[key] for key in ID_FIELDS)
    mark("SharedSpent", {"chest": shared_spent, "bag": ui(play)["bag"], "gateOpen": gate.is_open(),
                        "checkpoint": checkpoints()[-1], "view": torch_and_camera(play)})
    yield from capture(play, "SharedSpent")
    yield from capture_approach(play, shared, "SharedSpentAt240Cm")
    modules, adjacent = graph(play)
    yield from gate_state(play, modules, adjacent, gate, True, "FinalGateCrossed")
    yield from cache_ready(play, final, "Optional final cache", "Открыть финальный сундук")
    final_closed = chest_sample(final, 1, False)
    yield from capture(play, "FinalClosed")
    yield from interact(play, "Claim the optional final cache")
    yield from wait(lambda: lid_matches(final, True), "Final lid spent", 8)
    assert ui(play)["bag"] == ALL_AWARDS, ui(play)
    final_spent = chest_sample(final, 1, True)
    assert all(final_spent[key] == final_closed[key] for key in ID_FIELDS)
    mark("FinalClaim", {"chest": final_spent, "bag": ui(play)["bag"]})
    yield from capture(play, "FinalSpent")
    yield from navigate(play, interaction_center(route.final_extraction), "Final extraction")
    yield from wait(lambda: has_text(play, EXTRACT), "Final extraction prompt", 7)
    yield from capture(play, "FinalExtractionPrompt")
    yield from interact(play, "Extract at the final exit")
    camp = yield from wait(lambda: state(CAMP), "Returned to Camp", 45)
    result = yield from wait(lambda: widget(camp, unreal.GirlSaviorExpeditionResultsWidget), "Final settlement", 20)
    texts = leaf_texts(result)
    resource_rows = [leaf_texts(row) for row in field(result, "ResourceRows").get_all_children() if isinstance(row, unreal.UserWidget)]
    find_rows = report_rows(result, "FindRows")
    fixed_materials = {**{label: ALL_AWARDS[key] for label, key in MATERIAL_LABELS.items()}, "Нить эха": 4, "Призма резонанса": 1}
    for label, amount in fixed_materials.items():
        matches = [row for row in resource_rows if label in row]
        assert len(matches) == 1 and matches[0].count(str(amount)) == 2, (label, amount, matches, resource_rows)
    unique = [row for row in resource_rows if not any(label in row for label in fixed_materials) and row.count("1") == 2 and "0" in row]
    assert len(unique) == 1 and not find_rows, (unique, find_rows)
    assert any("2 из 2" in line for line in texts) and "Успешное возвращение" in texts, texts
    mark("FinalSettlement", {"visible": texts, "resourceRows": resource_rows, "uniqueMaterial": unique[0], "banks": bank_state()})
    yield from capture(camp, "FinalSettlement")
    yield from click(result, "ReturnToCampButton", "RequestAcknowledgement",
                     lambda: not widget(camp, unreal.GirlSaviorExpeditionResultsWidget) and camp[1].get_gameplay_input_available())


def main46():
    actual = Path(unreal.Paths.convert_relative_path_to_full(unreal.SystemLibrary.get_project_directory())).resolve()
    assert actual == PROJECT.parent and REPORT["engine"].startswith("5.9.0-61469031"), (actual, REPORT)
    assert SAVED.is_relative_to(OUT / "User") and not LEVELS.is_in_play_in_editor()
    args = unreal.SystemLibrary.get_command_line()
    assert "-GirlSaviorChestWitness" in args and "-nullrhi" not in args.casefold()
    assert EDITOR.get_editor_world().get_path_name().startswith(CAMP + ".")
    REPORT.update(projectPath=str(PROJECT), args=args, before=bank_state(), case=FIXTURE)
    write()
    LEVELS.editor_request_begin_play_with_settings(LEVELS.get_play_settings())
    if FIXTURE == "Continue":
        yield from resume_and_finish()
    else:
        play, route, run = yield from fresh_departure()
        yield from early_claim(play, route, run)
    REPORT["after"] = bank_state()
    REPORT["verified"] = True


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
witness = main46()
callback = unreal.register_slate_post_tick_callback(finalize_tick)
