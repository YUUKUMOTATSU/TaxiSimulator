shader_type canvas_item;
// Road lines with a constant width on screen. UV holds the side vector.
uniform float half_px = 2.0;
uniform float metres = 0.0;      // minimum width in metres
uniform float scale = 1.0;       // pixels per metre
uniform vec4 tint : source_color = vec4(1.0);
void vertex() { VERTEX += UV * max(half_px / scale, metres); }
void fragment() { COLOR = tint; }
