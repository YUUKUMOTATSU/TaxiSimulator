shader_type spatial;
render_mode cull_disabled;
#include "common.gdshaderinc"
// Street furniture. Vertex colour is the base colour, alpha marks lamps that
// come on at night; UV2.x is roughness, UV2.y metallic.
varying vec4 vc;

void vertex() { vc = COLOR; }

void fragment() {
	ALBEDO = vc.rgb;
	ROUGHNESS = UV2.x;
	METALLIC = UV2.y;
	EMISSION = vc.rgb * (1.0 - vc.a) * 14.0 * night;
	if (!FRONT_FACING) NORMAL = -NORMAL;
}
