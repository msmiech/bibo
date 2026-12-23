#version 430 core
/*
* A level of the bloom at half the resolution of the level above it: 13 bilinear samples in overlapping boxes, so that
* small bright points do not flicker when they move (Jorge Jimenez, "Next Generation Post Processing in Call of Duty:
* Advanced Warfare", 2014)
*/
in vec2 uv;

layout(binding = 0) uniform sampler2D image;

out vec4 fragColor;

vec3 tap(vec2 offset)
{
	return texture(image, uv + offset / vec2(textureSize(image, 0))).rgb;
}

void main()
{
	vec3 inner = tap(vec2(-1.0, -1.0)) + tap(vec2(1.0, -1.0)) + tap(vec2(-1.0, 1.0)) + tap(vec2(1.0, 1.0));
	vec3 corners = tap(vec2(-2.0, -2.0)) + tap(vec2(2.0, -2.0)) + tap(vec2(-2.0, 2.0)) + tap(vec2(2.0, 2.0));
	vec3 sides = tap(vec2(-2.0, 0.0)) + tap(vec2(2.0, 0.0)) + tap(vec2(0.0, -2.0)) + tap(vec2(0.0, 2.0));
	fragColor = vec4(tap(vec2(0.0)) * 0.125 + inner * 0.125 + corners * 0.03125 + sides * 0.0625, 1.0);
}
