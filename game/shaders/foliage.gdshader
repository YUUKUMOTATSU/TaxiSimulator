shader_type spatial;
render_mode cull_disabled, diffuse_burley, depth_prepass_alpha;
#include "common.gdshaderinc"
uniform sampler2D tex : source_color, filter_linear_mipmap;
uniform float ginkgo = 0.0;
uniform float autumn = 0.0;
varying float shade;
varying float rnd;

void vertex() {
	vec3 w = MODEL_MATRIX[3].xyz;
	rnd = hash2(floor(w.xz * 3.0));
	float t = TIME * 1.3 + rnd * 40.0;
	float sway = VERTEX.y * 0.006;
	VERTEX.x += sin(t + VERTEX.y) * sway;
	VERTEX.z += cos(t * 0.8 + VERTEX.x) * sway;
	shade = COLOR.r;
}

void fragment() {
	vec4 t = texture(tex, vec2(UV.x * 0.5 + 0.5 * ginkgo, UV.y));
	ALPHA = t.a;
	ALPHA_SCISSOR_THRESHOLD = 0.45;
	vec3 green = mix(vec3(0.060, 0.115, 0.028), vec3(0.095, 0.150, 0.040), rnd);
	vec3 gold = mix(vec3(0.62, 0.42, 0.03), vec3(0.42, 0.36, 0.05), rnd);
	vec3 russet = mix(vec3(0.34, 0.12, 0.03), vec3(0.22, 0.17, 0.04), rnd);
	vec3 c = mix(green, ginkgo > 0.5 ? gold : russet, autumn * (0.6 + 0.4 * rnd));
	ALBEDO = c * t.r * (0.55 + 0.75 * shade);
	ROUGHNESS = 0.8;
	SPECULAR = 0.12;
	BACKLIGHT = c * t.r * 0.45;
	AO = 0.45 + 0.55 * shade;
	if (!FRONT_FACING) NORMAL = -NORMAL;
}
