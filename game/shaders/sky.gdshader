shader_type sky;
#include "common.gdshaderinc"
uniform vec3 sun_dir = vec3(0.3, 0.6, 0.4);
uniform float cloud = 0.35;            // cover
uniform sampler2D noise : filter_linear_mipmap, repeat_enable;

float fbm(vec2 p) {
	return texture(noise, p).r * 0.55 + texture(noise, p * 2.7 + 0.3).r * 0.28 + texture(noise, p * 7.1 + 0.7).g * 0.17;
}

void sky() {
	vec3 d = normalize(EYEDIR);
	float h = max(d.y, 0.0);
	float s = sun_dir.y;
	float day = smoothstep(-0.10, 0.22, s);
	float dusk = smoothstep(-0.22, 0.02, s) * smoothstep(0.42, 0.06, s);
	float mu = max(dot(d, sun_dir), 0.0);
	vec3 zen = mix(vec3(0.006, 0.008, 0.016), vec3(0.085, 0.22, 0.56), day);
	vec3 hor = mix(vec3(0.045, 0.036, 0.034), vec3(0.52, 0.66, 0.82), day);
	hor = mix(hor, vec3(0.85, 0.42, 0.18), dusk * 0.75 * (0.35 + 0.65 * pow(mu * 0.5 + 0.5, 2.0)));
	zen = mix(zen, vec3(0.16, 0.18, 0.36), dusk * 0.5);
	vec3 c = mix(hor, zen, pow(h, 0.42));
	// glow and disc
	vec3 sc = mix(vec3(1.0, 0.45, 0.16), vec3(1.0, 0.95, 0.86), smoothstep(0.0, 0.4, s));
	float vis = smoothstep(-0.05, 0.02, s) * (1.0 - smoothstep(0.55, 0.9, cloud));
	c += sc * (pow(mu, 12.0) * 0.16 + pow(mu, 180.0) * 0.5) * vis * (0.4 + 0.6 * dusk + 0.3 * day);
	if (!AT_CUBEMAP_PASS) c += sc * smoothstep(0.99994, 0.99997, mu) * 40.0 * vis;
	// stars, washed out near the city horizon
	if (night > 0.5 && !AT_CUBEMAP_PASS) {
		vec3 g = floor(d * 180.0);
		float r = hash2(g.xy + g.z * 17.0);
		c += vec3(0.5) * step(0.9985, r) * smoothstep(0.25, 0.8, h) * (night - 0.5) * (1.0 - cloud);
	}
	// cloud sheet
	if (d.y > 0.01) {
		vec2 p = d.xz / (d.y + 0.12) * 0.09 + TIME * vec2(0.0006, 0.0003);
		float n = fbm(p);
		float lo = 0.74 - cloud * 0.52;
		float a = smoothstep(lo, lo + 0.16, n) * smoothstep(0.01, 0.16, d.y);
		float n2 = fbm(p + sun_dir.xz * 0.012);
		float lit = clamp(0.62 + (n - n2) * 5.0, 0.15, 1.2);
		vec3 bright = mix(vec3(0.055, 0.048, 0.046), mix(vec3(0.92, 0.94, 0.97), vec3(0.42, 0.45, 0.49), smoothstep(0.55, 0.95, cloud)), day);
		bright = mix(bright, vec3(1.0, 0.52, 0.30), dusk * 0.65);
		vec3 cc = bright * lit * mix(1.0, 0.75, smoothstep(lo, lo + 0.5, n));
		cc += sc * pow(mu, 8.0) * 0.35 * vis * (1.0 - a);
		c = mix(c, cc, a * 0.92);
	}
	c = mix(c, hor * 0.55, smoothstep(0.0, -0.12, d.y));
	COLOR = c;
}
