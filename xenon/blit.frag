#version 450
// Strife's frame, its palette already turned into colours on the CPU: the Pixel and Smooth scaling (point sampled or
// filtered, as xenon/i_video.c's sampler says). Sharp and CRT have their own shaders, sharp.frag and crt.frag.
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_frame;
// The palette's flash, with true colour (xenon/i_video.c, I_SetPalette): its colour, then how much of it.
layout(push_constant) uniform Push { vec4 tint; } pc;

void main()
{
	vec4 colour = texture(u_frame, v_uv);
	o_color = vec4(mix(colour.rgb, pc.tint.rgb, pc.tint.a), 1.0);
}
