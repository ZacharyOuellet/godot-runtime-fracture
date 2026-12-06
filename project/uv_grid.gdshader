shader_type spatial;

uniform vec4 base_color : source_color = vec4(0.16, 0.36, 0.55, 1.0);
uniform vec4 line_color : source_color = vec4(0.65, 0.83, 0.97, 1.0);
uniform vec2 repeats = vec2(12.0);
uniform float volume_repeats = 0.0;

varying vec3 source_position;

void vertex() {
	// Fragment meshes retain source-local vertex coordinates when their nodes move.
	source_position = VERTEX;
}

vec3 uv_grid(vec2 grid_uv) {
	vec2 distance_to_line = abs(fract(grid_uv - 0.5) - 0.5);
	vec2 width = max(fwidth(grid_uv), vec2(0.001));
	vec2 lines = 1.0 - smoothstep(vec2(0.04), vec2(0.04) + width, distance_to_line);
	float checker = mod(floor(grid_uv.x) + floor(grid_uv.y), 2.0);
	return mix(base_color.rgb * mix(0.84, 1.0, checker), line_color.rgb, max(lines.x, lines.y));
}

vec3 volume_grid(vec3 position) {
	// Intersect one 3D grid with all cap planes so the pattern meets across edges.
	vec3 coordinates = position * volume_repeats + vec3(0.19, 0.35, 0.53);
	vec3 distance_to_line = abs(fract(coordinates - 0.5) - 0.5);
	vec3 width = max(fwidth(coordinates), vec3(0.001));
	vec3 bands = 1.0 - smoothstep(vec3(0.025), vec3(0.025) + width, distance_to_line);
	float line = max(max(bands.x, bands.y), bands.z);
	return mix(base_color.rgb, line_color.rgb, line);
}

void fragment() {
	ALBEDO = volume_repeats > 0.0 ? volume_grid(source_position) : uv_grid(UV * repeats);
	ROUGHNESS = 0.82;
}
