shader_type spatial;
// Figures from tools/people. UV = limb id, weight; COLOR.r = surface slot / 16.
#include "common.gdshaderinc"
instance uniform vec4 pose = vec4(0.0);   // stride phase, stride size, raised arm (+ right, - left), sitting
instance uniform vec4 look = vec4(0.0);   // skin, top, bottom, hair index

const vec3 SKIN[4] = {vec3(0.62, 0.40, 0.29), vec3(0.68, 0.46, 0.34), vec3(0.55, 0.34, 0.23), vec3(0.72, 0.50, 0.39)};
const vec3 TOP[12] = {vec3(0.018, 0.020, 0.028), vec3(0.030, 0.038, 0.075), vec3(0.075, 0.078, 0.085), vec3(0.70, 0.69, 0.66),
	vec3(0.42, 0.34, 0.24), vec3(0.24, 0.05, 0.05), vec3(0.10, 0.15, 0.09), vec3(0.16, 0.24, 0.40), vec3(0.52, 0.50, 0.46), vec3(0.62, 0.40, 0.42),
	vec3(0.12, 0.09, 0.07), vec3(0.66, 0.48, 0.12)};
const vec3 BOTTOM[8] = {vec3(0.018, 0.020, 0.028), vec3(0.030, 0.038, 0.075), vec3(0.055, 0.075, 0.14), vec3(0.075, 0.078, 0.085),
	vec3(0.38, 0.32, 0.23), vec3(0.15, 0.13, 0.11), vec3(0.55, 0.53, 0.49), vec3(0.09, 0.10, 0.07)};
const vec3 HAIR[4] = {vec3(0.012, 0.010, 0.010), vec3(0.030, 0.018, 0.012), vec3(0.10, 0.055, 0.03), vec3(0.24, 0.24, 0.25)};
varying flat vec3 tone;
varying flat float gloss;

void turn(inout vec3 p, inout vec3 n, vec2 piv, float a) {
	float s = sin(a), c = cos(a);
	p.yz -= piv;
	p.yz = vec2(p.y * c - p.z * s, p.y * s + p.z * c) + piv;
	n.yz = vec2(n.y * c - n.z * s, n.y * s + n.z * c);
}

void vertex() {
	int limb = int(UV.x + 0.5);
	float w = UV.y;
	float ph = pose.x, A = pose.y, sit = pose.w;
	vec3 p = VERTEX, n = NORMAL;
	if (limb == 1 || limb == 2) {
		float q = ph + (limb == 1 ? 0.0 : PI);
		turn(p, n, vec2(0.50, 0.0), smoothstep(0.56, 0.44, p.y) * mix(-A * 1.5 * max(0.0, cos(q)) - A * 0.15, -1.45, sit));
		turn(p, n, vec2(0.90, 0.0), w * mix(A * sin(q), 1.48, sit));
	} else if (limb >= 3) {
		float q = ph + (limb == 3 ? PI : 0.0);
		float up = clamp(limb == 3 ? -pose.z : pose.z, 0.0, 1.0);
		turn(p, n, vec2(1.115, 0.03), smoothstep(1.16, 1.07, p.y) * mix(mix(0.12 + A * 0.5, 0.9, sit), 0.30 + 0.16 * sin(TIME * 5.0 + ph), up));
		turn(p, n, vec2(1.385, 0.01), w * mix(mix(A * 0.75 * sin(q), 0.45, sit), 2.55, up));
	}
	p.y += abs(cos(ph)) * A * 0.04;
	VERTEX = p;
	NORMAL = n;
	int slot = int(COLOR.r * 16.0 + 0.5);
	gloss = 0.85;
	if (slot == 0) { tone = SKIN[int(look.x) & 3]; gloss = 0.55; }
	else if (slot == 1) { tone = HAIR[int(look.w) & 3]; gloss = 0.42; }
	else if (slot == 2) tone = TOP[int(look.y) % 12];
	else if (slot == 3) tone = BOTTOM[int(look.z) & 7];
	else if (slot == 4) { tone = vec3(0.02, 0.017, 0.015); gloss = 0.35; }
	else if (slot == 5) tone = vec3(0.78, 0.79, 0.80);
	else if (slot == 6) { tone = TOP[(int(look.y) + 5) % 12] * 0.8 + 0.01; gloss = 0.5; }
	else if (slot == 7) { tone = (int(look.z) & 1) == 0 ? vec3(0.03, 0.028, 0.03) : vec3(0.20, 0.13, 0.08); gloss = 0.45; }
	else if (slot == 8) tone = vec3(0.045, 0.035, 0.035);
	else { tone = vec3(0.01); gloss = 0.1; }
}

void fragment() {
	ALBEDO = tone;
	ROUGHNESS = mix(gloss, gloss * 0.6, wetness * 0.5);
	RIM = 0.12;
}
