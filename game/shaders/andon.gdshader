shader_type spatial;
uniform sampler2D atlas : source_color, filter_linear_mipmap_anisotropic;
uniform float rows = 6.0;
instance uniform float cell = 0.0;
instance uniform float lit = 1.0;
varying vec3 pos;
varying vec3 onrm;

void vertex() { pos = VERTEX; onrm = NORMAL; }

void fragment() {
	vec3 body = vec3(1.0, 0.93, 0.74);
	float face = step(0.55, abs(onrm.z));
	vec2 uv = vec2(pos.x * sign(onrm.z) / 0.40 + 0.5, 1.0 - (pos.y - 0.012) / 0.150);
	if (face > 0.5 && uv.x > 0.0 && uv.x < 1.0 && uv.y > 0.0 && uv.y < 1.0)
		body = texture(atlas, vec2(uv.x, (uv.y + cell) / rows)).rgb;
	ALBEDO = body * 0.8;
	EMISSION = body * lit * 1.6;
	ROUGHNESS = 0.3;
	CLEARCOAT = 0.6;
}
