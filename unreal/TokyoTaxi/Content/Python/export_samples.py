"""Writes the scanned twigs, leaves and bark that come with Unreal to <project>/Import/samples, where tools/school/trees.py builds trees out of them.

They are samples of the engine's plug-in ProceduralVegetationEditor (start the editor with -EnablePlugins=ProceduralVegetationEditor). Run by unreal/build.ps1 before the level step of -Area exam.
"""
import os

import unreal

FROM = "/ProceduralVegetationEditor/SampleAssets/StarterContent/DeciduousTree_01/"
OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Import", "samples")
PICTURES = {"leaf_diff": "Textures/T_LeafTree_01_Foliage_CA", "leaf_nor": "Textures/T_LeafTree_01_Foliage_NT", "bark_diff": "Textures/Source/T_Bark_01_C", "bark_nor": "Textures/Source/T_Bark_01_N"}


def write(path, to, exporter, options=None):
    t = unreal.AssetExportTask()
    for k, v in dict(object=unreal.EditorAssetLibrary.load_asset(FROM + path), filename=os.path.join(OUT, to), automated=True, prompt=False, replace_identical=True, exporter=exporter, options=options).items():
        t.set_editor_property(k, v)
    if not t.object or not unreal.Exporter.run_asset_export_task(t):
        raise RuntimeError(f"cannot write {path}")


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, path in PICTURES.items():
        write(path, name + ".png", unreal.TextureExporterPNG())
    o = unreal.FbxExportOption()
    for k, v in dict(ascii=True, collision=False, level_of_detail=False).items():
        o.set_editor_property(k, v)
    for k in range(1, 6):
        write(f"Instances/Leaf_Twig_0{k}", f"twig{k}.fbx", unreal.StaticMeshExporterFBX(), o)
    unreal.log("[ginza] samples saved")


if __name__ == "__main__":
    try:
        main()
    finally:
        unreal.SystemLibrary.quit_editor()
