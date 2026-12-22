shader_type spatial;
render_mode blend_mix, depth_draw_never, cull_back, specular_schlick_ggx;

uniform sampler2D art_a : filter_linear_mipmap_anisotropic, repeat_disable;
uniform int door_mode = 0;
uniform float shade = 0.18;
global uniform float rain_amount;
varying vec3 pos;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

void vertex() { pos = VERTEX; }

void fragment() {
	vec4 a = texture(art_a, UV);
	if (a.r <= 0.5) discard;
	if (door_mode == 1 && pos.x < 0.0 && a.a > 0.5) discard;
	if (door_mode == 2 && a.a < 0.5) discard;
	// rear cabin glass is tinted, the front stays clear
	float tint = pos.z > 0.05 ? shade * 2.6 : shade * 0.5;
	float f = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 4.0);
	ALBEDO = vec3(0.01, 0.018, 0.018);
	ALPHA = clamp(tint + 0.65 * f + 0.06, 0.0, 0.95);
	// ceramic dot band along the edges
	ALPHA = mix(1.0, ALPHA, smoothstep(0.5, 0.60, a.r));
	METALLIC = 0.0;
	ROUGHNESS = 0.02;
	SPECULAR = 0.6;
	if (rain_amount > 0.01) {
		vec2 g = UV * 900.0;
		vec2 c = floor(g);
		float h = hash(c);
		float d = length(fract(g) - 0.5 - 0.25 * vec2(h - 0.5, hash(c + 7.0) - 0.5));
		float drop = smoothstep(0.32, 0.22, d) * step(1.0 - rain_amount * 0.45, h);
		NORMAL = normalize(NORMAL + drop * vec3(fract(g) - 0.5, 0.0) * 1.4);
		ALPHA = clamp(ALPHA + drop * 0.22, 0.0, 1.0);
	}
}
