shader_type spatial;
render_mode cull_disabled, diffuse_burley;
#include "common.gdshaderinc"
// Every horizontal surface. kind: 0 carriageway, 1 sidewalk, 2 plots and alleys,
// 3 grass, 4 bare ground, 5 ballast, 6 white paint, 7 yellow paint, 8 concrete.
uniform int kind = 0;
uniform sampler2D tex : filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_n : filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D wear : filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D noise : filter_linear_mipmap_anisotropic, repeat_enable;
varying vec3 pos;

void vertex() {
	pos = VERTEX;
	if (kind >= 6 && kind < 8) VERTEX.y += 0.0005 * length((MODELVIEW_MATRIX * vec4(VERTEX, 1.0)).xyz);
	NORMAL = vec3(0.0, 1.0, 0.0);
}

void fragment() {
	vec2 p = pos.xz;                 // tile local, every period divides 256 m
	vec4 n0 = texture(noise, p / 16.0);
	vec4 n1 = texture(noise, p / 64.0);
	vec3 c;
	vec2 nn = vec2(0.0);
	float rough = 0.85;
	float ao = 1.0;
	float porous = 0.5;              // how much a surface darkens when wet
	if (kind == 0 || kind == 6 || kind == 7) {
		vec4 a = texture(tex, p / 2.0);
		vec4 w = texture(wear, p / 12.8);
		w.r *= smoothstep(0.50, 0.75, n1.b);
		float tone = 0.115 + 0.05 * (a.r - 0.4) + 0.035 * (n1.b - 0.5) + 0.02 * (n0.r - 0.5);
		// resurfaced patches
		float patch_ = step(0.60, n1.r) * 0.018;
		tone -= patch_;
		tone = mix(tone, 0.045, w.r * 0.6);
		c = vec3(tone, tone * 1.0, tone * 1.015);
		nn = (texture(tex_n, p / 2.0).rg * 2.0 - 1.0) * 0.8;
		rough = 0.86 - 0.12 * n0.g;
		if (kind != 0) {
			float keep = smoothstep(0.20, 0.42, w.g + (a.g - 0.5) * 0.35 + 0.12);
			vec3 paint = kind == 6 ? vec3(0.66, 0.66, 0.63) : vec3(0.70, 0.42, 0.05);
			paint *= 0.80 + 0.2 * n0.r;
			c = mix(c, paint, keep * 0.95);
			nn *= 1.0 - 0.6 * keep;
			rough = mix(rough, 0.62, keep);
			porous = mix(0.5, 0.2, keep);
		}
	} else if (kind == 1) {
		vec4 a = texture(tex, p / 1.6);
		vec3 warm = vec3(0.36, 0.31, 0.27), cool = vec3(0.33, 0.33, 0.32);
		c = mix(cool, warm, step(0.5, hash2(floor(p / 256.0 + 0.5))) * 0.4 + 0.5 * n1.b) * (0.78 + 0.30 * a.r) * (0.80 + 0.35 * n0.b);
		c *= mix(0.55, 1.0, a.g);
		nn = (texture(tex_n, p / 1.6).rg * 2.0 - 1.0) * 0.9;
		rough = 0.82;
	} else if (kind == 2) {
		// private plots: concrete, gravel and old asphalt patchwork
		vec4 a = texture(tex, p / 4.0);
		float k = smoothstep(0.42, 0.58, n1.r);
		c = mix(vec3(0.25, 0.245, 0.235), vec3(0.155, 0.155, 0.155), k) * (0.75 + 0.6 * a.r) * (0.75 + 0.45 * n0.r);
		nn = (texture(tex_n, p / 2.0).rg * 2.0 - 1.0) * 0.6;
		rough = 0.92;
	} else if (kind == 3) {
		vec4 a = texture(tex, p / 2.0);
		c = mix(vec3(0.055, 0.085, 0.022), vec3(0.125, 0.135, 0.045), n1.g * 0.6 + n0.b * 0.5) * (0.45 + 1.0 * a.r);
		nn = texture(tex_n, p / 2.0).rg * 2.0 - 1.0;
		rough = 0.95;
	} else if (kind == 4) {
		c = mix(vec3(0.30, 0.235, 0.165), vec3(0.38, 0.32, 0.24), n0.r) * (0.8 + 0.3 * n1.g);
		nn = (texture(tex_n, p / 2.0).rg * 2.0 - 1.0) * 0.5;
		rough = 0.96;
	} else if (kind == 5) {
		vec4 a = texture(tex, p / 0.8);
		c = mix(vec3(0.20, 0.16, 0.13), vec3(0.33, 0.30, 0.27), a.r) * (0.35 + 1.1 * a.g);
		nn = (texture(tex_n, p / 0.8).rg * 2.0 - 1.0) * 1.6;
		rough = 0.96;
	} else {
		c = vec3(0.36, 0.355, 0.34) * (0.72 + 0.35 * n0.r) * (0.85 + 0.25 * n1.b);
		nn = (texture(tex_n, p / 4.0).rg * 2.0 - 1.0) * 0.35;
		rough = 0.88;
	}
	// rain: everything darkens, hollows fill up and mirror the sky
	float wet = wetness;
	if (wet > 0.01) {
		float hollow = kind == 3 || kind == 5 ? 0.0 : smoothstep(0.66 - 0.16 * wet, 0.46 - 0.06 * wet, n0.b * 0.6 + n1.g * 0.4 + 0.08);
		float film = kind == 3 ? 0.35 : 0.85;
		c *= 1.0 - wet * porous;
		rough = mix(rough, 0.13, pow(wet, 0.6) * film);
		nn *= 1.0 - 0.72 * wet;
		float pud = hollow * wet;
		rough = mix(rough, 0.03, pud);
		nn = mix(nn, vec2(0.0), pud);
		c *= 1.0 - 0.35 * pud;
		if (rain_amount > 0.01) nn += ripples(p, TIME) * 0.6 * (0.3 + 0.7 * pud) * smoothstep(30.0, 6.0, length(VERTEX));
	}
	ALBEDO = c;
	ROUGHNESS = rough;
	SPECULAR = 0.5;
	AO = ao;
	NORMAL = normalize((VIEW_MATRIX * vec4(normalize(vec3(nn.x, 1.0, -nn.y)), 0.0)).xyz);
}
