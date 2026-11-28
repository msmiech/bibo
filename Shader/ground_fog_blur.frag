#version 430 core
/*
* Blurs the ground fog (half resolution, Shader/ground_fog.frag) along one axis, five pixels wide, so the dither of the
* starts along the rays is not seen. Only pixels at about the same depth are mixed: the fog in front of an object does
* not bleed into the fog behind it.
*/
#include "include/frame.glsl"

in vec2 uv;

layout(binding = 0) uniform sampler2D groundFog;
layout(binding = 9) uniform sampler2D sceneDepth;
uniform ivec2 direction; //(1, 0) or (0, 1)

layout(location = 0) out vec4 result;

void main()
{
	ivec2 pixel = ivec2(gl_FragCoord.xy);
	ivec2 fullSize = textureSize(sceneDepth, 0);
	ivec2 halfSize = textureSize(groundFog, 0);
	//The depth that the fog of a half resolution pixel was marched to (ground_fog.frag)
	float depth = viewDepth(texelFetch(sceneDepth, min(pixel * 2, fullSize - 1), 0).r);
	const float WEIGHTS[5] = float[5](1.0, 2.0, 3.0, 2.0, 1.0);
	vec4 sum = vec4(0.0);
	float total = 0.0;
	for (int i = -2; i <= 2; ++i)
	{
		ivec2 texel = clamp(pixel + direction * i, ivec2(0), halfSize - 1);
		float sampleDepth = viewDepth(texelFetch(sceneDepth, min(texel * 2, fullSize - 1), 0).r);
		float weight = WEIGHTS[i + 2] * exp(-abs(sampleDepth - depth) / (0.03 * depth + 0.05));
		sum += texelFetch(groundFog, texel, 0) * weight;
		total += weight;
	}
	result = sum / total;
}
