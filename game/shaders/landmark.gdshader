shader_type spatial;
render_mode cull_disabled;
#include "common.gdshaderinc"
// Floodlit steel towers.
uniform vec3 glow : source_color = vec3(1.0, 0.4, 0.1);
uniform float height = 300.0;
varying vec4 vc;
varying float y;
void vertex() { vc = COLOR; y = VERTEX.y; }
void fragment() {
	ALBEDO = vc.rgb;
	ROUGHNESS = UV2.x;
	METALLIC = UV2.y;
	float up = 0.45 + 0.55 * clamp(dot((INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz, vec3(0.0, -0.6, 0.0)) + 0.6, 0.0, 1.0);
	EMISSION = (vc.a < 0.99 ? vc.rgb * 2.2 : (vc.rgb * 0.5 + 0.5) * glow * 0.75 * up) * night;
	if (!FRONT_FACING) NORMAL = -NORMAL;
}
