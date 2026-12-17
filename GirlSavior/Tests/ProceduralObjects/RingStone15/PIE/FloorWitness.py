"""Step 44 observations layered on the retained Expedition Table playthrough."""
from hashlib import sha256
from struct import pack, unpack_from

ABYSS_MATERIAL = "/Game/Art/Materials/Expeditions/MI_AbyssFloor.MI_AbyssFloor"
ABYSS_WALL = "/Game/Art/Materials/Expeditions/MI_AbyssWall.MI_AbyssWall"
ABYSS_GATE = "/Game/Art/Materials/Expeditions/MI_AbyssDoor.MI_AbyssDoor"
FLOOR_SEED = re.compile(r"Runtime Table departure admitted .*? rooms=\d+ spurs=\d+ seed=(-?\d+)")


prior_capture = capture


def capture(play, name):
    if SCENARIO in ("RenderedFloorArrival", "RenderedAbyssFloor", "RenderedAbyssGate", "RenderedGatePreview") and name == "FirstTable":
        return
    if SCENARIO in ("RenderedFloorArrival", "RenderedAbyssFloor", "RenderedAbyssGate", "RenderedGatePreview", "RenderedMenu", "RenderedTable") and name in (
            "FirstBaseTorch", "RestoredBaseTorch"):
        barriers = []
        for _ in range(2):
            before = len(log())
            command(play, "Agent.WaitForAsyncWork 180")
            result = yield from wait(lambda: re.search(r'Agent.WaitForAsyncWork (\{[^\n]+\})', log()[before:]),
                                     "rendered shader and asset compilation report", 10)
            barrier = json.loads(result[1])
            assert barrier["complete"], barrier
            barriers.append(barrier)
            yield from delay(0.75)
        mark(name + "ShaderBarrier", barriers)
        assert state(MISSION) == play
    yield from prior_capture(play, name)


def go_live():
    def readiness():
        current = state(MISSION)
        if current:
            encounters = G.get_all_actors_of_class(current[0], unreal.GirlSaviorCombatEncounter)
            if (len(encounters) == 1 and encounters[0].get_hero() == current[2]
                    and current[1].get_gameplay_input_available()):
                return current
        if state(CAMP):
            recent = log()[mission_log_start:]
            if "Expedition recovery RunId=" in recent:
                raise AssertionError("Expedition returned before release: " + recent[-5000:])
        return None

    play = yield from wait(readiness, "fresh bound hero and gameplay input in expedition", 55)
    command(play, "GirlSavior.TestFeedback Viewport 1280 720")
    command(play, "GirlSavior.TestFeedback Focus Background")
    command(play, "GirlSavior.TestFeedback MeasureView")
    yield from wait(lambda: state(MISSION) == play and play[1].can_use_gameplay_input(),
                    "valid expedition viewport and focus", 10)
    return play


def view_info(play):
    camera = play[1].player_camera_manager
    rotation = camera.get_camera_rotation()
    return {"world": play[0].get_path_name(), "pawn": vector(play[2].get_actor_location()),
            "camera": vector(camera.get_camera_location()),
            "cameraRotation": [rotation.pitch, rotation.yaw, rotation.roll],
            "fov": camera.get_fov_angle(), "clientViewport": list(play[1].get_viewport_size())}


def png_size(file):
    return unpack_from(">2I", file.read_bytes(), 16)


def floor_view(play, key):
    before = view_info(play)
    yield from capture(play, key)
    if key in REPORT["captures"]:
        mark(key + "View", {**before, "captureSize": png_size(Path(REPORT["captures"][key]))})


def wall_mesh_evidence(surface):
    vertices, indices, _, _, _ = unreal.ProceduralMeshLibrary.get_section_from_procedural_mesh(surface, 0)
    assert vertices and indices and len(indices) % 3 == 0, surface
    geometry = sha256()
    for vertex in vertices:
        geometry.update(pack(">ddd", vertex.x, vertex.y, vertex.z))
    geometry.update(pack(f">{len(indices)}I", *indices))
    return {"vertices": len(vertices), "triangles": len(indices) // 3, "meshSHA256": geometry.hexdigest()}


def stone_components(play):
    layouts = graph(play)[0]
    rows = {}
    for room_id, module in layouts.items():
        components = [part for part in module.get_components_by_class(unreal.StaticMeshComponent)
                      if part.get_name() == "Floor" or part.get_name().startswith("Floor_")]
        assert len(components) == 1, (room_id, [part.get_name() for part in
                                               module.get_components_by_class(unreal.StaticMeshComponent)])
        floor = components[0]
        material = floor.get_material(0)
        surfaces = module.get_components_by_class(unreal.ProceduralMeshComponent)
        assert len(surfaces) == 4, (room_id, [part.get_name() for part in surfaces])
        walls = []
        for surface in surfaces:
            wall_material = surface.get_material(0)
            wall_path = wall_material.get_path_name() if wall_material else None
            assert wall_path == ABYSS_WALL, (room_id, surface.get_name(), wall_path)
            rotation = surface.get_world_rotation()
            walls.append({"material": wall_path, "collision": str(surface.get_collision_enabled()),
                          "centre": vector(surface.get_world_location()),
                          "rotation": [rotation.pitch, rotation.yaw, rotation.roll],
                          "sections": surface.get_num_sections(),
                          **wall_mesh_evidence(surface),
                          "hiddenInGame": surface.get_editor_property("hidden_in_game")})
        walls.sort(key=lambda wall: wall["centre"])
        assert all(wall["sections"] == 1 and not wall["hiddenInGame"] and "NO_COLLISION" in wall["collision"]
                   for wall in walls), (room_id, walls)
        rows[room_id] = {"material": material.get_path_name() if material else None,
                         "collision": str(floor.get_collision_enabled()), "centre": vector(floor.get_world_location()),
                         "footprint": [module.footprint_in_grid_steps.x, module.footprint_in_grid_steps.y],
                         "hiddenInGame": floor.get_editor_property("hidden_in_game"),
                         "scale": vector(floor.get_world_scale()), "walls": walls}
    return rows


def trap_components(play):
    result = {}
    for trap in G.get_all_actors_of_class(play[0], unreal.GirlSaviorBetrayingFloor):
        result[trap.get_path_name()] = {
            part.get_name(): [part.get_material(slot).get_path_name() for slot in range(part.get_num_materials())
                              if part.get_material(slot)]
            for part in trap.get_components_by_class(unreal.StaticMeshComponent)
        }
    return result


def seam_geometry(modules, adjacent, origin, destination):
    link, side = adjacent[origin][destination]
    seam = link.insert_actor.get_actor_location()
    delta = center(modules, destination) - center(modules, origin)
    normal = delta / distance_2d(center(modules, destination), center(modules, origin))
    return link, side, seam, normal


def projection(vec, normal):
    return vec.x * normal.x + vec.y * normal.y


def movement(play):
    return play[2].get_movement_component()


def walk_step(play, normal):
    command(play, f"GirlSavior.TestFeedback WalkWorld {normal.x:.5f} {normal.y:.5f}")


def dash_seam(play, seam, normal, label):
    hero = play[2]
    move = movement(play)
    yield from delay(0.20)
    yield from wait(lambda: move.get_dash_cooldown_remaining() <= 0.0, label + " dash cooldown", 4)
    start = hero.get_actor_location()
    command(play, "GirlSavior.TestFeedback DashKey Down")
    active = False
    try:
        until = time.monotonic() + 0.38
        while time.monotonic() < until:
            assert state(MISSION) == play
            walk_step(play, normal)
            active = active or move.is_dashing()
            if active and not move.is_dashing():
                break
            yield
    finally:
        command(play, "GirlSavior.TestFeedback DashKey Up")
    position = hero.get_actor_location()
    distance = projection(position - start, normal)
    from_plane = projection(start - seam, normal)
    to_plane = projection(position - seam, normal)
    report = {"start": vector(start), "end": vector(position), "fromPlaneCm": from_plane,
              "toPlaneCm": to_plane, "travelCm": distance, "wasDashing": active,
              "cooldownRemaining": move.get_dash_cooldown_remaining(),
              "grounded": move.is_moving_on_ground(), "hud": hud(play)}
    REPORT["inputs"].append([label, "Mapped Left Shift DashKey with existing movement action"])
    mark(label + "Dash", report)
    return (active or report["cooldownRemaining"] > 0) and from_plane < -30 and to_plane > 50 and report["grounded"]


def test_seam(play, modules, adjacent, origin, destination, label, check_jamb=False):
    link, side, seam, normal = seam_geometry(modules, adjacent, origin, destination)
    near, far = seam - normal * 105, seam + normal * 200
    start_loc = play[2].get_actor_location()
    yield from walk(play, seam - normal * 325, label + " straight approach", 35)
    yield from walk(play, near, label + " near side", 24)
    yield from delay(0.14)
    before = play[2].get_actor_location()
    yield from floor_view(play, label + "Near")
    yield from walk(play, far, label + " direct grounded walk", 50)
    after = play[2].get_actor_location()
    assert projection(before - seam, normal) < -35 and projection(after - seam, normal) > 85
    yield from floor_view(play, label + "Far")
    yield from walk(play, seam + normal * 105, label + " line up reverse dash", 22)
    reverse = unreal.Vector(-normal.x, -normal.y, -normal.z)
    crossed = yield from dash_seam(play, seam, reverse, label + "Reverse")
    if not crossed:
        yield from walk(play, near, label + " reverse grounded walk", 45)
    yield from delay(0.26)
    yield from floor_view(play, label + "Return")
    mark(label, {"connection": str(link.connection_id), "origin": origin, "destination": destination,
                 "originOpening": side, "threshold": vector(seam), "direction": vector(normal),
                 "firstApproachStart": vector(start_loc), "beforeWalk": vector(before), "afterWalk": vector(after),
                 "distanceCm": projection(after - before, normal), "walkVerified": True, "reverseDashVerified": crossed})
    if check_jamb:
        tangent = unreal.Vector(-normal.y, normal.x, 0)
        yield from walk(play, seam - normal * 350, label + " set back for jamb", 45)
        yield from walk(play, seam - normal * 330 + tangent * 240, label + " align with jamb", 36)
        until = time.monotonic() + 0.85
        while time.monotonic() < until:
            walk_step(play, normal)
            yield
        stopped = play[2].get_actor_location()
        gap = projection(stopped - seam, normal)
        assert -155 < gap < -25 and movement(play).is_moving_on_ground(), (label, gap, stopped)
        REPORT["inputs"].append([label + " Jamb", "Movement action aimed into solid jamb"])
        mark(label + "Jamb", {"targetSideCm": 240, "stopFromSeamCm": projection(stopped - seam, normal),
                              "stopLateralCm": projection(stopped - seam, tangent), "stop": vector(stopped),
                              "grounded": movement(play).is_moving_on_ground()})
        yield from floor_view(play, label + "Jamb")
        yield from walk(play, seam - normal * 365 + tangent * 240, label + " back away from jamb", 47)
        yield from walk(play, seam - normal * 365, label + " restore centerline", 48)
    return crossed


def capped_side(play, data, modules, adjacent, first, second):
    _, _, seam, open_direction = seam_geometry(modules, adjacent, first, second)
    normal = unreal.Vector(-open_direction.x, -open_direction.y, -open_direction.z)
    midpoint = center(modules, first)
    half = distance_2d(midpoint, seam)
    boundary = midpoint + normal * half
    yield from walk(play, boundary - normal * 295, "Approach solid capped wall", 35)
    start = play[2].get_actor_location()
    until = time.monotonic() + 0.95
    while time.monotonic() < until:
        walk_step(play, normal)
        yield
    end = play[2].get_actor_location()
    gap = projection(boundary - end, normal)
    assert 25 < gap < 155 and movement(play).is_moving_on_ground(), (start, end, gap)
    assert len(adjacent[first]) == 1, (first, adjacent[first])
    mark("CappedWall", {"room": first, "sizeM": data["rooms"][first]["footprint"],
                        "attemptedNormal": vector(normal), "start": vector(start),
                        "end": vector(end), "gapToPerimeterCm": gap})
    yield from floor_view(play, "CappedWall")
    tangent = unreal.Vector(-normal.y, normal.x, 0)
    yield from walk(play, boundary - normal * 175 + tangent * (half - 175), "Approach solid corner", 45)
    yield from delay(0.24)
    yield from floor_view(play, "SolidCornerNear")
    yield from walk(play, boundary - normal * 620, "Step away from foreground wall", 35)
    yield from delay(0.38)
    yield from floor_view(play, "SolidWallAfterWithdrawal")
    yield from walk(play, midpoint, "Return from capped wall", 70)


def probe_installed_cap(play, modules, adjacent, room_id):
    candidates = [cap for cap in live_layout(play).wall_caps if cap.wall_actor
                  and shortest(adjacent, room_id, str(cap.opening.room_instance_id))]
    if not candidates:
        mark("InstalledCap", {"verified": False, "reason": "No reachable wall cap in the resolved layout"})
        return
    cap = min(candidates, key=lambda elem: len(shortest(adjacent, room_id, str(elem.opening.room_instance_id))))
    cap_room = str(cap.opening.room_instance_id)
    route = shortest(adjacent, room_id, cap_room)
    yield from walk_path(play, modules, adjacent, route, "Reach installed wall cap")
    bounds = cap.wall_actor.get_actor_location()
    delta = bounds - center(modules, cap_room)
    normal = unreal.Vector(delta.x, delta.y, 0) / math.hypot(delta.x, delta.y)
    yield from walk(play, bounds - normal * 300, "Approach installed wall cap", 42)
    until = time.monotonic() + 0.9
    while time.monotonic() < until:
        walk_step(play, normal)
        yield
    stopped = play[2].get_actor_location()
    gap = projection(bounds - stopped, normal)
    mark("InstalledCap", {"room": cap_room, "opening": str(cap.opening.opening_id), "verified": 25 < gap < 155,
                          "actor": cap.wall_actor.get_path_name(), "target": vector(bounds),
                          "stop": vector(stopped), "gapCm": gap})
    yield from floor_view(play, "InstalledWallCap")
    assert 25 < gap < 155 and movement(play).is_moving_on_ground(), (cap_room, bounds, gap)
    yield from walk(play, bounds - normal * 390, "Withdraw from installed wall cap", 52)
    yield from walk_path(play, modules, adjacent, list(reversed(route)), "Return from installed wall cap")


def observe_warning(play, goal, retreat, label):
    presenter = actor(play[0], unreal.GirlSaviorCombatFeedbackPresenter)
    trace = []
    yield from walk(play, goal, label + " warning overlap approach", 55)
    limit = time.monotonic() + 6
    capture_count = 0
    warning_peak = 0
    while time.monotonic() < limit and capture_count < 2:
        assert state(MISSION) == play
        active = presenter.get_active_warning_count()
        warning_peak = max(warning_peak, active)
        if active:
            capture_count += 1
            enemies = [dict(role=str(e.definition.role), position=vector(e.get_actor_location()))
                       for e in visible_enemies(play, 1650) if e.definition]
            key = label + str(capture_count)
            trace.append({"capture": key, "activeBeforeScreenshot": active, "enemies": enemies,
                          "player": view_info(play),
                          "windups": presenter.get_cue_count(unreal.GirlSaviorFeedbackCue.WINDUP)})
            yield from floor_view(play, key)
            yield from delay(0.28)
        yield
    mark(label, {"activeWarningsPeak": warning_peak, "samples": trace, "retreatTarget": vector(retreat)})
    yield from walk(play, retreat, label + " grounded retreat", 55)
    mark(label + "Retreat", {"end": vector(play[2].get_actor_location()), **meter(play)})


def open_area_warning(play):
    modules, adjacent = graph(play)
    initial = nearest(modules, play[2].get_actor_location())
    next_room, = adjacent[initial]
    _, _, seam, toward_enemy = seam_geometry(modules, adjacent, initial, next_room)
    yield from walk(play, seam - toward_enemy * 210, "Line up live warning approach", 55)
    yield from observe_warning(play, seam + toward_enemy * 800, seam - toward_enemy * 220, "OpenAreaWarning")


def verify_stone_arrival(play, data):
    seed = FLOOR_SEED.search(log()[mission_log_start:])
    assert seed, log()[-3500:]
    runtime_rows = stone_components(play)
    caps = [{"room": str(cap.opening.room_instance_id), "opening": str(cap.opening.opening_id)}
            for cap in live_layout(play).wall_caps if cap.wall_actor]
    mark("StoneArrival", {"seed": int(seed[1]), "rooms": runtime_rows, "trapTiles": trap_components(play),
                          "view": view_info(play), "captureSize": png_size(OUT / "FirstBaseTorch.png"),
                          "map": data["map"], "run": data["run"], "installedCaps": caps})
    assert runtime_rows and all(row["material"] == ABYSS_MATERIAL for row in runtime_rows.values()), runtime_rows


def entry_wall_comparison(play):
    modules, adjacent = graph(play)
    room_id = "Supply.Entry"
    assert room_id in modules and len(adjacent[room_id]) == 1
    before = bank_state()
    initial = play[2].get_actor_location()
    midpoint = center(modules, room_id)
    goal = unreal.Vector(midpoint.x, midpoint.y + 680, initial.z)
    yield from walk(play, goal, "Move to the north wall inside Supply.Entry", 24)
    assert nearest(modules, play[2].get_actor_location()) == room_id
    yield from delay(0.52)
    yield from floor_view(play, "EntryNorthWall")
    yield from walk(play, initial, "Return to the arrival pose inside Supply.Entry", 35)
    assert bank_state() == before, (before, bank_state())


def camera_wall_overlap(play, data):
    modules, adjacent = graph(play)
    room_id = "Supply.Entry"
    assert data["rooms"][room_id]["footprint"] == [24, 24] and data["rooms"][room_id]["yaw"] == 0.0
    before = bank_state()
    initial = play[2].get_actor_location()
    midpoint = center(modules, room_id)
    centre = unreal.Vector(midpoint.x, midpoint.y, initial.z)
    for sign, side in ((1, "North"), (-1, "South")):
        normal = unreal.Vector(0, sign, 0)
        edge = centre + normal * 1200
        yield from walk(play, edge - normal * 325, side + " safe pocket approach", 22)
        yield from delay(0.55)
        yield from floor_view(play, side + "Approach")
        until = time.monotonic() + 0.96
        while time.monotonic() < until:
            walk_step(play, normal)
            yield
        yield from delay(0.55)
        stopped = play[2].get_actor_location()
        gap = projection(edge - stopped, normal)
        assert 70 < gap < 86 and movement(play).is_moving_on_ground(), (side, gap, stopped)
        assert nearest(modules, stopped) == room_id
        view = view_info(play)
        camera = unreal.Vector(*view["camera"])
        camera_before_side = projection(edge - camera, normal) > 0
        assert camera_before_side == (side == "North"), (side, view, edge)
        mark(side + "Contact", {"plane": vector(edge), "normal": vector(normal), "gapCm": gap,
                                "cameraOnSameSideAsHero": camera_before_side, **view})
        yield from floor_view(play, side + "Contact")
        corner = edge - normal * 100 + unreal.Vector(-1100, 0, 0)
        yield from walk(play, corner, side + " west corner", 22)
        yield from delay(0.55)
        yield from floor_view(play, side + "Corner")
        yield from walk(play, edge - normal * 540, side + " step back", 23)
        yield from delay(0.55)
        yield from floor_view(play, side + "Withdrawal")
    yield from walk(play, initial, "Return to the initial safe pocket pose", 28)
    assert bank_state() == before, (before, bank_state())


def camera_wall_regression(play, route):
    modules, adjacent = graph(play)
    start = nearest(modules, play[2].get_actor_location())
    entry, = adjacent[start]
    yield from leave_ward(play, route, "Liora")
    assert (yield from test_seam(play, modules, adjacent, start, entry, "EqualJoin", check_jamb=True))
    _, _, seam, normal = seam_geometry(modules, adjacent, start, entry)
    yield from observe_warning(play, seam + normal * 365, seam - normal * 260, "PursuerThresholdWarning")
    yield from approach_final_gate(play, modules, adjacent, start, take_approach_shot=True)


def anomaly_comparison(play, data, motif):
    modules, adjacent = graph(play)
    room_id = "Supply.Entry"
    assert room_id in modules and len(adjacent[room_id]) == 1
    before = bank_state()
    initial = play[2].get_actor_location()
    midpoint = center(modules, room_id)
    half_span = data["rooms"][room_id]["footprint"][0] * 50
    yaw = math.radians(data["rooms"][room_id]["yaw"] + 90)
    normal = unreal.Vector(math.cos(yaw), math.sin(yaw), 0)
    tangent = unreal.Vector(-normal.y, normal.x, 0)
    wall = unreal.Vector(midpoint.x, midpoint.y, initial.z) + normal * (half_span - 350)
    for sign, side in ((1, "Left"), (-1, "Right")):
        goal = wall + tangent * (395 * sign)
        yield from walk(play, goal, f"Normal Torch view of the {side.lower()} north bay", 23)
        assert nearest(modules, play[2].get_actor_location()) == room_id
        yield from delay(0.54)
        yield from floor_view(play, motif + side)
    mark("AnomalyFixture", {"seed": REPORT["samples"]["StoneArrival"]["seed"], "expectedMotif": motif,
                            "module": room_id, "localSide": "North", "worldNormal": vector(normal),
                            "approachFromWallCm": 350, "bayOffsetCm": 395, "banksUnchanged": bank_state() == before})
    assert bank_state() == before, (before, bank_state())


def isolate_gate_visual(play, gate):
    assert not gate.is_open()
    surface = gate_surface(gate)
    baseline = view_info(play)
    # Push both leaves into their jamb pockets without changing collision or the frame.
    surface.set_custom_primitive_data_float(1, 174.0)
    try:
        yield from delay(0.28)
        assert state(MISSION) == play and not gate.is_open()
        witness = view_info(play)
        assert all(abs(a - b) <= 1 for a, b in zip(baseline["camera"], witness["camera"])), (baseline, witness)
        yield from floor_view(play, "ClosedFinalGateDiagnosticLeafHidden")
    finally:
        surface.set_custom_primitive_data_float(1, 0.0)
    mark("ClosedFinalGateDiagnostic", {"diagnostic": "slot 1 moved only leaf vertices, then restored",
                                      "gateClosed": not gate.is_open(), "sameView": witness})


def gate_surface(gate):
    surface, = [part for part in gate.get_components_by_class(unreal.ProceduralMeshComponent)
                if part.component_has_tag("AbyssGate")]
    assert surface.get_material(0).get_path_name() == ABYSS_GATE
    return surface


def final_gate_endpoints(play, gate):
    link, = [item for item in live_layout(play).connections if item.insert_actor == gate]
    origin, destination = str(link.first.room_instance_id), str(link.second.room_instance_id)
    return origin, destination, str(link.first.opening_id), str(link.second.opening_id)


def gate_readback(play, gate):
    surface = gate_surface(gate)
    panel, = [part for part in gate.get_components_by_class(unreal.StaticMeshComponent)
              if part.get_name() == "DoorVisual"]
    material = surface.get_material(0).get_path_name()
    assert surface.is_visible() and surface.get_num_sections() == 1 and not panel.is_visible()
    assert "NO_COLLISION" in str(surface.get_collision_enabled()), surface
    bounds = gate.bounds
    response_channels = {"Pawn": unreal.CollisionChannel.ECC_PAWN,
                         "HeroProjectile": unreal.CollisionChannel.ECC_PROTOTYPE_PROJECTILE,
                         "EnemyProjectile": unreal.CollisionChannel.ECC_ENEMY_PROJECTILE,
                         "CombatOccluder": unreal.CollisionChannel.ECC_COMBAT_OCCLUDER}
    responses = {name: str(bounds.get_collision_response_to_channel(channel))
                 for name, channel in response_channels.items()}
    assert all("ECR_BLOCK" in response for response in responses.values()), responses
    expected_mode = "NO_COLLISION" if gate.is_open() else "QUERY_ONLY"
    assert expected_mode in str(bounds.get_collision_enabled()), (expected_mode, bounds.get_collision_enabled())
    mesh = wall_mesh_evidence(surface)
    assert mesh["triangles"] <= 5000, mesh
    actual_id, = [name for name, actor in live_gates(play).items() if actor == gate]
    return {"actor": gate.get_path_name(), "connection": actual_id,
            "endpoints": final_gate_endpoints(play, gate), "open": gate.is_open(),
            "material": material, "sections": 1, "surface": surface.get_name(),
            "cubeHidden": not panel.is_visible(), "surfaceCollision": str(surface.get_collision_enabled()),
            "gameplayCollision": str(bounds.get_collision_enabled()), "gameplayResponses": responses,
            "castsShadow": surface.get_editor_property("cast_shadow"), **mesh}


def expect_capture(play, name):
    yield from floor_view(play, name)
    assert name in REPORT["captures"], name
    write()


def closed_shot(play, seam, normal, mapped=True):
    world, _, hero = play
    assert projection(hero.get_actor_location() - seam, normal) < -225
    shots = []

    def impact(event):
        shots.append({"point": vector(event.point), "contact": str(event.contact_type),
                      "distanceFromGate": projection(event.point - seam, normal)})

    existing = {p.get_path_name() for p in G.get_all_actors_of_class(world, unreal.GirlSaviorTestProjectile)}
    dilation = G.get_global_time_dilation(world)
    target = seam + normal * 450
    try:
        G.set_global_time_dilation(world, .04)
        if mapped:
            command(play, f"GirlSavior.TestFeedback Aim {target.x:.3f} {target.y:.3f}")
            command(play, "GirlSavior.TestFeedback Fire Down")
        else:
            direction = target - hero.get_actor_location()
            command(play, f"GirlSavior.TestFeedback Shot {direction.x:.5f} {direction.y:.5f}")
        projectile = yield from wait(lambda: next((p for p in G.get_all_actors_of_class(world, unreal.GirlSaviorTestProjectile)
                                                    if p.get_owner() == hero and p.get_path_name() not in existing), None),
                                     "mapped pistol projectile before gate contact", 4, optional=True)
        if projectile:
            projectile.on_resolved_impact.add_callable(impact)
            yield from wait(lambda: bool(shots), "pistol gate impact", 5, optional=True)
    finally:
        if state(MISSION) == play:
            if mapped:
                command(play, "GirlSavior.TestFeedback Fire Up")
            G.set_global_time_dilation(world, dilation)
    hit = shots and "GEOMETRY" in shots[0]["contact"] and -42 < shots[0]["distanceFromGate"] < 0
    label = "MappedPistolBlocked" if mapped else "StagedPistolBlocked"
    mark(label, {"verified": bool(hit), "impacts": shots, "projectileSeen": bool(projectile),
                 "diagnostic": "slowed the clock; " + ("mapped fire input" if mapped else "existing direct Shot stimulus")})
    return bool(hit)


def staged_gate_views(play, gate, seam, normal):
    # The fixed isometric camera points the same way on both sides. Match a test camera
    # and keep the live hero's Torch in the scene to record both full faces of the gate.
    world, controller, hero = play
    original = hero.get_actor_location()
    earlier = bank_state()
    lateral = unreal.Vector(-normal.y, normal.x, 0)
    saved_time_scale = G.get_global_time_dilation(world)
    assert not gate.is_open()
    for sign, side in ((-1, "Near"), (1, "Rear")):
        hero_spot = seam + normal * (sign * 410) + lateral * (sign * 77)
        hero_spot.z = original.z
        hero.set_actor_location(hero_spot, False, True)
        camera_position = seam + normal * (sign * 620) + lateral * (sign * 100)
        camera_position.z = 250
        focus = seam + unreal.Vector(0, 0, 20)
        facing = unreal.MathLibrary.find_look_at_rotation(camera_position, focus)
        before = {item.get_path_name() for item in G.get_all_actors_of_class(world, unreal.CameraActor)}
        command(play, "Summon /Script/Engine.CameraActor")
        camera = yield from wait(lambda: next((item for item in G.get_all_actors_of_class(world, unreal.CameraActor)
                                                if item.get_path_name() not in before), None), "PIE witness camera", 5)
        camera.set_actor_location_and_rotation(camera_position, facing, False, True)
        camera.get_component_by_class(unreal.CameraComponent).set_field_of_view(56)
        controller.set_view_target_with_blend(camera, 0.0)
        try:
            yield from delay(0.32)
            actual_camera = controller.player_camera_manager.get_camera_location()
            assert distance_2d(actual_camera, camera_position) < 10, (actual_camera, camera_position)
            yield from expect_capture(play, side + "StagedClosed")
            G.set_global_time_dilation(world, .04)
            started = G.get_time_seconds(world)
            gate.set_open(True)
            yield from wait(lambda: G.get_time_seconds(world) - started >= .11, side + " gate in motion", 7)
            elapsed = G.get_time_seconds(world) - started
            assert .10 <= elapsed <= .23, elapsed
            yield from expect_capture(play, side + "StagedPartOpen")
            mark(side + "StagedMotion", {"gameSecondsAtCaptureRequest": elapsed, "timeDilation": .04})
            G.set_global_time_dilation(world, saved_time_scale)
            yield from delay(.55)
            yield from expect_capture(play, side + "StagedOpen")
        finally:
            G.set_global_time_dilation(world, saved_time_scale)
            gate.set_open(False)
            controller.set_view_target_with_blend(hero, 0.0)
            camera.destroy_actor()
    hero.set_actor_location(original, False, True)
    assert earlier == bank_state(), (earlier, bank_state())
    mark("StagedViews", {"diagnostic": "PIE camera, hero position, SetOpen and slow motion",
                         "bankBytesUnchanged": True, "gateRestoredClosed": not gate.is_open()})


def closed_isometric_views(play, gate, seam, normal):
    # Keep the normal game camera and stage the hero so the locked far room can be seen.
    hero = play[2]
    original = hero.get_actor_location()
    earlier = bank_state()
    assert not gate.is_open()
    try:
        for sign, side in ((1, "BackRoom"), (-1, "ApproachRoom")):
            target = seam + normal * (sign * 340)
            target.z = original.z
            hero.set_actor_location(target, False, True)
            yield from delay(.90)
            assert projection(hero.get_actor_location() - seam, normal) * sign > 325
            yield from expect_capture(play, side + "IsometricClosed340")
    finally:
        hero.set_actor_location(original, False, True)
    assert bank_state() == earlier and not gate.is_open()
    mark("StagedIsometricViews", {"diagnostic": "hero position only, normal camera and base Torch", "distanceCm": 340})


def staged_pursuit(play, gate, modules, adjacent, seam, normal):
    _, _, hero = play
    assert gate.is_open()
    origin, destination, _, _ = final_gate_endpoints(play, gate)
    original = hero.get_actor_location()
    candidates = [enemy for enemy in visible_enemies(play, 100000)
                  if enemy.definition and "PURSUER" in str(enemy.definition.role)
                  and enemy.get_controller()]
    if not candidates:
        mark("StagedPursuit", {"status": "open", "reason": "No living AI-controlled Pursuer near the gate"})
        return
    enemy = min(candidates, key=lambda actor: distance_2d(actor.get_actor_location(), original))
    enemy_original = enemy.get_actor_location()
    across = unreal.Vector(-normal.y, normal.x, 0)
    checks = []
    try:
        for sign, start, end in ((1, origin, destination), (-1, destination, origin)):
            enemy_start = seam - normal * (sign * 430) + across * 55
            enemy_start.z = enemy_original.z
            hero_start = seam - normal * (sign * 100)
            hero_start.z = original.z
            enemy.set_actor_location(enemy_start, False, True)
            hero.set_actor_location(hero_start, False, True)
            yield from walk_seam(play, modules, adjacent, start, end, "StagedOpenGate" + end)
            target = seam + normal * (sign * 400)
            yield from walk(play, target, "Make room beyond staged open gate", 58)
            crossed = yield from wait(lambda: projection(enemy.get_actor_location() - seam, normal) * sign > 50,
                                      "Pursuer follows through " + end, 6, optional=True)
            checks.append({"from": start, "to": end, "crossed": bool(crossed), "pursuer": enemy.get_name(),
                           "pursuerStart": vector(enemy_start), "pursuerEnd": vector(enemy.get_actor_location()),
                           "heroEnd": vector(hero.get_actor_location())})
            mark("StagedPursuit", {"diagnostic": "repositioned living AI after the genuine objective unlocked the gate",
                                   "bothDirections": all(row["crossed"] for row in checks) and len(checks) == 2,
                                   "crossings": checks})
    finally:
        if state(MISSION) == play:
            hero.set_actor_location(original, False, True)
            if unreal.SystemLibrary.is_valid(enemy) and enemy.get_damage_receiver().is_alive():
                enemy.set_actor_location(enemy_original, False, True)


def approach_final_gate(play, modules, adjacent, current_room, take_approach_shot=False):
    gate = objective_gate(play)
    final_link, = [link for link in live_layout(play).connections if link.insert_actor == gate]
    arena = str(final_link.first.room_instance_id)
    fork = "Rescue.Liora.Fork"
    branch_start = next(n for n in adjacent[fork] if n.startswith("Rescue.Liora." + BRANCH))
    other_start = next(n for n in adjacent[fork] if n.startswith("Rescue.Liora." + ("Risk" if BRANCH == "Quiet" else "Quiet")))
    branch_graph = {room: {neighbor: edge for neighbor, edge in linked.items() if neighbor != other_start}
                    for room, linked in adjacent.items() if room != other_start}
    branch_path = shortest(branch_graph, fork, arena)
    assert branch_path[1] == branch_start
    yield from walk_path(play, modules, adjacent, shortest(adjacent, current_room, fork), "Reach the fork")
    yield from walk_path(play, modules, adjacent, branch_path, "Follow selected branch to gate")
    _, _, seam, normal = seam_geometry(modules, adjacent, arena, str(final_link.second.room_instance_id))
    mark("GeneratedAbyssGate", gate_readback(play, gate))
    if take_approach_shot:
        yield from walk(play, seam - normal * 650, "Look at the closed gate before crossing the camera threshold", 37)
        yield from delay(0.35)
        yield from expect_capture(play, "ClosedFinalGateApproach")
        yield from walk(play, seam - normal * 280, "Approach to 280 cm from the gate", 24)
        yield from delay(0.35)
        yield from expect_capture(play, "ClosedFinalGateApproach280")
        try:
            hit = yield from closed_shot(play, seam, normal)
            if not hit:
                yield from closed_shot(play, seam, normal, False)
        except Exception as error:
            mark("MappedPistolBlocked", {"verified": False, "probeError": str(error)})
    yield from gate_state(play, modules, adjacent, gate, False, "ClosedFinalGate")
    yield from delay(.30)
    yield from expect_capture(play, "ClosedFinalGateContactMatched")
    yield from isolate_gate_visual(play, gate)
    route = actor(play[0], unreal.GirlSaviorExpeditionRoute)
    retain_active_banks("LioraGateClosed", play, route)
    if take_approach_shot:
        yield from closed_isometric_views(play, gate, seam, normal)
        yield from staged_gate_views(play, gate, seam, normal)
    return fork, branch_path


def door_cold_continue(saved, walk_to_gate=True):
    global MISSION
    MISSION = saved["map"]
    assert SCENARIO in ("RenderedMenu", "RenderedChargeAssist"), SCENARIO
    before = bank_state()
    assert before == saved["banks"]

    def menu():
        world = EDITOR.get_game_world()
        if world and world.get_path_name().endswith(".MainMenu"):
            pc = G.get_player_controller(world, 0)
            if pc and widget((world, pc, None), unreal.GirlSaviorSessionMenuWidget):
                return world, pc, None

    presented = yield from wait(menu, "Cold Main Menu", 55)
    yield from capture(presented, "MenuContinue")
    yield from press("Focused Main Menu Continue", 0x0D)
    def held_restore():
        candidate = state(MISSION)
        if (candidate and G.is_game_paused(candidate[0])
                and f"Checkpoint restored and paused Run={saved['run']}" in log()
                and widget(candidate, unreal.GirlSaviorCampPauseMenuWidget)):
            return candidate

    play = yield from wait(held_restore, "Cold checkpoint restored and pause widget visible", 40)
    paused = widget(play, unreal.GirlSaviorCampPauseMenuWidget)
    route = actor(play[0], unreal.GirlSaviorExpeditionRoute)
    current = snapshot(play, route)
    for key in ("map", "mission", "rooms", "links", "gates", "cacheLids"):
        assert current[key] == saved[key], (key, current[key], saved[key])
    assert f"Checkpoint restored and paused Run={saved['run']}" in log(), saved["run"]
    assert bank_state() == before and not play[1].get_gameplay_input_available()
    gate = objective_gate(play)
    mark("RestoredDoorState", {"run": saved["run"], "savedMarker": saved["marker"], "pawn": current["pawn"],
                               "connectedLayoutMatches": True, "banksUnchanged": True, **gate_readback(play, gate)})
    yield from expect_capture(play, "RestoredPaused")
    yield from click(paused, "PrimaryButton", "RequestPrimary",
                     lambda: not G.is_game_paused(play[0]) and play[1].get_gameplay_input_available())
    yield from go_live()
    assert bank_state() == before
    if not walk_to_gate:
        return play, route, gate
    modules, adjacent = graph(play)
    origin, destination, _, _ = final_gate_endpoints(play, gate)
    start = nearest(modules, play[2].get_actor_location())
    if start != origin:
        path = shortest(adjacent, start, origin)
        assert path, (start, origin)
        yield from walk_path(play, modules, adjacent, path, "Reach restored final gate")
    _, _, seam, normal = seam_geometry(modules, adjacent, origin, destination)
    yield from walk(play, seam - normal * 650, "Walk to exact restored gate approach", 37)
    yield from delay(.35)
    yield from expect_capture(play, "RestoredGateApproach")
    restored_id = gate_readback(play, gate)["connection"]
    assert gate.is_open() is saved["gates"][restored_id]


def abyss_gate_route(play, route, data):
    verify_stone_arrival(play, data)
    modules, adjacent = graph(play)
    start = nearest(modules, play[2].get_actor_location())
    yield from leave_ward(play, route, "Liora")
    fork, branch_path = yield from approach_final_gate(play, modules, adjacent, start, take_approach_shot=True)
    assert not objective_gate(play).is_open()
    yield from walk_path(play, modules, adjacent, list(reversed(branch_path)), "Retreat from locked gate")
    early = "Rescue.Liora.EarlyExit"
    yield from walk_path(play, modules, adjacent, shortest(adjacent, fork, early), "Reach early extraction")
    assert not objective_gate(play).is_open()
    mark("RetreatedWhileGateLocked", {"reverseBranch": list(reversed(branch_path)),
                                     "gate": gate_readback(play, objective_gate(play))})
    yield from settle(play, route.early_extraction, f"Liora{BRANCH}Retreat")


def abyss_route(play, route, data):
    verify_stone_arrival(play, data)
    yield from entry_wall_comparison(play)
    modules, adjacent = graph(play)
    start = nearest(modules, play[2].get_actor_location())
    entry, = adjacent[start]
    yield from leave_ward(play, route, "Liora")
    yield from test_seam(play, modules, adjacent, start, entry, "EqualJoin", check_jamb=True)
    _, _, seam, normal = seam_geometry(modules, adjacent, start, entry)
    yield from observe_warning(play, seam + normal * 365, seam - normal * 260, "PursuerThresholdWarning")
    yield from capped_side(play, data, modules, adjacent, start, entry)

    host = next(name for name in modules if ".SpurHost." in name)
    spur_rooms = {name for name in modules if ".Detour." in name}
    choices = [(one, two) for one in spur_rooms for two in (adjacent[one].keys() & spur_rooms)
               if data["rooms"][one]["footprint"] == [24, 24] and data["rooms"][two]["footprint"] == [12, 12]]
    assert choices, data["rooms"]
    large, small = sorted(choices, key=lambda pair: len(shortest(adjacent, host, pair[0])))[0]
    yield from walk_path(play, modules, adjacent, shortest(adjacent, start, large), "Walk to mixed spur")
    yield from floor_view(play, "SpurTurn")
    yield from test_seam(play, modules, adjacent, large, small, "MixedSpurJoin", check_jamb=True)
    yield from floor_view(play, "MixedSpurTurn")
    yield from probe_installed_cap(play, modules, adjacent, large)
    fork, branch_path = yield from approach_final_gate(play, modules, adjacent, large)
    yield from walk_path(play, modules, adjacent, list(reversed(branch_path)), "Retreat from final gate")
    early = "Rescue.Liora.EarlyExit"
    yield from walk_path(play, modules, adjacent, shortest(adjacent, fork, early), "Reach early extraction")
    yield from settle(play, route.early_extraction, f"Liora{BRANCH}Retreat")

def detail_views(play, seam, normal):
    world,controller,hero=play
    V=unreal.Vector
    original=hero.get_actor_location()
    before = {item.get_path_name() for item in G.get_all_actors_of_class(world, unreal.CameraActor)}
    command(play, "Summon /Script/Engine.CameraActor")
    camera=yield from wait(lambda: next((item for item in G.get_all_actors_of_class(world, unreal.CameraActor) if item.get_path_name() not in before),None),"detail camera",5)
    comp=camera.get_component_by_class(unreal.CameraComponent)
    try:
        for name,location,eye,focus,fov in [
            ("WallPlay",V(-7200,-3710,90.15),None,None,0),
            ("WallDetail",V(-7330,-3820,90.15),V(-7370,-3960,273),V(-7190,-3620,205),41),
            ("WallRake",V(-6990,-3780,90.15),V(-7370,-3960,273),V(-7190,-3620,205),41),
            ("Rings",V(4970,-10810,90.15),V(4960,-10950,230),V(5100,-10515,132),29),
            ("RakingLight",V(5220,-10810,90.15),V(4960,-10950,230),V(5100,-10515,132),29)]:
            hero.set_actor_location(location,False,True)
            if eye:
                camera.set_actor_location_and_rotation(eye,unreal.MathLibrary.find_look_at_rotation(eye,focus),False,True)
                comp.set_field_of_view(fov)
                controller.set_view_target_with_blend(camera,0.0)
            yield from delay(1.05)
            yield from expect_capture(play,name)
    finally:
        controller.set_view_target_with_blend(hero,0.0)
        camera.destroy_actor()
        hero.set_actor_location(original,False,True)
    yield from delay(.5)

