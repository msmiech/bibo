#version 430 core
/*
* Puts the ground fog (half resolution, Shader/ground_fog.frag) over the HDR image of the scene: the four closest fog
* pixels are blended by their distance (bilinear) and by how close their depth is to the depth of this pixel, so the
* fog stays sharp along the edges of the objects in front of it. Blended with ONE, SRC_ALPHA: color * a + rgb.
*/
#include "include/frame.glsl"

in vec2 uv;

layout(binding = 0) uniform sampler2D groundFog; //rgb: scattered light, a: transmittance
layout(binding = 8) uniform sampler2D sceneDepth;

layout(location = 0) out vec4 fragColor;

void main()
{
	ivec2 pixel = ivec2(gl_FragCoord.xy);
	ivec2 fullSize = textureSize(sceneDepth, 0);
	ivec2 halfSize = textureSize(groundFog, 0);
	float depth = viewDepth(texelFetch(sceneDepth, pixel, 0).r);
	vec2 halfPosition = gl_FragCoord.xy * 0.5 - 0.5;
	ivec2 base = ivec2(floor(halfPosition));
	vec2 f = halfPosition - vec2(base);
	vec4 sum = vec4(0.0);
	float total = 0.0;
	for (int y = 0; y <= 1; ++y)
	{
		for (int x = 0; x <= 1; ++x)
		{
			ivec2 texel = clamp(base + ivec2(x, y), ivec2(0), halfSize - 1);
			float sampleDepth = viewDepth(texelFetch(sceneDepth, min(texel * 2, fullSize - 1), 0).r);
			float bilinear = (x == 1 ? f.x : 1.0 - f.x) * (y == 1 ? f.y : 1.0 - f.y);
			float similar = 1.0 / (1e-3 + abs(sampleDepth - depth) / max(depth, 0.1));
			float weight = (bilinear + 1e-3) * similar;
			sum += texelFetch(groundFog, texel, 0) * weight;
			total += weight;
		}
	}
	fragColor = sum / total;
}
