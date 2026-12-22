shader_type spatial;
render_mode cull_back;
uniform sampler2D art_a : filter_linear_mipmap_anisotropic, repeat_disable;
uniform int door_mode = 0;
varying vec3 pos;
varying vec3 onrm;

float hash(vec3 p) { p = fract(p * 0.3183 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }

void vertex() { pos = VERTEX; onrm = NORMAL; }

void fragment() {
	vec4 a = texture(art_a, UV);
	if (a.r > 0.5) discard;
	if (door_mode == 1 && pos.x < 0.0 && a.a > 0.5) discard;
	if (door_mode == 2 && a.a < 0.5) discard;
	bool floor_ = onrm.y > 0.6 && pos.y < 0.7;
	bool roof = onrm.y < -0.4;
	// pillars and headliner are light, door cards and floor are dark
	float upper = smoothstep(0.95, 1.05, pos.y);
	vec3 c = mix(vec3(0.045, 0.046, 0.05), vec3(0.50, 0.485, 0.45), roof ? 1.0 : upper * 0.85);
	if (floor_) c = vec3(0.03);
	float n = hash(floor(pos * 700.0));
	ALBEDO = c * (0.88 + 0.24 * n) * (a.r > 0.40 ? 0.35 : 1.0);
	ROUGHNESS = 0.85;
	SPECULAR = 0.25;
}
