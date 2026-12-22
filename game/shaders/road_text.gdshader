shader_type spatial;
render_mode cull_disabled;
#include "common.gdshaderinc"
// Lettering on the carriageway: INSTANCE_CUSTOM.x is the atlas cell (8 x 4).
uniform sampler2D tex : source_color, filter_linear_mipmap_anisotropic;
varying flat float cell;

void vertex() {
	cell = INSTANCE_CUSTOM.x;
	NORMAL = vec3(0.0, 1.0, 0.0);
	VERTEX.y += 0.0008 * length((MODELVIEW_MATRIX * vec4(VERTEX, 1.0)).xyz);
}

void fragment() {
	vec2 c = vec2(mod(cell, 8.0), floor(cell / 8.0));
	vec4 t = texture(tex, (c + clamp(UV, 0.004, 0.996)) / vec2(8.0, 4.0));
	ALBEDO = t.rgb * 0.78 * (1.0 - 0.3 * wetness);
	ALPHA = t.a;
	ROUGHNESS = mix(0.7, 0.3, wetness);
}
