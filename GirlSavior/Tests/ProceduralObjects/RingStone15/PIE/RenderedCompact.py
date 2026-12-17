"""Step 40 rendered PIE witness from the original Expedition Table and Main Menu."""
import os
import inspect
from pathlib import Path

step36 = Path(os.environ["GS40_STEP36"])
definitions = step36.read_text(encoding="utf-8-sig").rsplit(
    "unreal.EditorPythonScripting.set_keep_python_script_alive(True)", 1)[0]
exec(compile(definitions, str(step36), "exec"), globals())

SCENARIO = os.environ["GS40_SCENARIO"]
EXPECTED_PATH = int(os.environ["GS40_LENGTH"])
COMPACT = re.compile(
    r"Runtime Table departure admitted run=(\S+) mission=(\S+) profile=(\S+) revision=(\d+) "
    r"primary=(\d+) alternate=(\d+) rooms=(\d+)")

# The previous witness required the historical initial marker name. The v11
# record uses the authored safe-pocket marker while the lesson still uses Start.
historical_departure = inspect.getsource(prior_departure)
marker_assertion = 'cp[1:] == ("0", "Start")'
assert historical_departure.count(marker_assertion) == 1
compact_input_departure = historical_departure.replace(
    "def departure(", "def compact_input_departure(", 1).replace(
    marker_assertion, 'cp[1] == "0" and cp[2] in ("Start", "Start.SafePocket")')
start = compact_input_departure.index("        plan = re.search(")
end = compact_input_departure.index("    mark(", start)
compact_input_departure = compact_input_departure[:start] + """        plan = COMPACT.search(trace)
        assert plan and plan[1] == run and int(plan[4]) == 4, trace[-4000:]
        data["assembly"] = plan.groups()
""" + compact_input_departure[end:]
exec(compile(compact_input_departure, "<Step 40 Table witness>", "exec"), globals())


def open_table(camp, leg):
    table_actor = actor(camp[0], unreal.GirlSaviorExpeditionTable)
    anchor = table_actor.get_editor_property("interaction_anchor").get_world_location()
    start = camp[2].get_actor_location()
    held = set()
    deadline = time.monotonic() + 20
    try:
        while distance_2d(camp[2].get_actor_location(), anchor) > 160:
            assert time.monotonic() < deadline and state(CAMP) == camp, (start, anchor, camp[2].get_actor_location())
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
    destination = camp[2].get_actor_location()
    command(camp, "GirlSavior.TestUpgradeFlow GameKey E Down")
    yield from delay(0.13)
    command(camp, "GirlSavior.TestUpgradeFlow GameKey E Up")
    table = yield from wait(lambda: widget(camp, unreal.GirlSaviorCampPreparationWidget),
                            f"{leg} mapped E opens the saved Expedition Table", 15)
    REPORT["inputs"].append([leg + " Table", "Mapped walk and E"])
    mark(leg + "CampTable", {"start": vector(start), "approach": vector(destination), "anchor": vector(anchor)})
    return table


def compact_departure(leg="First"):
    global mission_log_start
    mission_log_start = len(log())
    # Step 33 handles the real Table widgets and reads the initial checkpoint.
    play, route, data = yield from compact_input_departure(CARD, leg)
    trace = log()[mission_log_start:]
    if CARD == "LioraLesson":
        assert not COMPACT.search(trace), trace[-3800:]
        assert "teaching=1" in trace and checkpoints()[-1][2] == "Start", trace[-3800:]
        return play, route, data
    witness = COMPACT.search(trace)
    assert witness and witness[1] == data["run"] and witness[2] == str(route.mission_id), trace[-4600:]
    primary, alternate, room_count = map(int, witness.groups()[4:])
    if EXPECTED_PATH:
        assert primary == EXPECTED_PATH, witness.groups()
    assert room_count == len(data["rooms"]), (witness.groups(), data["rooms"])
    if CARD == "LioraGenerated":
        if SCENARIO in ("RenderedFloorArrival", "RenderedGatePreview"):
            assert alternate > 0 and room_count > max(primary, alternate), witness.groups()
        else:
            assert primary + 4 == room_count and alternate == primary and room_count in (16, 17), witness.groups()
        objective_actor = objective_gate(play)
        final_gate, = [name for name, gate in live_gates(play).items() if gate == objective_actor]
        expected_gates = {final_gate}
        if primary == 18:
            blocking_gate = "Rescue.Liora.Connection.SharedVariableToApproach"
            expected_gates.add(blocking_gate)
            puzzle = actor(play[0], unreal.GirlSaviorExpeditionPuzzle)
            actors = live_gates(play)
            assert str(puzzle.gate_connection_id) == blocking_gate and actors[blocking_gate] != actors[final_gate]
            assert not puzzle.is_solved()
            mark(leg + "BlockingGate", {"puzzle": str(puzzle.puzzle_id), "room": str(puzzle.room_id),
                                        "blockingGate": blocking_gate, "finalGate": final_gate,
                                        "puzzleActor": puzzle.get_path_name(),
                                        "gateActors": {key: value.get_path_name() for key, value in actors.items()}})
        assert set(data["gates"]) == expected_gates and not any(data["gates"].values()), data["gates"]
    else:
        assert alternate == 0 and room_count == primary + 3, witness.groups()
    data["bag"] = ui(play)["bag"]
    data["marker"] = checkpoints()[-1]
    assert data["marker"][2] == "Start.SafePocket", data["marker"]
    data["compact"] = {"profile": witness[3], "revision": int(witness[4]),
                       "primary": primary, "alternate": alternate, "rooms": room_count}
    mark(leg + "Arrival", data)
    return play, route, data


def complete_lesson(play, route, data):
    global CARD
    encounter = actor(play[0], unreal.GirlSaviorCombatEncounter)
    rooms = {str(room.room_id): room for room in encounter.get_editor_property("rooms")}
    introductions = []
    for role in ("Pursuer", "Shooter", "Charger"):
        room_id = f"Rescue.Liora.Intro{role}"
        target = rooms[room_id].get_actor_location()
        label = f"Enter the authored {role} lesson"
        if complete(path_to(play, target)):
            yield from reach(play, target, label)
        else:
            yield from walk(play, target, label)
        committed = re.compile(rf"commit group=\d+ room={re.escape(room_id)} .* intro=1 .* actual=1 ")
        event = yield from wait(lambda: committed.search(log()[mission_log_start:]),
                                f"{role} lesson introduction", 10)
        introductions.append({"role": role, "event": event[0]})
        if SCENARIO == "RenderedLessonAssisted":
            ready = lambda: not visible_enemies(play, 2100)
            yield from shoot_and_move(play, target, 170, ready, time.monotonic() + 6)
    early = "Rescue.Liora.EarlyExit"
    yield from reach(play, rooms[early].get_actor_location(), "Reach the qualifying lesson checkpoint")
    checkpoint = checkpoints()[-1]
    assert checkpoint[0] == data["run"] and checkpoint[1] == "1" and checkpoint[2].startswith(early), checkpoint
    mark("QualifiedLessonCheckpoint", {"room": early, "marker": checkpoint, "introductions": introductions})
    yield from settle(play, route.early_extraction, "AuthoredLessonRetreat")
    CARD = "LioraGenerated"
    _, _, next_run = yield from compact_departure("QualifiedRetry")
    assert next_run["run"] != data["run"]
    mark("LessonUnlocksGeneration", {"authored": data["run"], "generated": next_run["run"],
                                    "compact": next_run["compact"], "marker": next_run["marker"]})


def survey_with_input(play, route, data, retreat_early):
    points = survey_points(route)
    gate = objective_gate(play)
    assert not gate.is_open(), data
    ids = [str(point.get_editor_property("source_id")) for point in points]
    assert ids == ["Reconnaissance.Borderland.Marker.First", "Reconnaissance.Borderland.Marker.Second"], ids
    yield from leave_ward(play, route, "Survey")
    yield from reach(play, interaction_center(points[1]), "Reach second landmark before first")
    yield from wait(lambda: has_text(play, "Сначала активируйте первый ориентир"),
                    "Second landmark refuses out of order", 7)
    before = bank_state()
    yield from interact(play, "Attempt second before first")
    yield from delay(0.35)
    assert progress(play, 0) and bank_state() == before and not gate.is_open(), hud(play)
    mark("SurveyOutOfOrderRejected", {"sources": ids, "hud": hud(play), "gateOpen": gate.is_open(), "banks": before})
    yield from landmark(play, points[0], "SurveyFirst", 1, gate)
    if retreat_early:
        assert not gate.is_open()
        yield from extract(play, route.early_extraction, "SurveyEarly", False)
    else:
        yield from finish_survey(play, route)


def retain_active_banks(name, play, route):
    expected = bank_state()
    directory = OUT / name / "Banks"
    directory.mkdir(parents=True, exist_ok=False)
    for filename, state in expected.items():
        target = directory / filename
        shutil.copyfile(SAVED / "SaveGames" / filename, target)
        assert hashlib.sha256(target.read_bytes()).hexdigest() == state["sha256"], filename
    data = {"profile": PROFILE, "mission": str(route.mission_id), "map": MISSION,
            "marker": checkpoints()[-1], "banks": expected, "bag": ui(play)["bag"],
            "gates": {key: gate.is_open() for key, gate in live_gates(play).items()}}
    (directory.parent / "Fixture.json").write_text(json.dumps(data, ensure_ascii=False, indent=2), encoding="utf-8")
    if name in ("LioraGateClosed", "LioraBeforeCharge", "LioraObjectiveVerified"):
        saved = {**snapshot(play, route), **data, "run": data["marker"][0]}
        (directory.parent / "Result.json").write_text(
            json.dumps({"samples": {"ActiveSnapshot": saved}}, ensure_ascii=False, indent=2), encoding="utf-8")
    mark(name, data)


def shoot_and_move(play, center, radius, ready, deadline):
    shots = 0
    fire_until = 0.0
    next_shot = 0.0
    start = time.monotonic()
    apply_stimulus = SCENARIO in ("RenderedFinishAssisted", "RenderedLessonAssisted", "RenderedChargeAssist")
    try:
        while not ready() and time.monotonic() < deadline:
            assert state(MISSION) == play and play[1].get_gameplay_input_available(), hud(play)
            now = time.monotonic()
            position = play[2].get_actor_location()
            angle = (now - start) * 1.95
            goal = center + unreal.Vector(radius * math.cos(angle), radius * math.sin(angle), 0)
            direction = goal - position
            if math.hypot(direction.x, direction.y) > 40:
                command(play, f"GirlSavior.TestFeedback WalkWorld {direction.x:.5f} {direction.y:.5f}")
            if fire_until and now >= fire_until:
                command(play, "GirlSavior.TestFeedback Fire Up")
                fire_until = 0.0
            if not fire_until and now >= next_shot:
                enemies = visible_enemies(play, 2100)
                if enemies:
                    target = min(enemies, key=lambda enemy: ("SHOOTER" not in str(enemy.definition.role),
                                    distance_2d(enemy.get_actor_location(), position)))
                    if apply_stimulus:
                        damage = target.get_damage_receiver()
                        if damage.try_apply_damage(unreal.GirlSaviorDamageKind.DIRECT_PROJECTILE, 1000.0):
                            REPORT.setdefault("combatStimuli", []).append(
                                {"actor": target.get_name(), "role": str(target.definition.role),
                                 "remainingAlive": damage.is_alive()})
                        next_shot = now + 0.12
                        yield
                        continue
                    aim = target.get_actor_location()
                    command(play, f"GirlSavior.TestFeedback Aim {aim.x:.3f} {aim.y:.3f}")
                    command(play, "GirlSavior.TestFeedback Fire Down")
                    fire_until = now + 0.09
                    next_shot = now + 0.22
                    shots += 1
            yield
    finally:
        if fire_until and state(MISSION) == play:
            command(play, "GirlSavior.TestFeedback Fire Up")
    return shots


def finish_liora(play, route, gate, branch):
    portal = interaction_center(route.rescue_portal)
    yield from reach(play, portal, "Liora walks into the rescue portal")
    extent = route.rescue_portal.get_editor_property("interaction_volume").get_scaled_box_extent()
    radius = min(extent.x, extent.y) * 0.55
    ready = lambda: not visible_enemies(play, 1550)
    cleared = yield from shoot_and_move(play, portal, radius, ready, time.monotonic() + 14)
    mark("LioraApproachCombat", {"shots": cleared, "hud": hud(play), "radius": radius})
    yield from wait(lambda: has_text(play, "Активировать портал эвакуации"), "Liora portal prompt", 8)
    before = len(checkpoints())
    yield from interact(play, "Activate Liora's portal")
    yield from wait(lambda: any(trigger == "2" for _, trigger, _ in checkpoints()[before:]),
                    "Liora checkpoint before charge", 10)
    retain_active_banks("LioraBeforeCharge", play, route)
    shots = yield from shoot_and_move(play, portal, radius, gate.is_open, time.monotonic() + 85)
    completed = [(run, marker) for run, trigger, marker in checkpoints()[before:] if trigger == "3"]
    assert gate.is_open() and len(completed) == 1, (hud(play), completed, shots)
    mark("LioraRescued", {"branch": branch, "checkpoint": completed[0], "gateOpen": True,
                         "shots": shots, "hud": hud(play), "bag": ui(play)["bag"]})
    retain_active_banks("LioraObjectiveVerified", play, route)
    mark("LioraUnlockedAbyssSurface", gate_readback(play, gate))
    yield from gate_state(play, *graph(play), gate, True, "LioraOpenedFinalGate")
    modules, adjacent = graph(play)
    origin, destination, _, _ = final_gate_endpoints(play, gate)
    yield from walk_seam(play, modules, adjacent, destination, origin, "GenuineOpenGateReturn")
    yield from walk_seam(play, modules, adjacent, origin, destination, "GenuineOpenGateOutward")
    _, _, seam, normal = seam_geometry(modules, adjacent, origin, destination)
    yield from staged_pursuit(play, gate, modules, adjacent, seam, normal)
    label = f"Liora{branch}Final"
    yield from settle(play, route.final_extraction, label)
    settlement = REPORT["samples"][label + "Settlement"]
    assert "Героиня теперь в лагере" in settlement["visible"] and "Лиора" in settlement["visible"], settlement


def liora_leg(play, route, finish=False):
    yield from leave_ward(play, route, "Liora")
    modules, adjacent = graph(play)
    fork = "Rescue.Liora.Fork"
    arena = "Supply.Storage"
    early = "Rescue.Liora.EarlyExit"
    own = f"Rescue.Liora.{BRANCH}Shooter"
    other = f"Rescue.Liora.{'Risk' if BRANCH == 'Quiet' else 'Quiet'}Shooter"
    own = next(n for n in adjacent[fork] if n.startswith("Rescue.Liora." + BRANCH))
    other = next(n for n in adjacent[fork] if n.startswith("Rescue.Liora." + ("Risk" if BRANCH == "Quiet" else "Quiet")))
    gate = objective_gate(play)
    assert not gate.is_open() and arena == nearest(modules, interaction_center(route.rescue_portal))
    start = nearest(modules, play[2].get_actor_location())
    approach = shortest(adjacent, start, fork)
    for leg in (own, other):
        assert leg in adjacent[fork], adjacent[fork]
    chosen_graph = {room: {neighbor: edge for neighbor, edge in linked.items() if neighbor != other}
                    for room, linked in adjacent.items() if room != other}
    path = shortest(chosen_graph, fork, arena)
    assert path and path[1] == own and other not in path, path
    mark("LioraBranchPlan", {"branch": BRANCH, "path": path, "gateOpen": gate.is_open(),
                            "portal": vector(interaction_center(route.rescue_portal))})
    host = next(n for n in approach if ".SpurHost." in n)
    detour = shortest(adjacent, host, next(n for n in adjacent if ".Detour." in n and n.endswith(".End")))
    assert len(detour) == 4 and len(adjacent[detour[-1]]) == 1
    yield from walk_path(play, modules, adjacent, shortest(adjacent, start, host), "Walk to first detour")
    yield from walk_path(play, modules, adjacent, detour, "Explore detour")
    yield from capture(play, "OptionalPuzzle")
    mark("VisitedSpur", {"path": detour, "checkpoint": checkpoints()[-1]})
    yield from walk_path(play, modules, adjacent, list(reversed(detour)), "Leave detour")
    yield from walk_path(play, modules, adjacent, shortest(adjacent, host, fork), "Liora approach")
    yield from walk_path(play, modules, adjacent, path, f"Liora {BRANCH} to rescue arena")
    assert not gate.is_open()
    if finish:
        retain_active_banks("LioraArenaEntry", play, route)
        yield from finish_liora(play, route, gate, BRANCH)
        return
    yield from capture(play, f"Liora{BRANCH}RescueArena")
    yield from walk_path(play, modules, adjacent, list(reversed(path)), f"Liora retreat from {BRANCH}")
    yield from walk_path(play, modules, adjacent, shortest(adjacent, fork, early), "Liora early exit")
    assert not gate.is_open()
    mark("LioraRetreatedClosedGate", {"branch": BRANCH, "path": path, "gateOpen": gate.is_open(),
                                     "checkpoint": checkpoints()[-1], "hud": hud(play)})
    yield from settle(play, route.early_extraction, f"Liora{BRANCH}Retreat")


def compact_continue():
    global MODE, snapshot
    MODE = "MenuContinue" if SCENARIO == "RenderedMenu" else "TableContinue"
    saved_report = json.loads(Path(os.environ["GS33_PRIOR"]).read_text(encoding="utf-8-sig"))
    samples = saved_report["samples"]
    saved = samples.get("ActiveSnapshot") or samples.get("FirstArrival") or samples["RestoredPaused"]
    live_snapshot = snapshot
    if not any("footprint" in room for room in saved.get("rooms", {}).values()):
        snapshot = prior_snapshot
    try:
        yield from continue_saved()
    finally:
        snapshot = live_snapshot
    play = state(saved["map"])
    if "bag" in saved:
        assert ui(play)["bag"] == saved["bag"], (saved["bag"], ui(play)["bag"])
    mark("RestoredCompactState", {"run": saved["run"], "marker": saved.get("marker"),
                                 "bag": ui(play)["bag"], "banks": bank_state()})


exec(compile(Path(os.environ["GS43_PROBE"]).read_text(encoding="utf-8-sig"), "FloorWitness.py", "exec"), globals())

def main40():
    project_dir = unreal.Paths.convert_relative_path_to_full(unreal.SystemLibrary.get_project_directory())
    actual = Path(project_dir).resolve()
    assert actual == PROJECT.parent and REPORT["engine"].startswith("5.9.0-61469031"), (actual, REPORT)
    assert SAVED.is_relative_to(OUT / "User") and not LEVELS.is_in_play_in_editor()
    args = unreal.SystemLibrary.get_command_line()
    assert not any(term in args.casefold() for term in
                   ("-nullrhi", "extendedtorch", "fixedtestexpedition", "mediumrooms", "expeditionseed"))
    expected_map = MAIN_MENU if SCENARIO in ("RenderedMenu", "RenderedChargeAssist") else CAMP
    assert EDITOR.get_editor_world().get_path_name().startswith(expected_map + ".")
    REPORT.update(projectPath=str(PROJECT), args=args, before=bank_state(), card=CARD,
                  scenario=SCENARIO, branch=BRANCH, expectedPath=EXPECTED_PATH)
    write()
    if SCENARIO in ("RenderedFloorArrival", "RenderedAbyssFloor", "RenderedAbyssGate", "RenderedGatePreview"):
        assert unreal.load_asset(ABYSS_MATERIAL) and unreal.load_asset(ABYSS_WALL) and unreal.load_asset(ABYSS_GATE)
        unreal.SystemLibrary.execute_console_command(EDITOR.get_editor_world(), "Agent.WaitForAsyncWork 90")
        yield from delay(0.7)
    LEVELS.editor_request_begin_play_with_settings(LEVELS.get_play_settings())
    if SCENARIO == "RenderedChargeAssist":
        previous = json.loads(Path(os.environ["GS33_PRIOR"]).read_text(encoding="utf-8-sig"))
        play, route, gate = yield from door_cold_continue(previous["samples"]["ActiveSnapshot"], False)
        modules, adjacent = graph(play)
        origin, destination, _, _ = final_gate_endpoints(play, gate)
        _, _, seam, normal = seam_geometry(modules, adjacent, origin, destination)
        yield from closed_isometric_views(play, gate, seam, normal)
        yield from finish_liora(play, route, gate, BRANCH)
    elif SCENARIO in ("RenderedMenu", "RenderedTable"):
        previous = json.loads(Path(os.environ["GS33_PRIOR"]).read_text(encoding="utf-8-sig"))
        active = previous["samples"].get("ActiveSnapshot", {})
        if "marker" in active and active.get("gates") and "Liora" in active.get("mission", ""):
            yield from door_cold_continue(active)
        else:
            yield from compact_continue()
        saved_stone = previous["samples"].get("StoneArrival")
        if saved_stone:
            play = state(saved_stone["map"])
            stone = stone_components(play)
            assert stone == saved_stone["rooms"], (stone, saved_stone["rooms"])
            assert not FLOOR_SEED.search(log()), log()[-3500:]
            yield from floor_view(play, "RestoredBaseTorch")
            mark("RestoredStone", {"seed": saved_stone["seed"], "sameRoomMaterialsTransformsAndWallMeshes": True,
                                   "run": saved_stone["run"], "view": view_info(play)})
            yield from entry_wall_comparison(play)
            if os.environ.get("GS43_WARNING_AFTER_RESUME") == "1":
                yield from open_area_warning(play)
    else:
        play, route, data = yield from compact_departure()
        if SCENARIO == "RenderedAbyssFloor":
            yield from abyss_route(play, route, data)
        elif SCENARIO == "RenderedAbyssGate":
            yield from abyss_gate_route(play, route, data)
        elif SCENARIO == "RenderedGatePreview":
            gate = objective_gate(play)
            modules, adjacent = graph(play)
            origin, destination, _, _ = final_gate_endpoints(play, gate)
            _, _, seam, normal = seam_geometry(modules, adjacent, origin, destination)
            yield from detail_views(play, seam, normal)
            mark("AlternateGate", {"seed": int(FLOOR_SEED.search(log())[1]), **gate_readback(play, gate)})
            mark("VisualStaging", {"entry": "Camp Table", "placement": "hero repositioned for the visual samples"})
            yield from closed_isometric_views(play, gate, seam, normal)
            yield from staged_gate_views(play, gate, seam, normal)
        elif SCENARIO == "RenderedFloorArrival":
            verify_stone_arrival(play, data)
            anomaly = os.environ.get("GS44_ANOMALY")
            if os.environ.get("GS44_CAMERA_WALL_OVERLAP") == "1":
                yield from camera_wall_overlap(play, data)
                if os.environ.get("GS44_CAMERA_WALL_REGRESSION") == "1":
                    yield from camera_wall_regression(play, route)
            elif anomaly:
                yield from anomaly_comparison(play, data, anomaly)
            else:
                yield from entry_wall_comparison(play)
        elif SCENARIO in ("RenderedLesson", "RenderedLessonAssisted"):
            yield from complete_lesson(play, route, data)
        elif SCENARIO in ("RenderedBranches", "RenderedFinish", "RenderedFinishAssisted"):
            yield from liora_leg(play, route, SCENARIO != "RenderedBranches")
        elif SCENARIO in ("RenderedSurvey", "RenderedRetreat"):
            yield from survey_with_input(play, route, data, SCENARIO == "RenderedRetreat")
    REPORT["after"] = bank_state()
    REPORT["verified"] = True


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
witness = main40()
callback = unreal.register_slate_post_tick_callback(finalize_tick)

