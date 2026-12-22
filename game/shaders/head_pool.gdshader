shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled;
#include "common.gdshaderinc"
// Light that the headlamps of background traffic throw on the road.
void vertex() {
	float d = length((MODELVIEW_MATRIX * vec4(VERTEX, 1.0)).xyz);
	VERTEX.y += 0.05 + 0.001 * d;
}
void fragment() {
	float along = UV.y;
	float w = mix(0.30, 0.98, along);
	float x = (UV.x * 2.0 - 1.0) / w;
	float f = smoothstep(1.0, 0.15, abs(x)) * smoothstep(0.0, 0.12, along) * pow(1.0 - along, 1.5);
	ALBEDO = vec3(0.92, 0.95, 1.0) * f * 0.085 * mix(1.0, 1.5, wetness);
}
