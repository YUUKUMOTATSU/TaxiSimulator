"""Shop names for signboards and named places that passengers travel to."""
import re

import numpy as np
import pyarrow.parquet as pq
import shapely

SIGN_CATS = {
    "restaurant", "bar", "cafe", "casual_eatery", "coffee_shop", "fast_food_restaurant", "lounge",
    "food_and_beverage_store", "convenience_store", "pharmacy_and_drug_store", "dental_clinic",
    "hotel", "bank_or_credit_union", "gym", "fashion_and_apparel_store", "electronics_store",
    "personal_or_beauty_service", "real_estate_service", "books_music_and_video_store",
    "specialty_school", "hospital", "second_hand_store", "shopping", "flowers_and_gifts_store",
    "sporting_goods_store", "music_venue", "laundry_service", "travel_service", "tutoring_service",
    "arts_crafts_and_hobby_store", "personal_care_and_beauty_store", "non_alcoholic_beverage_venue",
    "wellness_service", "complementary_and_alternative_medicine",
}
# basic_category -> passenger destination kind
DEST = {
    "hotel": "hotel", "lodging": "hotel", "hospital": "hospital", "college_university": "school",
    "museum": "sight", "art_gallery": "sight", "monument": "sight", "historic_site": "sight",
    "park": "sight", "buddhist_place_of_worship": "sight", "shopping_mall": "shop",
    "department_store": "shop", "government_office": "office", "corporate_or_business_office": "office",
    "condominium": "home", "bar": "night", "lounge": "night", "music_venue": "night",
    "restaurant": "food", "event_venue": "event", "stadium_arena": "event", "movie_theater": "event",
    "convenience_store": "conveni", "gas_station": "fuel", "fueling_station": "fuel",
}
LIMIT = {"hotel": 260, "hospital": 160, "school": 130, "sight": 260, "shop": 160, "office": 420,
         "home": 420, "night": 220, "food": 260, "event": 110, "conveni": 260, "fuel": 80}
JP = re.compile(r"[\u3040-\u30ff\u4e00-\u9fff]")
BAD = re.compile(r"[0-9０-９]{4,}|[()（）【】\[\]「」/｜|@#＠:：,、]|ダイヤル|受付|専用|採用|株式会社|有限会社|"
                 r"駐車場|ATM|タイムズ|三井のリパーク|閉店|移転")
PERSON = re.compile(r"事務所$|教室$|先生")


def load(raw, proj):
    t = pq.read_table(raw + "/place.parquet", columns=[
        "names", "basic_category", "taxonomy", "confidence", "addresses", "geometry"])
    rows = t.to_pylist()
    xz, name, cat, conf, addr = [], [], [], [], []
    for r in rows:
        nm = (r["names"] or {}).get("primary") or ""
        c = r["basic_category"] or ""
        tx = (r["taxonomy"] or {}).get("primary") or ""
        if tx in ("gas_station", "department_store", "stadium_arena", "movie_theater"):
            c = tx
        if not nm or (r["confidence"] or 0) < 0.55:
            continue
        g = shapely.from_wkb(r["geometry"])
        xz.append((g.x, g.y))
        name.append(nm.strip())
        cat.append(c)
        conf.append(r["confidence"])
        a = (r["addresses"] or [{}])[0] or {}
        addr.append((a.get("locality") or "", a.get("freeform") or ""))
    return {"xz": proj.fwd(xz), "name": name, "cat": cat, "conf": np.array(conf), "addr": addr}


def sign_text(p, i):
    """Cleaned text for a signboard, or None when the entry is unsuitable."""
    if p["cat"][i] not in SIGN_CATS:
        return None
    s = p["name"][i]
    if BAD.search(s) or PERSON.search(s):
        return None
    s = re.sub(r"\s*\S{1,8}(本店|支店|[^\s]{1,6}店)$", "", s).strip() or s
    if not 2 <= len(s) <= 13:
        return None
    return s


def district(addr):
    """'港区六本木６丁目' style area label from a free-form address."""
    loc, free = addr
    s = re.sub(r"^(東京都|千葉県)", "", free.replace(" ", ""))
    m = re.match(r"((?:.{1,4}市)?(?:.{1,4}区)?)(.*?)([0-9０-９一二三四五六七八九十]+[-－丁の].*|[0-9０-９]+.*|$)", s)
    town = (m.group(1) + m.group(2)) if m else s
    if loc and not town.startswith(loc) and JP.search(loc):
        town = loc + town
    town = re.sub(r"(.{1,4}区)\1", r"\1", town)
    return re.sub(r"[A-Za-z,\s]+$", "", town)[:14]


def destinations(p, stations):
    """[{n,k,x,z,a}] ranked by confidence, spread over the map by a coarse grid."""
    out = [{"n": n, "k": "station", "x": x, "z": z, "a": ""} for n, x, z in stations]
    used = {}
    seen = set()
    order = np.argsort(-p["conf"], kind="stable")
    count = {}
    for i in order:
        k = DEST.get(p["cat"][i])
        nm = p["name"][i]
        if k is None or nm in seen or len(nm) > 22 or not JP.search(nm) or BAD.search(nm):
            continue
        if count.get(k, 0) >= LIMIT[k]:
            continue
        x, z = p["xz"][i]
        cell = (k, int(x // 500), int(z // 500))
        if used.get(cell, 0) >= 3:
            continue
        used[cell] = used.get(cell, 0) + 1
        count[k] = count.get(k, 0) + 1
        seen.add(nm)
        out.append({"n": nm, "k": k, "x": float(x), "z": float(z), "a": district(p["addr"][i])})
    return out


def stations(raw, proj, p):
    """Rail and subway stations merged by name: [(name, x, z)]."""
    acc = {}
    rows = pq.read_table(raw + "/infrastructure.parquet",
                         columns=["class", "names", "geometry"]).to_pylist()
    for r in rows:
        if r["class"] not in ("subway_station", "railway_station"):
            continue
        nm = (r["names"] or {}).get("primary") or ""
        if nm:
            g = shapely.from_wkb(r["geometry"]).centroid
            nm = re.sub(r"〈.*?〉|^JR\s*", "", nm)
            acc.setdefault(nm.removesuffix("駅"), []).append(proj.fwd([[g.x, g.y]])[0])
    for i, c in enumerate(p["cat"]):
        if c == "train_station" and p["name"][i].endswith("駅") and len(p["name"][i]) <= 9 and p["conf"][i] > 0.8:
            nm = re.sub(r"^(JR|京成電鉄|東京メトロ)\s*", "", p["name"][i]).removesuffix("駅")
            if nm not in acc:
                acc[nm] = [p["xz"][i]]
    out = []
    for nm, q in acc.items():
        q = np.array(q)
        out.append((nm + "駅", float(np.median(q[:, 0])), float(np.median(q[:, 1]))))
    return out
