shader_type spatial;
render_mode cull_disabled;
#include "common.gdshaderinc"
// Traffic light heads. INSTANCE_CUSTOM = own offset, green time, arrow time, cycle.
// Vertex alpha marks the lamp: 1 none, 0.9 green, 0.8 yellow, 0.7 red, 0.6 arrow, 0.5 walk, 0.4 stop.
varying flat vec4 plan;
varying vec4 vc;

void vertex() { plan = INSTANCE_CUSTOM; vc = COLOR; }

void fragment() {
	float t = mod(signal_time - plan.x, plan.w);
	int lamp = int(floor((1.0 - vc.a) * 10.0 + 0.5));
	float on = 0.0;
	bool green = t < plan.y, yellow = !green && t < plan.y + 3.0;
	bool arrow = !green && !yellow && t < plan.y + 3.0 + plan.z;
	if (lamp == 1) on = float(green);
	else if (lamp == 2) on = float(yellow);
	else if (lamp == 3) on = float(!green && !yellow);
	else if (lamp == 4) on = float(arrow);
	else if (lamp == 5) on = t < plan.y - 9.0 ? 1.0 : (t < plan.y - 4.0 ? step(0.5, fract(t * 2.0)) : 0.0);
	else if (lamp == 6) on = t < plan.y - 4.0 ? 0.0 : 1.0;
	vec3 c = vc.rgb;
	float m = 1.0;
	if (lamp > 0) {
		vec2 u = UV * 2.0 - 1.0;
		float r = length(u);
		if (lamp <= 3) {
			// LED dots
			vec2 g = fract(UV * 15.0) - 0.5;
			m = (1.0 - smoothstep(0.86, 0.94, r)) * mix(1.0, 0.65 + 0.6 * smoothstep(0.42, 0.1, length(g)), 1.0 - smoothstep(0.02, 0.2, length(fwidth(UV)) * 8.0));
		} else if (lamp == 4) {
			float shaft = step(abs(u.y), 0.13) * step(-0.6, u.x) * step(u.x, 0.2);
			float head = step(abs(u.y), 0.42 * (0.72 - u.x)) * step(0.1, u.x);
			m = max(shaft, head);
			if (on < 0.5) c = vec3(0.02);
		} else {
			// pedestrian figures
			float body = step(length(u - vec2(0.0, -0.62)), 0.16);
			if (lamp == 5) body = max(body, max(step(abs(u.x + u.y * 0.15), 0.13) * step(-0.45, u.y) * step(u.y, 0.15),
				step(abs(abs(u.x) - (u.y - 0.05) * 0.5), 0.10) * step(0.1, u.y) * step(u.y, 0.8)));
			else body = max(body, step(abs(u.x), 0.2) * step(-0.42, u.y) * step(u.y, 0.8));
			m = body;
		}
	}
	ALBEDO = lamp > 0 ? c * 0.10 : c;
	EMISSION = c * m * on * mix(7.0, 3.4, night);
	ROUGHNESS = lamp > 0 ? 0.25 : 0.55;
	if (!FRONT_FACING) NORMAL = -NORMAL;
}
