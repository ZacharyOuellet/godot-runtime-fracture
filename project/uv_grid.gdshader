shader_type spatial;

uniform vec4 color_a : source_color = vec4(1);
uniform vec4 color_b : source_color = vec4(0);
uniform vec2 squares_per_uv_unit = vec2(8.0);

void fragment() {
	vec2 square = floor(UV * squares_per_uv_unit);
	float checker = mod(square.x + square.y, 2.0);
	ALBEDO = mix(color_a.rgb, color_b.rgb, checker);
}
