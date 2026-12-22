shader_type spatial;
render_mode cull_disabled;
#include "common.gdshaderinc"
uniform sampler2D noise : filter_linear_mipmap_anisotropic, repeat_enable;
varying vec3 pos;

void vertex() { pos = VERTEX; NORMAL = vec3(0.0, 1.0, 0.0); }

float h(vec2 p) {
	return texture(noise, p / 16.0 + TIME * vec2(0.006, 0.004)).r + 0.6 * texture(noise, p / 8.0 - TIME * vec2(0.008, -0.005)).g
		+ 0.3 * texture(noise, p / 2.0 + TIME * vec2(0.02, 0.013)).g;
}

void fragment() {
	vec2 p = pos.xz;
	float e = 0.12;
	float a = h(p);
	vec2 g = vec2(h(p + vec2(e, 0.0)) - a, h(p + vec2(0.0, e)) - a) / e;
	float fade = 1.0 / (1.0 + length(VERTEX) * 0.02);
	g *= 0.16 * (0.35 + 0.65 * fade);
	if (rain_amount > 0.01) g += ripples(p, TIME) * 0.4;
	ALBEDO = vec3(0.018, 0.035, 0.032);
	ROUGHNESS = 0.06 + 0.12 * (1.0 - fade);
	SPECULAR = 0.6;
	NORMAL = normalize((VIEW_MATRIX * vec4(normalize(vec3(-g.x, 1.0, -g.y)), 0.0)).xyz);
}
