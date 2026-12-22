shader_type spatial;
render_mode cull_back, depth_draw_never;
#include "common.gdshaderinc"
// Text on shop signs; tex is a glyph page owned by the text server.
uniform sampler2D tex : filter_linear_mipmap_anisotropic;
varying vec4 vc;
void vertex() { vc = COLOR; }
void fragment() {
	ALBEDO = vc.rgb;
	ALPHA = texture(tex, UV).a;
	ROUGHNESS = 0.35;
	EMISSION = vc.rgb * vc.a * mix(0.05, 1.9, night);
}
