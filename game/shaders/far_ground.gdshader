shader_type spatial;
render_mode cull_disabled;
#include "common.gdshaderinc"
uniform sampler2D noise : filter_linear_mipmap_anisotropic, repeat_enable;
varying vec3 pos;
void vertex() { pos = VERTEX; NORMAL = vec3(0.0, 1.0, 0.0); }
void fragment() {
	vec4 a = texture(noise, pos.xz / 700.0), b = texture(noise, pos.xz / 90.0);
	ALBEDO = mix(vec3(0.20, 0.20, 0.19), vec3(0.09, 0.11, 0.06), smoothstep(0.5, 0.62, a.r)) * (0.6 + 0.7 * b.r);
	ROUGHNESS = 0.95;
	// carpet of city lights
	float s = step(0.955, hash2(floor(pos.xz / 14.0)));
	EMISSION = vec3(1.0, 0.75, 0.45) * s * night * 0.5;
	NORMAL = normalize((VIEW_MATRIX * vec4(0.0, 1.0, 0.0, 0.0)).xyz);
}
