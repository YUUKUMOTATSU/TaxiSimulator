shader_type spatial;
render_mode cull_disabled;
#include "common.gdshaderinc"
uniform sampler2D noise : filter_linear_mipmap_anisotropic, repeat_enable;
varying flat vec4 info;
varying vec3 pos;

void vertex() {
	info = floor(CUSTOM0 * 255.0 + 0.5);
	pos = VERTEX;
}

void fragment() {
	float r = hash1(info.y + 5.0), r1 = hash1(info.y + 29.0);
	vec4 n = texture(noise, pos.xz / 8.0);
	float px = length(fwidth(UV));
	float detail = 1.0 - smoothstep(0.03, 0.15, px);
	vec3 c;
	float rough = 0.85;
	if (info.w > 7.5) {           // pitched: UV.x along the eave, UV.y up the slope
		bool tile = r < 0.55;
		c = tile ? mix(vec3(0.10, 0.105, 0.115), vec3(0.17, 0.11, 0.085), step(0.75, r1)) : mix(vec3(0.13, 0.13, 0.13), vec3(0.20, 0.13, 0.11), step(0.6, r1));
		vec2 g = tile ? vec2(UV.x / 0.27, UV.y / 0.24) : vec2(UV.x / 0.9, UV.y / 0.20);
		float row = fract(g.y);
		c *= 1.0 - 0.45 * smoothstep(0.86, 0.98, row) * detail;
		if (tile) c *= 0.85 + 0.35 * abs(sin(g.x * 3.14159)) * detail;
		c *= 0.8 + 0.4 * n.r;
		rough = tile ? 0.45 : 0.8;
	} else {
		c = mix(vec3(0.30, 0.31, 0.30), vec3(0.22, 0.26, 0.23), step(0.6, r));
		c = mix(c, vec3(0.42, 0.42, 0.41), step(0.8, r1));
		c *= 0.7 + 0.5 * n.r;
		rough = 0.9;
	}
	c *= 1.0 - 0.35 * wetness;
	ALBEDO = c;
	ROUGHNESS = mix(rough, 0.25, wetness * 0.8);
	SPECULAR = 0.4;
}
