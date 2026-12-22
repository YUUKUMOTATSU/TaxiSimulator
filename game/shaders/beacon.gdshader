shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, shadows_disabled, fog_disabled;
#include "common.gdshaderinc"
// Red obstacle lights on tall buildings: slow pulse, never smaller than two pixels.
varying float on;
void vertex() {
	vec3 w = MODEL_MATRIX[3].xyz;
	float t = TIME * 0.7 + hash2(floor(w.xz)) * 0.6;
	on = night * (0.35 + 0.65 * smoothstep(0.2, 0.9, sin(t * 6.283) * 0.5 + 0.5));
	vec4 c = VIEW_MATRIX * vec4(w, 1.0);
	float s = max(0.7, -c.z * 0.0035);
	c.xy += VERTEX.xy * s;
	POSITION = PROJECTION_MATRIX * c;
}
void fragment() {
	float r = length(UV * 2.0 - 1.0);
	ALBEDO = vec3(1.0, 0.05, 0.02) * pow(max(1.0 - r, 0.0), 2.0) * on * 3.0;
}
