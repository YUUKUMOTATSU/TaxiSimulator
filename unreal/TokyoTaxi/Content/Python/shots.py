"""Saves comparison pictures from fixed cameras: import shots; shots.main("day")  (files go to <project>/Saved/Shots)."""
import os

import unreal

VIEWS = {"chase": ((-65.5, 6.3, 2.6), (-30, 4.3, 2.6), 66), "crossing": ((-29, -5.2, 1.7), (14, 15, 7), 72), "wako": ((-25, 1.2, 1.6), (20, 8.5, 8.5), 74),
         "taxi": ((-49.5, 8.6, 1.5), (-58.4, 5.0, .9), 52), "sidewalk": ((36, 11.5, 1.65), (70, 10.5, 3), 66)}


def main(tag="day", w=1920, h=1080):
    act = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    out = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Shots")
    os.makedirs(out, exist_ok=True)
    queue = []
    for name, (eye, at, fov) in VIEWS.items():
        a, b = (unreal.Vector(p[0] * 100, -p[1] * 100, p[2] * 100) for p in (eye, at))
        cam = act.spawn_actor_from_class(unreal.CameraActor, a, unreal.MathLibrary.find_look_at_rotation(a, b))
        cam.camera_component.set_editor_property("field_of_view", fov)
        cam.camera_component.set_editor_property("constrain_aspect_ratio", False)
        queue.append((cam, os.path.join(out, f"{tag}_{name}.png")))
    state: dict = dict(wait=0, cam=None)

    def tick(_):                                                         # one picture at a time, with time for Lumen to settle
        if state["wait"] > 0:
            state["wait"] -= 1
            return
        if state["cam"]:
            act.destroy_actor(state["cam"])
            state["cam"] = None
        if not queue:
            unreal.unregister_slate_post_tick_callback(handle)
            unreal.log("[ginza] shots saved to " + out)
            return
        cam, path = queue.pop(0)
        unreal.AutomationLibrary.take_high_res_screenshot(w, h, path, cam)
        state.update(wait=240, cam=cam)
    handle = unreal.register_slate_post_tick_callback(tick)
