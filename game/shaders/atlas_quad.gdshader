shader_type spatial;
// Small printed or luminous panel that shows one cell of an atlas.
render_mode cull_disabled;
uniform sampler2D atlas : source_color, filter_linear_mipmap_anisotropic;
uniform vec2 cells = vec2(1.0);
uniform float glow = 0.0;
uniform float rough = 0.35;
instance uniform float cell = 0.0;

void fragment() {
	vec2 c = vec2(mod(cell, cells.x), floor(cell / cells.x));
	vec3 t = texture(atlas, (c + UV) / cells).rgb;
	ALBEDO = t * (1.0 - min(glow, 0.8));
	EMISSION = t * glow;
	ROUGHNESS = rough;
}
