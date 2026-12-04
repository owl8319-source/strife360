#version 450
// Strife 360: a CRT's look. Across, each pixel is sharp, as sharp.frag draws it; down, each of Strife's lines is a
// scanline, brightest in its middle and dimmer towards its edges, a bright colour's line wider, as a monitor's beam
// blooms. Best with Crispness' High Resolution off: 200 lines, each 3.6 of the screen's 720.
//
// size and scale as sharp.frag's (xenon/i_video.c sets them). The sampler filters (XSDK_FILTER_LINEAR).
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_frame;
layout(push_constant) uniform Push { vec4 size; vec4 scale; vec4 tint; } pc;

void main()
{
	vec2 texel = v_uv * pc.size.xy;

	// Across: sharp bilinear.
	float flat_range = 0.5 - pc.scale.z * 0.5;
	float from_middle = fract(texel.x) - 0.5;
	float edge = from_middle - min(max(from_middle, -flat_range), flat_range);
	float x = floor(texel.x) + edge * pc.scale.x + 0.5;

	// Down: the line's own colour, from its middle.
	float y = floor(texel.y) + 0.5;
	vec3 colour = texture(u_frame, vec2(x, y) * pc.size.zw).rgb;

	// The beam: full in the line's middle, a quarter at its edges; a bright colour fills more of the line.
	float from_line_middle = fract(texel.y) - 0.5;
	float beam = exp2(from_line_middle * from_line_middle * -8.0);
	float brightness = dot(colour, vec3(0.299, 0.587, 0.114));
	float shade = mix(beam, 1.0, brightness * 0.5);

	// Brighter overall, as the dark between lines takes some of the picture's light.
	// The palette's flash, with true colour (xenon/i_video.c, I_SetPalette), over the picture.
	o_color = vec4(mix(colour * (shade * 1.25), pc.tint.rgb, pc.tint.a), 1.0);
}
