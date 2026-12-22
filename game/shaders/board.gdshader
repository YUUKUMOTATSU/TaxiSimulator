shader_type spatial;
render_mode cull_back;
#include "common.gdshaderinc"
// Shop signs: boxes in the shop colour that light up after dark. COLOR.a is glow.
varying vec4 vc;
void vertex() { vc = COLOR; }
void fragment() {
	ALBEDO = vc.rgb;
	ROUGHNESS = 0.35;
	EMISSION = vc.rgb * vc.a * mix(0.05, 1.5, night);
}
