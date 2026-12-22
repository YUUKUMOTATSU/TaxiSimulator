shader_type spatial;
render_mode cull_back, diffuse_burley, specular_schlick_ggx;
#include "common.gdshaderinc"
// Procedural Japanese building fronts. UV is metres along the wall and above the
// base, UV2 is wall length and height, CUSTOM0 = style, seed, floors, flags.
// Openings are recessed by parallax and lit rooms are ray traced boxes.
uniform bool far = false;
uniform sampler2D tex_n : filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D noise : filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D loaded : filter_nearest, repeat_disable;   // tiles drawn in full
uniform vec4 grid = vec4(0.0, 0.0, 1.0, 1.0);                // x0, z0, tiles x, tiles z

varying flat vec4 info;
varying flat vec3 wn;
varying flat vec3 wt;
varying vec3 wpos;

const int HOUSE = 0, APARTMENT = 1, ZAKKYO = 2, OFFICE = 3, TOWER = 4, INDUSTRIAL = 5, PUBLIC = 6, TEMPLE = 7, PODIUM = 8;

void vertex() {
	info = floor(CUSTOM0 * 255.0 + 0.5);
	wn = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
	wt = normalize(cross(vec3(0.0, 1.0, 0.0), wn));
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	if (far) {
		vec2 t = CUSTOM1.xy;
		if (texelFetch(loaded, ivec2(t), 0).r > 0.5) VERTEX = vec3(0.0, -200.0, 0.0);
	}
}

vec3 palette(int style, float r, float s) {
	if (style == HOUSE) {
		if (r < 0.30) return vec3(0.72, 0.69, 0.62);
		if (r < 0.50) return vec3(0.60, 0.50, 0.38);
		if (r < 0.65) return vec3(0.74, 0.74, 0.72);
		if (r < 0.78) return vec3(0.36, 0.30, 0.26);
		if (r < 0.90) return vec3(0.48, 0.50, 0.50);
		return vec3(0.16, 0.17, 0.19);
	}
	if (style == APARTMENT) {
		if (r < 0.35) return vec3(0.70, 0.66, 0.58);
		if (r < 0.55) return vec3(0.46, 0.30, 0.22);
		if (r < 0.75) return vec3(0.76, 0.75, 0.72);
		if (r < 0.88) return vec3(0.42, 0.40, 0.38);
		return vec3(0.58, 0.46, 0.34);
	}
	if (style == ZAKKYO || style == PODIUM) {
		if (r < 0.28) return vec3(0.66, 0.64, 0.60);
		if (r < 0.46) return vec3(0.42, 0.29, 0.22);
		if (r < 0.60) return vec3(0.30, 0.31, 0.33);
		if (r < 0.76) return vec3(0.74, 0.73, 0.70);
		if (r < 0.88) return vec3(0.55, 0.52, 0.45);
		return vec3(0.18, 0.18, 0.19);
	}
	if (style == INDUSTRIAL) return mix(vec3(0.55, 0.56, 0.55), vec3(0.42, 0.48, 0.52), r);
	if (style == PUBLIC) return mix(vec3(0.70, 0.68, 0.62), vec3(0.58, 0.55, 0.50), r);
	if (style == TEMPLE) return vec3(0.72, 0.70, 0.64);
	if (style == TOWER) return mix(vec3(0.36, 0.38, 0.40), vec3(0.62, 0.62, 0.60), r);
	return mix(vec3(0.44, 0.44, 0.44), vec3(0.70, 0.68, 0.64), r);
}

// Interior of a shop seen through its window. kind: 0 shelves, 1 izakaya, 2 boutique, 3 cafe.
vec3 goods(float a, float y, float pitch, float id) {
	float row = floor(y / pitch), fy = fract(y / pitch);
	if (fy < 0.10) return vec3(0.55);
	float block = floor(a / 0.42), item = floor(a / 0.07);
	float r = hash2(vec2(block, row + id)), v = hash2(vec2(item, row + id));
	vec3 hue = clamp(abs(fract(r * 5.3 + vec3(0.0, 0.667, 0.333)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
	vec3 g = mix(vec3(0.55), hue, 0.15 + 0.35 * hash1(r * 19.0)) * (0.18 + 0.36 * v);
	float tall = 0.45 + 0.42 * hash2(vec2(block, row));
	if (fy > tall) return vec3(0.07);
	if (abs(fy - 0.10 - tall * 0.4) < 0.07) g = mix(g, vec3(0.75), 0.7);
	return g * step(0.10, fract(a / 0.07));
}

vec3 shop_room(vec2 p, vec2 size, float depth, vec3 dir, float id, int kind) {
	vec3 inv = 1.0 / max(abs(dir), vec3(1e-4));
	float tx = (dir.x > 0.0 ? size.x - p.x : p.x) * inv.x;
	float ty = (dir.y > 0.0 ? size.y - p.y : p.y) * inv.y;
	float tz = depth * inv.z;
	float t = min(tx, min(ty, tz));
	// furniture standing in two rows
	for (int k = 0; k < 2; k++) {
		float z = 1.1 + 1.9 * float(k);
		float tk = z * inv.z;
		if (tk > t) break;
		vec2 h = p + dir.xy * tk;
		if (kind == 0) {
			float top = 1.35;
			float gap = step(0.9, mod(h.x + id + float(k) * 1.3, 3.1));
			if (h.y < top && gap > 0.5) {
				return goods(h.x, h.y, 0.30, id + float(k) * 7.0) * (1.0 - 0.12 * float(k));
			}
		} else if (kind == 1 || kind == 3) {
			float u = mod(h.x + id * 1.7 + float(k), 1.7);
			bool table = u < 1.0 && h.y > 0.68 && h.y < 0.73;
			bool leg = abs(u - 0.5) < 0.03 && h.y < 0.68;
			bool chair = abs(u - 1.25) < 0.19 && h.y < 0.85 && h.y > 0.40;
			// a guest at some of the tables
			float who = hash2(vec2(floor((h.x + id * 1.7 + float(k)) / 1.7), id + float(k)));
			bool guest = who < 0.45 && (length((h - vec2(h.x - u + 1.25, 1.22)) * vec2(1.0, 0.8)) < 0.10 || abs(u - 1.25) < 0.20 - 0.25 * max(h.y - 0.95, 0.0) && h.y > 0.6 && h.y < 1.12);
			if (guest) return (h.y > 1.12 ? (h.y > 1.24 ? vec3(0.03) : vec3(0.45, 0.30, 0.22)) : mix(vec3(0.05, 0.06, 0.10), vec3(0.45, 0.42, 0.38), step(0.6, fract(who * 17.0))));
			if (table || leg || chair) return kind == 1 ? vec3(0.24, 0.13, 0.06) : vec3(0.16, 0.14, 0.12);
			// lamps over the tables
			float drop = kind == 1 ? 1.95 : 1.85;
			if (length((h - vec2(h.x - u + 0.5, drop)) * vec2(1.0, 1.3)) < 0.15) return kind == 1 ? vec3(2.6, 1.0, 0.35) : vec3(2.6, 2.0, 1.2);
		} else {
			float u = mod(h.x + id + float(k) * 0.8, 1.9);
			if (u < 1.3 && h.y < 1.45 && h.y > 0.55) {
				float col = floor(u / 0.05);
				vec3 cloth = mix(vec3(0.06, 0.07, 0.10), vec3(0.62, 0.56, 0.48), hash2(vec2(floor(col / 3.0), id)));
				return h.y > 1.42 ? vec3(0.5) : cloth * (0.7 + 0.3 * hash2(vec2(col, 3.0))) * step(0.62 + 0.25 * hash2(vec2(floor(col / 6.0), id)), h.y) + vec3(0.02);
			}
		}
	}
	vec3 h = vec3(p, 0.0) + dir * t;
	float fall = 1.0 - 0.45 * h.z / depth;
	if (t == ty) {
		if (dir.y > 0.0) {
			if (kind == 0) { vec2 g = abs(fract(h.xz / vec2(2.4, 1.2)) - 0.5); return mix(vec3(0.62), vec3(2.6), step(g.x, 0.42) * step(g.y, 0.10)) * fall; }
			vec2 g = fract(h.xz / 1.1) - 0.5;
			vec3 base = kind == 1 ? vec3(0.14, 0.08, 0.045) : (kind == 2 ? vec3(0.66) : vec3(0.09));
			return mix(base, vec3(2.6, 2.2, 1.6), step(length(g), 0.07)) * fall;
		}
		vec2 g = fract(h.xz / (kind == 1 ? vec2(3.0, 0.14) : vec2(0.6)));
		vec3 f = kind == 0 ? vec3(0.62, 0.61, 0.58) : (kind == 1 ? vec3(0.22, 0.13, 0.07) : (kind == 2 ? vec3(0.42, 0.34, 0.26) : vec3(0.26, 0.24, 0.22)));
		return f * (0.86 + 0.14 * step(0.04, min(g.x, g.y))) * fall;
	}
	float a = t == tz ? h.x : h.z + 7.0;
	if (kind == 0) {
		// chillers along the walls
		if (h.y < 2.0) {
			return mix(goods(a, h.y, 0.34, id), vec3(0.70), 0.06) * step(0.04, fract(a / 0.8)) * 0.9 * fall;
		}
		return vec3(0.68) * fall;
	}
	if (kind == 1) {
		// boards, paper menus and bottles
		vec3 w = vec3(0.30, 0.18, 0.09) * (0.75 + 0.35 * hash1(floor(a / 0.16) + id));
		vec2 m = vec2(fract(a / 0.42), h.y);
		if (h.y > 1.55 && h.y < 2.05 && abs(m.x - 0.5) < 0.17) w = vec3(0.78, 0.70, 0.52) * (0.6 + 0.4 * step(0.35, abs(fract(h.y * 16.0) - 0.5) + abs(m.x - 0.5)));
		if (h.y > 0.95 && h.y < 1.30 && t == tz) w = mix(w, vec3(0.10, 0.22, 0.12) + 0.4 * hash1(floor(a / 0.09)) * vec3(0.9, 0.7, 0.4), step(0.25, fract(a / 0.09)));
		return w * fall;
	}
	vec3 w = kind == 2 ? vec3(0.72, 0.71, 0.69) : mix(vec3(0.30, 0.18, 0.13), vec3(0.24, 0.28, 0.26), hash1(id));
	if (kind == 3) w *= 0.8 + 0.2 * step(0.06, fract(h.y / 0.075)) * step(0.05, fract(a / 0.21 + 0.5 * mod(floor(h.y / 0.075), 2.0)));
	vec2 fr = vec2(fract(a / 1.6), h.y);
	if (abs(fr.x - 0.5) < 0.22 && fr.y > 1.2 && fr.y < 1.95) w = kind == 2 ? vec3(0.20) + 0.3 * hash1(floor(a / 1.6) + id) : vec3(0.05);
	return w * fall;
}

// Box room behind an opening. p enters at the glass plane, size of the room, dir (z into the wall).
vec3 room(vec2 p, vec2 size, float depth, vec3 dir, float id, bool shop, out float bright) {
	vec3 q = vec3(p, 0.0);
	vec3 inv = 1.0 / max(abs(dir), vec3(1e-4));
	float tx = (dir.x > 0.0 ? size.x - q.x : q.x) * inv.x;
	float ty = (dir.y > 0.0 ? size.y - q.y : q.y) * inv.y;
	float tz = depth * inv.z;
	float t = min(tx, min(ty, tz));
	vec3 h = q + dir * t;
	float fall = 1.0 - 0.45 * h.z / depth;
	vec3 wall = mix(vec3(0.80, 0.74, 0.64), vec3(0.78, 0.80, 0.80), hash1(id * 3.1));
	vec3 c = wall * 0.55;
	bright = 1.0;
	if (t == ty) {
		if (dir.y > 0.0) {     // ceiling with light panels
			vec2 g = abs(fract(h.xz / vec2(2.4, 1.6)) - 0.5);
			float panel = step(g.x, 0.34) * step(g.y, 0.10);
			c = mix(vec3(0.55), vec3(2.4), panel);
		} else {
			c = shop ? vec3(0.42, 0.38, 0.33) : vec3(0.30, 0.22, 0.15);
		}
	} else {
		float a = t == tz ? h.x : h.z + 7.0;
		if (shop) {
			// shelves full of goods
			float row = floor(h.y / 0.42), col = floor(a / 0.16);
			vec3 goods = vec3(hash2(vec2(col, row + id)), hash2(vec2(col + 9.0, row)), hash2(vec2(col, row + 31.0)));
			goods = mix(vec3(dot(goods, vec3(0.33))), goods, 0.55) * mix(0.25, 0.75, hash2(vec2(floor(col / 5.0), row + id)));
			float shelf = step(0.12, fract(h.y / 0.42)) * step(0.12, fract(a / 0.16)) * step(fract(h.y / 0.42), 0.55 + 0.4 * hash2(vec2(col, row)));
			c = mix(vec3(0.50, 0.48, 0.45), goods, shelf * step(h.y, 1.7));
			if (h.y > 1.7) c = wall * 0.7;
		} else if (h.y < 0.9 + 0.9 * hash1(id + floor(a * 0.8))) {
			c = wall * mix(vec3(0.28, 0.2, 0.14), vec3(0.6), hash1(id + floor(a * 0.8) * 1.7));
		}
	}
	return c * fall;
}

void fragment() {
	int style = int(info.x + 0.5);
	float seed = info.y;
	float floors = max(info.z, 1.0);
	int flags = int(info.w + 0.5);
	bool front = (flags & 1) != 0;
	bool poi = (flags & 2) != 0;
	bool raised = (flags & 4) != 0;
	float r0 = hash1(seed + 1.0), r1 = hash1(seed + 17.0), r2 = hash1(seed + 41.0), r3 = hash1(seed + 73.0);
	float len = UV2.x, H = UV2.y;
	vec2 p = UV;
	float px = max(length(fwidth(UV)) * 0.7, 0.0005);
	vec3 base = palette(style, r0, r1);
	base *= 0.92 + 0.16 * r3;

	float top = style == HOUSE || style == TEMPLE || style == INDUSTRIAL ? 0.0 : 0.9;
	float fh = max((H - top) / floors, 2.2);
	float bay = 3.0;
	vec4 win = vec4(0.6, 0.9, 2.4, 2.1);     // x0 y0 x1 y1 inside the bay
	float recess = 0.10;
	if (style == HOUSE) { bay = 3.4; recess = 0.05; }
	else if (style == APARTMENT) bay = 3.4 + r1 * 1.2;
	else if (style == ZAKKYO || style == PODIUM) bay = r2 < 0.5 ? 1.9 + r1 : 3.2 + r1;
	else if (style == OFFICE) bay = r2 < 0.45 ? 1.6 : 3.2;
	else if (style == TOWER) bay = 1.5 + 0.6 * r1;
	else if (style == PUBLIC) bay = 2.6;
	else if (style == INDUSTRIAL) bay = 6.0;
	else bay = 2.7;
	float nb = max(1.0, floor((len - 0.5) / bay + 0.5));
	float bw = (len - 0.5) / nb;
	float x = p.x - 0.25;
	float ci = clamp(floor(x / bw), 0.0, nb - 1.0);
	float fl = clamp(floor(p.y / fh), 0.0, floors - 1.0);
	vec2 q = vec2(x - ci * bw, p.y - fl * fh);
	float id = hash2(vec2(ci + seed * 7.0, fl + 3.0) + floor(wn.xz * 3.0));
	float id2 = hash2(vec2(ci + seed * 3.0, fl + 91.0) + floor(wn.xz * 3.0));

	bool band = false, curtainwall = false, balcony = false, blank = false;
	if (len < 1.8) blank = true;
	if (style == HOUSE) {
		win = vec4(bw * 0.5 - 0.85, 0.95, bw * 0.5 + 0.85, 2.05);
		if (id < 0.16) win.y = 0.12;
		else if (id < 0.38) win = vec4(bw * 0.5 - 0.3, 1.25, bw * 0.5 + 0.3, 2.0);
		blank = blank || id2 < (front ? 0.12 : 0.38);
	} else if (style == APARTMENT) {
		balcony = len > 7.0 && (front || r2 < 0.55) && fl >= (raised ? 0.0 : 1.0);
		win = vec4(0.5, 0.95, min(2.1, bw - 0.4), 2.1);
		blank = blank || (!balcony && id2 < 0.25);
	} else if (style == ZAKKYO || style == PODIUM) {
		if (r2 < 0.35) { win = vec4(0.05, 0.95, bw - 0.05, fh - 0.55); band = true; }
		else if (r2 < 0.5) { win = vec4(0.06, 0.12, bw - 0.06, fh - 0.42); curtainwall = true; }
		else win = vec4(0.45, 0.9, bw - 0.45, fh - 0.7);
		blank = blank || (!front && (r3 < 0.6 || id2 < 0.3));
	} else if (style == OFFICE) {
		if (r2 < 0.45) { win = vec4(0.05, 0.85, bw - 0.05, fh - 0.45); band = true; }
		else { win = vec4(0.35, 0.8, bw - 0.35, fh - 0.5); recess = 0.28; }
	} else if (style == TOWER) {
		curtainwall = true;
		win = vec4(0.05, r1 < 0.5 ? 0.08 : 0.75, bw - 0.05, fh - 0.30);
	} else if (style == PUBLIC) {
		win = vec4(0.2, 0.9, bw - 0.2, fh - 0.6);
		recess = 0.22;
	} else if (style == INDUSTRIAL) {
		win = vec4(bw * 0.5 - 1.0, fh - 1.5, bw * 0.5 + 1.0, fh - 0.7);
		blank = blank || id2 < 0.45 || fh > 9.0 && id2 < 0.8;
	} else {
		win = vec4(0.4, 0.4, bw - 0.4, 2.1);
		recess = 0.35;
	}
	bool ground = fl < 0.5 && !raised;
	bool shop = ground && front && (poi || style == ZAKKYO || style == PODIUM && r1 < 0.7 || style == TOWER || style == OFFICE && r3 < 0.6);
	if (style == HOUSE && !poi || style == TEMPLE || style == INDUSTRIAL) shop = false;
	if (p.y > floors * fh || p.x < 0.25 || p.x > len - 0.25) { blank = true; }
	if (win.z - win.x < 0.3 || win.w - win.y < 0.3) blank = true;

	// ray into the wall in wall space
	vec3 rd = normalize(wpos - CAMERA_POSITION_WORLD);
	vec3 rw = vec3(dot(rd, wt), rd.y, max(dot(rd, -wn), 0.06));

	vec3 c = base;
	float rough = 0.85, metal = 0.0, spec = 0.4, ao = 1.0;
	vec3 emit = vec3(0.0);
	vec2 nn = vec2(0.0);
	float detail = 1.0 - smoothstep(0.02, 0.10, px);
	float fine = 1.0 - smoothstep(0.005, 0.022, px);
	vec4 n0 = texture(noise, p / 9.0 + seed * 0.13);
	vec4 n1 = texture(noise, vec2(p.x / 3.0, p.y / 40.0) + seed * 0.37);

	// ---- cladding
	if (style == APARTMENT || style == ZAKKYO && r1 < 0.75 || style == PODIUM) {
		vec2 ts = r3 < 0.5 ? vec2(0.10, 0.05) : vec2(0.24, 0.065);
		vec2 g = p / ts;
		if (r3 < 0.5) g.x += 0.0; else g.x += 0.5 * mod(floor(g.y), 2.0);
		vec2 gf = abs(fract(g) - 0.5);
		float groutf = max(smoothstep(0.44, 0.48, gf.x), smoothstep(0.40, 0.46, gf.y));
		float tone = hash2(floor(g) + seed) - 0.5;
		c *= 1.0 + tone * 0.16 * fine;
		c = mix(c * 0.90, mix(c, c * 0.62, groutf), fine);
		rough = 0.5 + 0.25 * groutf * fine;
	} else if (style == INDUSTRIAL) {
		float s = sin(p.x * 31.4);
		nn.x = cos(p.x * 31.4) * 0.5 * detail;
		c *= 1.0 + 0.10 * s * detail;
		rough = 0.55;
	} else if (style == HOUSE) {
		float s = fract(p.y / 0.18);
		if (r1 < 0.6) c *= 1.0 - 0.22 * smoothstep(0.92, 0.99, s) * detail;
		rough = 0.88;
	} else {
		vec2 g = abs(fract(vec2(x / bw, p.y / fh) + vec2(0.5, 0.0)) - 0.5) * vec2(bw, fh);
		float joint = max(1.0 - smoothstep(0.008, 0.016 + px, g.x), 1.0 - smoothstep(0.008, 0.016 + px, abs(g.y - fh * 0.5)));
		c *= 1.0 - 0.4 * joint * detail;
		rough = 0.7;
	}
	// rain streaks and grime
	c *= 0.80 + 0.32 * n0.r;
	c *= 1.0 - 0.15 * smoothstep(0.45, 0.8, n1.g) * smoothstep(0.0, 1.0, n1.r + 0.3);
	c *= 0.86 + 0.14 * smoothstep(0.0, 1.4, p.y);

	// ---- openings
	float lit_roll = hash1(id * 91.7 + seed);
	float share = lit_share * (style == APARTMENT || style == HOUSE ? 1.0 : 0.85);
	bool lit = lit_roll < share;
	float glass = 0.0;
	vec3 room_c = vec3(0.0);
	float day = 1.0 - night;

	if (shop) {
		float sh = min(fh - 0.5, 3.0);
		float gx = fract((x) / 1.8) * 1.8;
		float pane = box1(p.x, 0.3, len - 0.3, px) * box1(p.y, 0.12, sh, px);
		bool shut = r2 > (0.72 + 0.28 * lit_share * 1.6) && style != TOWER && style != OFFICE;
		c = mix(c, base * 0.7, box1(p.y, sh, fh, px));
		if (shut) {
			float s = fract(p.y / 0.09);
			vec3 sc = mix(vec3(0.42, 0.43, 0.43), vec3(0.30, 0.36, 0.42), r3);
			c = mix(c, sc * (0.75 + 0.35 * s), pane);
			rough = mix(rough, 0.5, pane);
		} else {
			float frame = max(1.0 - box1(gx, 0.035, 1.765, px), 1.0 - box1(p.y, 0.17, sh - 0.05, px));
			glass = pane * (1.0 - frame);
			c = mix(c, vec3(0.12, 0.12, 0.125), pane * frame);
			if (glass > 0.01) {
				float roll = hash2(vec2(seed * 3.1, 5.3));
				int kind = roll < 0.30 ? 0 : (roll < 0.60 ? 1 : (roll < 0.80 ? 2 : 3));
				if (style == OFFICE || style == TOWER) kind = 2;
				vec3 warm = kind == 0 ? vec3(0.96, 1.0, 1.0) : (kind == 1 ? vec3(0.80, 0.62, 0.46) : (kind == 2 ? vec3(1.0, 0.95, 0.88) : vec3(1.1, 0.90, 0.70)));
				float rid = floor(x / 5.4);
				vec2 rp = vec2(x - rid * 5.4, p.y);
				room_c = far ? vec3(0.55) : shop_room(rp, vec2(5.4, max(sh, 2.6)), 6.0, normalize(rw), floor(hash1(seed + rid) * 40.0), kind);
				room_c *= warm;
				emit += room_c * glass * mix(0.16, 0.72, night);
				// what hangs in front of or sticks to the glass
				if (kind == 1 && p.y > sh - 0.62 && p.y < sh - 0.05 && fract(rp.x / 5.4) < 0.42) {
					float strip = fract(rp.x / 0.45);
					vec3 noren = mix(vec3(0.05, 0.07, 0.20), vec3(0.42, 0.05, 0.04), step(0.5, hash1(seed + 3.0)));
					float dye = 1.0 - smoothstep(0.10, 0.12, length((vec2(strip - 0.5, (p.y - sh + 0.33) / 0.45))));
					vec3 cloth = mix(noren, vec3(0.75, 0.72, 0.66), dye * 0.9);
					float on = step(0.03, strip) * pane;
					c = mix(c, cloth, on); emit = mix(emit, cloth * 0.10 * night * warm, on); glass *= 1.0 - on;
				}
				vec2 pc = vec2(floor(p.x / 0.9), 0.0);
				float has = hash2(pc + seed);
				vec2 pq = vec2(fract(p.x / 0.9) * 0.9 - 0.2, p.y - 0.35 - 0.5 * hash1(has * 31.0));
				float sheet = box1(pq.x, 0.0, 0.42, px) * box1(pq.y, 0.0, 0.58, px) * step(has, kind == 0 ? 0.42 : 0.16);
				if (sheet > 0.01) {
					vec3 ink = vec3(hash1(has * 7.0), hash1(has * 11.0), hash1(has * 13.0));
					ink = mix(vec3(0.85), ink * 0.8, step(0.24, pq.y)) * (0.75 + 0.25 * step(0.4, fract(pq.y * 14.0)));
					c = mix(c, ink, sheet * glass); emit = mix(emit, ink * 0.12 * night, sheet * step(0.01, glass)); glass *= 1.0 - sheet;
				}
			}
		}
	} else if (balcony) {
		// parapet in front, sash doors 1.2 m behind it
		float d = 1.2;
		bool railing = r3 < 0.45;
		float open_ = box1(q.y, 1.12, fh - 0.22, px);
		vec2 b = q + rw.xy / rw.z * d;
		float seen = 0.0;
		if (open_ > 0.01) {
			vec3 bc = base * 0.62;
			float shade = 0.45;
			bool side_hit = b.x < 0.06 || b.x > bw - 0.06;
			if (b.y > fh - 0.22) { bc = vec3(0.55) * base; shade = 0.35; }
			else if (side_hit) { bc = vec3(0.60, 0.61, 0.60); shade = 0.5; }
			else {
				float sash = box2(b, vec2(0.35, 0.0), vec2(bw - 0.5, 2.05), px);
				float mul = 1.0 - smoothstep(0.03, 0.04 + px, abs(b.x - (0.35 + bw - 0.5) * 0.5));
				float lace = step(0.35, id2);
				vec3 gc = mix(vec3(0.03, 0.035, 0.04), vec3(0.42, 0.40, 0.36), lace * 0.6);
				bc = mix(bc, gc, sash);
				bc = mix(bc, vec3(0.5), sash * mul);
				if (lit) emit += sash * (1.0 - mul) * open_ * night * mix(vec3(1.0, 0.78, 0.50), vec3(0.95, 0.95, 0.90), step(0.6, id)) * mix(1.1, 0.55, lace);
				// air conditioner and washing
				float acu = box2(b, vec2(bw - 0.95, 0.0), vec2(bw - 0.15, 0.62), px);
				bc = mix(bc, vec3(0.68), acu);
			}
			c = mix(c, bc, open_);
			ao = mix(1.0, shade, open_);
			rough = mix(rough, 0.6, open_);
		}
		float slab = 1.0 - box1(q.y, 0.14, fh - 0.12, px);
		if (railing) {
			float gp = box1(q.y, 0.18, 1.08, px);
			c = mix(c, vec3(0.42, 0.46, 0.47), gp * 0.8);
			rough = mix(rough, 0.12, gp);
			c = mix(c, vec3(0.55), box1(q.y, 1.06, 1.12, px));
		}
		c = mix(c, vec3(0.62, 0.61, 0.58), slab * 0.75);
	} else if (!blank) {
		float inside = box2(q, win.xy, win.zw, px);
		if (inside > 0.01) {
			vec2 w2 = q + rw.xy / rw.z * recess;
			float open_ = box2(w2, win.xy, win.zw, px * 1.2);
			float mull = 0.0;
			float ww = win.z - win.x;
			float k = curtainwall || band ? max(1.0, floor(ww / 1.5 + 0.5)) : 2.0;
			float mx = fract((w2.x - win.x) / ww * k) * ww / k;
			mull = 1.0 - box2(vec2(mx, w2.y), vec2(0.025, win.y + 0.03), vec2(ww / k - 0.025, win.w - 0.03), px);
			glass = inside * open_ * (1.0 - mull);
			vec3 frame_c = style == HOUSE && r3 < 0.5 ? vec3(0.05) : vec3(0.40, 0.41, 0.42);
			c = mix(c, base * 0.45, inside * (1.0 - open_));
			c = mix(c, frame_c, inside * open_ * mull);
			float blind = step(0.55, id2) * (style == HOUSE || style == APARTMENT ? 0.9 : 0.7);
			float level = win.y + (win.w - win.y) * hash1(id2 * 7.0) * 0.8;
			float drawn = blind * (style == HOUSE || style == APARTMENT ? 1.0 : smoothstep(level - 0.02, level + 0.02, w2.y));
			if (lit && night > 0.02) {
				vec3 tint = style == HOUSE || style == APARTMENT ? mix(vec3(1.0, 0.72, 0.42), vec3(1.0, 0.92, 0.80), id) : mix(vec3(0.88, 0.97, 1.0), vec3(1.0, 0.93, 0.82), step(0.65, r1));
				float b;
				float rid = floor(ci / 3.0);
				vec3 rc = vec3(0.62);
				if (!far && px < 0.12) rc = room(vec2(x - rid * 3.0 * bw, q.y), vec2(3.0 * bw, fh - 0.3), 5.0, normalize(rw), seed + rid + fl * 7.0, false, b);
				emit += glass * night * tint * mix(rc, vec3(0.42), drawn) * mix(0.30, 0.95, hash1(id2 * 13.0 + 2.0));
			} else {
				room_c = vec3(0.55, 0.53, 0.48) * drawn * 0.35;
			}
		}
		// sill shadow and dirt under the window
		float under = box1(q.x, win.x, win.z, 0.05) * smoothstep(win.y - 0.7, win.y, q.y) * step(q.y, win.y);
		c *= 1.0 - 0.16 * under * n1.r;
	} else if (ground && style != INDUSTRIAL && id > 0.55 && !front) {
		// service door
		float dr = box2(vec2(q.x - bw * 0.5, p.y), vec2(-0.45, 0.0), vec2(0.45, 2.05), px);
		c = mix(c, vec3(0.36, 0.36, 0.35), dr);
	} else if (style == INDUSTRIAL && ground && front) {
		float dr = box2(vec2(q.x - bw * 0.5, p.y), vec2(-1.9, 0.0), vec2(1.9, 3.4), px);
		c = mix(c, vec3(0.50, 0.52, 0.53) * (0.8 + 0.3 * fract(p.y / 0.12)), dr);
	}
	if (glass > 0.0) {
		vec3 gt = style == TOWER ? mix(vec3(0.035, 0.05, 0.06), vec3(0.05, 0.055, 0.05), r0) : vec3(0.028, 0.033, 0.036);
		c = mix(c, gt + room_c * day * (shop ? 0.10 : 1.0), glass);
		rough = mix(rough, 0.05 + 0.03 * id, glass);
		spec = mix(spec, style == TOWER ? 1.0 : 0.75, glass);
		// panes are never perfectly aligned
		nn += (vec2(id, id2) - 0.5) * 0.030 * glass;
		ao = 1.0;
	}
	// parapet cap
	if (top > 0.0) c = mix(c, vec3(0.45), smoothstep(H - 0.10, H - 0.06, p.y) * 0.7);

	ALBEDO = c;
	ROUGHNESS = rough;
	METALLIC = metal;
	SPECULAR = spec;
	AO = ao;
	AO_LIGHT_AFFECT = 0.6;
	EMISSION = emit;
	vec3 N = normalize(wn + wt * nn.x + vec3(0.0, 1.0, 0.0) * nn.y);
	NORMAL = normalize((VIEW_MATRIX * vec4(N, 0.0)).xyz);
}
