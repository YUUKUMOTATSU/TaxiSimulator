shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled;
#include "common.gdshaderinc"
// Stand-in for street lamps that are too far away for a real light.
varying float fade;
void vertex() {
	float d = length((MODELVIEW_MATRIX * vec4(VERTEX, 1.0)).xyz);
	VERTEX.y += 0.03 + 0.0008 * d;
	fade = smoothstep(55.0, 85.0, d) * smoothstep(700.0, 400.0, d);
}
void fragment() {
	float r = length(UV * 2.0 - 1.0);
	float f = pow(max(1.0 - r, 0.0), 1.6);
	ALBEDO = vec3(1.0, 0.84, 0.62) * f * night * fade * 0.17;
}
