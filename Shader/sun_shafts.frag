#version 430 core
/*
* Shafts of sunlight in the haze, at half the resolution: from every pixel towards the sun on the screen, how much of the
* way is open sky (trees and hills in between leave dark streaks). Stronger towards the sun and in front of far things.
* The renderer leaves the pass out when the sun is behind the camera.
*/
#include "include/frame.glsl"
#include "include/dither.glsl"

in vec2 uv;

layout(binding = 9) uniform sampler2D sceneDepth;
uniform vec2 sunPosition; //on the screen (0 to 1), it can be outside of it
uniform int steps;

layout(location = 0) out vec4 fragColor;

void main()
{
	//How far the shafts reach towards the sun, and how quickly what is further along the way matters less
	const float REACH = 0.85;
	const float DECAY = 2.2;
	vec2 way = (sunPosition - uv) * REACH;
	float jitter = ditherThreshold();
	float open = 0.0, total = 0.0;
	for (int i = 0; i < steps; ++i)
	{
		float t = (float(i) + jitter) / float(steps);
		float weight = exp(-DECAY * t);
		//Beyond the border of the image: what is at the border
		vec2 position = clamp(uv + way * t, 0.0, 1.0);
		open += weight * step(1.0, textureLod(sceneDepth, position, 0.0).r);
		total += weight;
	}
	open /= total;

	float depth = textureLod(sceneDepth, uv, 0.0).r;
	vec4 world = frame.inverseViewProjection * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
	vec3 ray = world.xyz / world.w - cameraPosition();
	float distance = length(ray);
	float towardsSun = max(dot(ray / max(distance, 1e-4), sunDirection()), 0.0);
	float scattering = 0.45 * pow(towardsSun, 4.0) + 0.55 * pow(towardsSun, 24.0);
	//There is little air in front of what is close
	float air = 1.0 - exp(-distance * 0.03);
	//The color of the sky already has most of this light
	air *= depth < 1.0 ? 1.0 : 0.3;
	fragColor = vec4(frame.sunColorNormalMapping.rgb * (open * open * scattering * air), 1.0);
}
