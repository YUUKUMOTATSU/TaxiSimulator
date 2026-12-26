"""Imports the driving school's car (output of tools/school/export.py) into /Game/School. Run by unreal/build.ps1 -Area exam.

Environment: SCHOOL_OUT = folder with meshes/, school.json, materials.json (default <project>/Import/school).
Only meshes whose content changed since their last import are imported again. The place of every moving part goes to Content/Data/school.json for the game.
"""
import json
import os
import time

import unreal

import build_level
import ginza_materials


def main():
    t = time.time()
    root = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
    out = os.environ.get("SCHOOL_OUT") or os.path.join(root, "Import", "school")
    data = json.load(open(os.path.join(out, "school.json"), encoding="utf-8"))
    build_level.NAME, build_level.MESH, build_level.TEMP = "School", "/Game/School/Meshes", "/Game/School/_in"
    mats = ginza_materials.build(out)
    build_level.log(len(mats), "materials,", f"{time.time() - t:.0f} s")
    build_level.meshes(out, data, mats)
    dest = os.path.join(root, "Content", "Data")
    os.makedirs(dest, exist_ok=True)
    json.dump(data["car"], open(os.path.join(dest, "school.json"), "w", encoding="utf-8"), indent=1)
    for d in ("/Game/Ginza/Materials", "/Game/School"):
        unreal.EditorAssetLibrary.save_directory(d, True, True)
    build_level.log("school car saved,", len(data["meshes"]) - 1, "meshes,", f"{time.time() - t:.0f} s")


if __name__ == "__main__":
    try:
        main()
    finally:
        if "-unattended" in unreal.SystemLibrary.get_command_line():
            unreal.SystemLibrary.quit_editor()
