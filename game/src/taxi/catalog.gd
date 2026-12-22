class_name Catalog
extends RefCounted
## Vehicle data. Prices are used-car and new-car prices in yen, consumption is per
## kilometre of city driving. "lpg" cars fill up at autogas stands.

const CARS := {
	"comfort": {"name": {"zh": "丰田皇冠 Comfort", "ja": "クラウン コンフォート", "en": "Crown Comfort"}, "type": "中型", "year": 2017,
		"mass": 1390.0, "power": 66000.0, "force": 3900.0, "drive": "rear", "gears": 4, "fuel": "lpg", "tank": 66.0, "use": 0.145,
		"price": 1180000, "rate": 1.0, "comfort": 0.90, "seats": 4, "livery": ["yellow_red", "green", "orange_white", "indigo", "black"]},
	"jpntaxi": {"name": {"zh": "丰田 JPN TAXI", "ja": "ジャパンタクシー", "en": "JPN Taxi"}, "type": "普通車", "year": 2024,
		"mass": 1410.0, "power": 60000.0, "force": 3800.0, "drive": "front", "gears": 0, "fuel": "lpg", "tank": 52.0, "use": 0.062,
		"price": 3500000, "rate": 1.0, "comfort": 1.0, "seats": 4, "livery": ["indigo", "black", "pearl", "white_blue"]},
	"crown": {"name": {"zh": "丰田皇冠 Sedan", "ja": "クラウン セダン", "en": "Crown Sedan"}, "type": "ハイグレード", "year": 2025,
		"mass": 1780.0, "power": 165000.0, "force": 6300.0, "drive": "rear", "gears": 0, "fuel": "gas", "tank": 82.0, "use": 0.072,
		"price": 7300000, "rate": 1.0, "comfort": 1.12, "seats": 4, "livery": ["black", "indigo", "silver"]},
	"alphard": {"name": {"zh": "丰田埃尔法", "ja": "アルファード", "en": "Alphard"}, "type": "ワゴン", "year": 2025,
		"mass": 2180.0, "power": 184000.0, "force": 7200.0, "drive": "front", "gears": 0, "fuel": "gas", "tank": 60.0, "use": 0.085,
		"price": 8500000, "rate": 1.0, "comfort": 1.2, "seats": 6, "livery": ["black", "pearl"]},
}

## yen per litre, autumn 2026 pump prices
const FUEL_PRICE := {"lpg": 118, "gas": 172}


static func car_name(id: String) -> String:
	return CARS[id].name.get(Settings.lang, CARS[id].name.ja)
