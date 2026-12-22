"""Playable regions. Add an entry here and re-run the pipeline to ship a new city.

bbox            (west, south, east, north) in WGS84 degrees
garage          depot where the player starts
undergrounded   area where most utility lines are buried (few poles and wires)
fare            fare table id, see game/data/fares.json
"""

REGIONS = {
    "tokyo": {
        "name": {"ja": "東京", "zh": "东京"},
        "sub": {"ja": "特別区・武三交通圏", "zh": "特别区·武三交通圈"},
        "bbox": (139.690, 35.625, 139.815, 35.735),
        "garage": (139.7723, 35.6655),
        "garage_name": "築地営業所",
        "undergrounded": (139.728, 35.655, 139.782, 35.705),
        "fare": "tokyo",
        "plate": "品川",
    },
    "chiba": {
        "name": {"ja": "千葉", "zh": "千叶"},
        "sub": {"ja": "京葉・千葉交通圏", "zh": "京叶·千叶交通圈"},
        "bbox": (140.020, 35.575, 140.150, 35.670),
        "garage": (140.1130, 35.6075),
        "garage_name": "千葉みなと営業所",
        "undergrounded": (140.030, 35.638, 140.052, 35.655),
        "fare": "chiba",
        "plate": "千葉",
    },
}
