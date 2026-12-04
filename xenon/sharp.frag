#version 450
// Strife 360: sharp bilinear scaling. Strife's 400 (or 200) lines go onto 720, not a whole multiple, so point
// sampling makes some pixels a row taller than others and filtering blurs them all. This keeps each pixel's middle
// flat, as point sampling does, and blends only across the last screen pixel at its edges: even and crisp.
//
// size: the frame's width and height in pixels, then 1 over each; scale: screen pixels per frame pixel across and
// down, then 1 over each (xenon/i_video.c sets them). The sampler filters (XSDK_FILTER_LINEAR).
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_frame;
layout(push_constant) uniform Push { vec4 size; vec4 scale; vec4 tint; } pc;

void main()
{
	vec2 texel = v_uv * pc.size.xy;
	// How far from a pixel's middle its flat part reaches, in frame pixels.
	vec2 flat_range = vec2(0.5, 0.5) - pc.scale.zw * 0.5;
	vec2 from_middle = fract(texel) - vec2(0.5, 0.5);
	vec2 edge = from_middle - min(max(from_middle, -flat_range), flat_range);
	vec2 at = floor(texel) + edge * pc.scale.xy + vec2(0.5, 0.5);

	vec4 colour = texture(u_frame, at * pc.size.zw);
	// The palette's flash, with true colour (xenon/i_video.c, I_SetPalette): its colour, then how much of it.
	o_color = vec4(mix(colour.rgb, pc.tint.rgb, pc.tint.a), 1.0);
}
