shader_type spatial;
// Panels, trim and lamps. Artwork comes from the signed distance atlases made by
// tools/vehicles: A = glass, shut lines, black trim, door outline;
// B = clear lamps, chrome, amber lamps, red lamps.
render_mode cull_back, diffuse_burley, specular_schlick_ggx;

uniform sampler2D art_a : filter_linear_mipmap_anisotropic, repeat_disable;
uniform sampler2D art_b : filter_linear_mipmap_anisotropic, repeat_disable;
uniform vec3 paint : source_color = vec3(0.02, 0.03, 0.10);
uniform vec3 paint2 : source_color = vec3(0.02, 0.03, 0.10);
uniform float split_z = 9.0;          // paint2 is used below this height
uniform float stripe_z = -9.0;
uniform vec3 stripe : source_color = vec3(1.0);
uniform float flake = 0.35;
uniform bool opaque_glass = false;
uniform int door_mode = 0;            // 0 none, 1 cut the door out, 2 keep only the door
instance uniform vec3 tint : source_color = vec3(-1.0);
// x head (1 low, 2 high), y brake/tail (0..1), z left blink, w right blink
instance uniform vec4 lights = vec4(0.0);
instance uniform float dirt : hint_range(0.0, 1.0) = 0.12;

varying vec3 pos;
varying vec3 onrm;

const float RANGE = 0.045;

float edge(float s, float w) { return smoothstep(-w, w, (s - 0.5) * 2.0 * RANGE); }

float hash(vec3 p) { p = fract(p * 0.3183 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }

void vertex() {
	pos = VERTEX;
	onrm = NORMAL;
}

void fragment() {
	vec4 a = texture(art_a, UV);
	vec4 b = texture(art_b, UV);
	float w = clamp(length(fwidth(pos)) * 0.6, 0.0006, 0.03);
	bool left = pos.x < 0.0;
	if (door_mode == 1 && left && a.a > 0.5) discard;
	if (door_mode == 2 && a.a < 0.5) discard;
	if (!opaque_glass && a.r > 0.5) discard;

	vec3 base = tint.r >= 0.0 ? tint : (pos.y < split_z && split_z < 8.0 ? paint2 : paint);
	base = mix(base, stripe, 1.0 - smoothstep(0.045, 0.047, abs(pos.y - stripe_z)));
	float sparkle = hash(floor(pos * 900.0)) - 0.5;
	float rough = 0.28 + sparkle * 0.06 * flake;
	float metal = 0.45 * flake;
	base *= 1.0 + sparkle * 0.25 * flake;
	float coat = 1.0;

	// road film gathers low down and behind the wheels
	float film = dirt * smoothstep(0.75, 0.15, pos.y);
	base = mix(base, vec3(0.20, 0.18, 0.16), film * 0.6);
	rough = mix(rough, 0.8, film);

	float black = edge(b.r < 0.5 ? a.b : 0.0, w);
	base = mix(base, vec3(0.012), black);
	rough = mix(rough, 0.32, black);
	metal *= 1.0 - black;
	float chrome = edge(b.g, w);
	base = mix(base, vec3(0.86, 0.87, 0.89), chrome);
	metal = mix(metal, 1.0, chrome);
	rough = mix(rough, 0.13, chrome);

	float gap = edge(a.g, w * 1.2);
	base = mix(base, vec3(0.004), gap * 0.95);
	coat *= 1.0 - gap;
	rough = mix(rough, 0.9, gap);
	// soft shading that hugs the shut line
	float lip = smoothstep(0.012, 0.0, abs((a.g - 0.5) * 2.0 * RANGE));
	base *= 1.0 - 0.25 * lip;

	vec3 emit = vec3(0.0);
	float side_blink = left ? lights.z : lights.w;
	float lens_r = edge(b.r, w), lens_a = edge(b.b, w), lens_t = edge(b.a, w);
	float lens = max(max(lens_r, lens_a), lens_t);
	if (lens > 0.0) {
		// ribbed reflector behind a clear cover
		vec2 g = vec2(pos.x * 60.0, pos.y * 60.0);
		float rib = 0.6 + 0.4 * abs(fract(g.x) - 0.5) * 2.0;
		float depth = clamp((max(max(b.r, b.b), b.a) - 0.5) * 3.0, 0.0, 1.0);
		vec3 clear = mix(vec3(0.10), vec3(0.75, 0.78, 0.82) * rib, depth);
		vec3 amber = mix(vec3(0.20, 0.05, 0.0), vec3(0.95, 0.38, 0.03) * rib, depth);
		vec3 red = mix(vec3(0.12, 0.0, 0.0), vec3(0.62, 0.015, 0.02) * rib, depth);
		vec3 lc = clear * lens_r;
		lc = mix(lc, red, lens_t);
		lc = mix(lc, amber, lens_a);
		base = mix(base, lc, lens);
		metal = mix(metal, 0.35, lens);
		rough = mix(rough, 0.08, lens);
		vec2 q = pos.xy;
		float bulb = depth * rib;
		emit += vec3(1.0, 0.95, 0.86) * lens_r * (1.0 - lens_t) * bulb * lights.x * 9.0;
		emit += vec3(1.0, 0.03, 0.02) * lens_t * (1.0 - lens_a) * (0.25 + 0.75 * bulb) * lights.y * 5.0;
		emit += vec3(1.0, 0.36, 0.02) * lens_a * bulb * side_blink * 7.0;
	}
	if (opaque_glass) {
		float gl = edge(a.r, w);
		base = mix(base, vec3(0.012, 0.016, 0.018), gl);
		metal = mix(metal, 0.0, gl);
		rough = mix(rough, 0.04, gl);
		emit *= 1.0 - gl;
	}
	ALBEDO = base;
	METALLIC = metal;
	ROUGHNESS = clamp(rough, 0.03, 1.0);
	SPECULAR = 0.5;
	CLEARCOAT = coat * (1.0 - film) * 0.9;
	CLEARCOAT_ROUGHNESS = 0.05 + 0.4 * film;
	EMISSION = emit;
	AO = 1.0 - 0.5 * smoothstep(0.34, 0.16, pos.y);
}
