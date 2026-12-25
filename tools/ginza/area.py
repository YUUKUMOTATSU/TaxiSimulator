"""The stretches of town that can be built. TAXI_AREA (or --area) picks one; everything else in this folder asks here.

Frame of every area: metres, origin at its main crossing, +x along its main road, +y to the left, +z up.
"""
import importlib
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)

AREAS = {
    "ginza": dict(
        level="Ginza", title="银座中央通", lon=139.76503, lat=35.671224, dir=(.6549, .7557), north=40.91,            # Chuo-dori, east/north
        reach=430, folder=HERE, street="street", buildings="buildings", traffic="traffic",
        # combined time and distance tariff: Tokyo 23 wards + Musashino, Mitaka
        tariff=dict(base=500, add=100, base_m=1000, add_m=232, slow_s=85)),
    "mihama": dict(
        level="Mihama", title="千叶美滨区 · 国际大通", lon=140.038232, lat=35.646631, dir=(math.cos(math.radians(48.63)), math.sin(math.radians(48.63))), north=41.37,      # Kokusai-odori
        reach=1500, box=(-760, -520, 1130, 520), folder=os.path.join(TOOLS, "mihama"), street="mihama_street", buildings="mihama_buildings", traffic="mihama_traffic",
        # Keiyo and Chiba tariff zones
        tariff=dict(base=500, add=100, base_m=1060, add_m=221, slow_s=80), night=(3.0, 6.2, 0.0, 1.0)),
}


def pick():
    """--area NAME on the command line, handed on to worker processes through the environment."""
    if "--area" in sys.argv:
        os.environ["TAXI_AREA"] = sys.argv[sys.argv.index("--area") + 1]
    n = os.environ.get("TAXI_AREA") or "ginza"
    if n not in AREAS:
        sys.exit(f"unknown area {n}; there are: {', '.join(AREAS)}")
    return n


NAME = pick()
AREA = AREAS[NAME]
SITE = os.path.join(AREA["folder"], "site.json")
if AREA["folder"] not in sys.path:
    sys.path.insert(0, AREA["folder"])


def module(what):
    """The area's own street, buildings or traffic module."""
    return importlib.import_module(AREA[what])
