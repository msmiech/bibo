#version 430 core
/*
* The water: the swell of the sea (waves.glsl) with fine waves from moving noise on top and the ripples around the bear,
* the sky reflected (Fresnel), the glitter of the sun, turquoise where it is shallow and in the crests, white caps where
* the waves break and foam at the beaches. In the caves the water reflects the dark roof instead of the sky.
*/
#include "include/lighting.glsl"
#include "include/noise.glsl"
#include "include/waves.glsl"

in vec3 worldPosition;
in vec2 restPosition;
in float swellAmount;

layout(binding = 6) uniform sampler2D worldMap; //r: height of the ground, g: top of a cave roof, b: close to the coast, a: swell
layout(binding = 7) uniform sampler2D ripples; //height of the ripples around the bear (BIBO/World/WaterRipples.hpp)
uniform vec3 rippleArea; //xy: corner of the ripples in the world (x, z), z: size of their square
uniform bool transparent;

layout(location = 0) out vec4 fragColor;

float waves(vec2 p, float time)
{
	float height = 0.0;
	height += 0.50 * valueNoise(p * 0.15 + vec2(time * 0.05, time * 0.03));
	height += 0.25 * valueNoise(p * 0.37 - vec2(time * 0.07, -time * 0.04));
	height += 0.12 * valueNoise(p * 0.9 + vec2(-time * 0.11, time * 0.09));
	height += 0.06 * valueNoise(p * 2.1 + vec2(time * 0.17, time * 0.13));
	return height;
}

/**
* Slope of the ripples (x, z) and their height (y)
*/
vec3 rippleSlope(vec2 position)
{
	vec2 uv = (position - rippleArea.xy) / rippleArea.z;
	if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))))
	{
		return vec3(0.0);
	}
	float texel = 1.0 / float(textureSize(ripples, 0).x);
	float cell = rippleArea.z * texel;
	float left = textureLod(ripples, uv - vec2(texel, 0.0), 0.0).r, right = textureLod(ripples, uv + vec2(texel, 0.0), 0.0).r;
	float back = textureLod(ripples, uv - vec2(0.0, texel), 0.0).r, front = textureLod(ripples, uv + vec2(0.0, texel), 0.0).r;
	return vec3(right - left, 0.5 * (left + right + back + front), front - back) / vec3(2.0 * cell, 2.0, 2.0 * cell);
}

void main()
{
	vec3 position = worldPosition;
	vec3 toCamera = cameraPosition() - position;
	float distance = length(toCamera);
	vec3 V = toCamera / distance;
	float time = frameTime();

	//The swell: every wave down to the size of a few pixels
	float crowding, crest;
	vec3 N = waveNormal(restPosition, time, swellAmount, distance, 25.0, 80.0, crowding, crest);

	//Fine waves on top, calmer in the distance (no flickering)
	const float E = 0.08;
	float h = waves(position.xz, time);
	float dx = waves(position.xz + vec2(E, 0.0), time) - h;
	float dz = waves(position.xz + vec2(0.0, E), time) - h;
	float strength = 0.9 * (1.0 - smoothstep(30.0, 500.0, distance));
	vec3 ripple = rippleSlope(position.xz) * (1.0 - smoothstep(40.0, 70.0, distance));
	N = normalize(N + vec3(-dx / E * strength - ripple.x, 0.0, -dz / E * strength - ripple.z));

	vec2 mapPosition = (position.xz - frame.worldMap.xy) / frame.worldMap.z;
	vec4 map = all(greaterThanEqual(mapPosition, vec2(0.0))) && all(lessThanEqual(mapPosition, vec2(1.0))) ? texture(worldMap, mapPosition) : vec4(-40.0, -1e6, 0.0, 1.0);
	float depth = max(position.y - map.r, 0.0);
	bool underRoof = map.g > position.y;

	//Light in the water: dark blue in the deep, turquoise over sand and in the crests of the waves, where the light shines through
	float shallow = exp(-depth * 0.35);
	float lifted = smoothstep(0.15, 1.0, crest) * swellAmount;
	vec3 body = mix(vec3(0.004, 0.03, 0.045), vec3(0.03, 0.16, 0.15), max(shallow, 0.45 * lifted));
	vec3 ambient = underRoof ? vec3(0.04) : skyLight(vec3(0.0, 1.0, 0.0), 0.9);
	vec3 color = body * ambient * 1.4;

	//Reflection of the sky (or the cave roof)
	float NdotV = max(dot(N, V), 0.0);
	float fresnel = 0.02 + 0.98 * pow(1.0 - NdotV, 5.0);
	vec3 reflected = reflect(-V, N);
	reflected.y = abs(reflected.y);
	vec3 reflection = underRoof ? vec3(0.015, 0.02, 0.02) : skyLight(reflected, 0.04);
	color = mix(color, reflection, fresnel);

	//Glitter of the sun
	float shadow = underRoof ? 0.0 : sunShadow(position, vec3(0.0, 1.0, 0.0));
	vec3 H = normalize(sunDirection() + V);
	float NdotH = max(dot(N, H), 0.0);
	color += frame.sunColorNormalMapping.rgb * (pow(NdotH, 500.0) * 6.0 + pow(NdotH, 80.0) * 0.25) * shadow;

	//Foam where the waves reach the beach, white caps where the crests break (streaks that drift with the water),
	//a little on the rings of the ripples
	float foamLine = (1.0 - smoothstep(0.0, 0.7, depth)) * map.b;
	float foam = foamLine * smoothstep(0.35, 0.75, valueNoise(position.xz * 1.3 + vec2(time * 0.25, 0.0)) * 0.6 + 0.5 * (1.0 - depth / 0.7));
	float streaks = 0.55 * valueNoise(restPosition * 0.9 + vec2(time * 0.1, 0.0)) + 0.45 * valueNoise(restPosition * 2.7 - vec2(0.0, time * 0.15));
	foam += smoothstep(0.2, 0.36, crowding - 0.14 * streaks) * (0.35 + 0.65 * streaks);
	foam += smoothstep(0.02, 0.09, ripple.y) * 0.35;
	foam = min(foam, 1.0);
	color = mix(color, vec3(0.9, 0.94, 0.97) * ambient * 0.9, foam * 0.8);

	float alpha = transparent ? clamp(0.55 + depth * 0.2 + fresnel + foam, 0.0, 1.0) : 1.0;
	fragColor = vec4(applyFog(color, position), alpha);
}
