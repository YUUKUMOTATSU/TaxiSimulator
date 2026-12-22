global uniform float rain_amount;     // falling right now, 0..1
global uniform float wetness;         // water left on the ground, 0..1
global uniform float night;           // 0 day .. 1 night
global uniform float lit_share;       // share of windows with the light on
global uniform float signal_time;

float hash1(float n) { return fract(sin(n * 12.9898) * 43758.5453); }
float hash2(vec2 p) {
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}
vec2 hash22(vec2 p) {
	vec3 q = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
	q += dot(q, q.yzx + 33.33);
	return fract((q.xx + q.yz) * q.zy);
}
float vnoise(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash2(i), hash2(i + vec2(1, 0)), f.x), mix(hash2(i + vec2(0, 1)), hash2(i + vec2(1, 1)), f.x), f.y);
}
// 1 inside [a, b], softened by the pixel footprint w
float box1(float x, float a, float b, float w) { return smoothstep(a - w, a + w, x) * (1.0 - smoothstep(b - w, b + w, x)); }
float box2(vec2 p, vec2 a, vec2 b, float w) { return box1(p.x, a.x, b.x, w) * box1(p.y, a.y, b.y, w); }
// expanding rings of falling drops, returns a slope
vec2 ripples(vec2 p, float t) {
	vec2 s = vec2(0.0);
	for (int k = 0; k < 2; k++) {
		vec2 q = p * (k == 0 ? 5.0 : 7.3) + float(k) * 3.7;
		vec2 c = floor(q);
		vec2 h = hash22(c);
		float age = fract(t * (0.9 + 0.5 * h.x) + h.y);
		vec2 d = fract(q) - 0.5 - (h - 0.5) * 0.4;
		float r = length(d);
		float ring = sin((r - age * 0.45) * 60.0) * smoothstep(0.06, 0.0, abs(r - age * 0.45)) * (1.0 - age);
		s += d / max(r, 0.01) * ring * step(h.x, rain_amount);
	}
	return s;
}
