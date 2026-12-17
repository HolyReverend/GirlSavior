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

