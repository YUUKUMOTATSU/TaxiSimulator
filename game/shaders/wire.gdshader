shader_type spatial;
render_mode cull_disabled, unshaded, shadows_disabled;
// Overhead cables: ribbons that turn to the camera and never get thinner than a pixel.
varying float cover;

void vertex() {
	vec3 w = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	vec3 v = CAMERA_POSITION_WORLD - w;
	float d = length(v);
	float r = UV.y;
	float pix = d * 1.1 / (PROJECTION_MATRIX[1][1] * VIEWPORT_SIZE.y);
	cover = clamp(r / pix, 0.0, 1.0);
	vec3 s = normalize(cross(v / d, NORMAL));
	VERTEX += s * UV.x * max(r, pix);
}

void fragment() {
	ALBEDO = vec3(0.012);
	ALPHA = cover * 0.95;
}
