#ifndef WAVES_GLSL
#define WAVES_GLSL
//The swell of the sea: trochoidal waves (Gerstner waves), the same as BIBO/World/WaterWaves.cpp computes for the game
//(OceanWaves, which also sets these uniforms)

const int WAVE_COUNT = 6;
uniform vec4 waveDirections[WAVE_COUNT]; //xy: where the wave runs, z: wave number (2 pi / length), w: radians per second
uniform vec4 waveShapes[WAVE_COUNT]; //x: amplitude, y: phase, z: length
uniform float choppiness; //how far the water moves sideways compared with up and down

/**
* How much of a wave is left at a distance: all of it up to near times its length, nothing from far times its length on
* (waves that are too small for the triangles or the pixels there)
*/
float waveDetail(int wave, float distance, float near, float far)
{
	float crestToCrest = waveShapes[wave].z;
	return 1.0 - smoothstep(near * crestToCrest, far * crestToCrest, distance);
}

/**
* Where a point of the surface is, relative to where it rests in calm water
* @param swell How high the waves are there (0 calm to 1 open sea)
* @param near, far See waveDetail
*/
vec3 waveOffset(vec2 rest, float time, float swell, float distance, float near, float far)
{
	vec3 offset = vec3(0.0);
	for (int i = 0; i < WAVE_COUNT; ++i)
	{
		vec2 direction = waveDirections[i].xy;
		float angle = waveDirections[i].z * dot(direction, rest) - waveDirections[i].w * time + waveShapes[i].y;
		float amplitude = waveShapes[i].x * swell * waveDetail(i, distance, near, far);
		float sideways = -choppiness * amplitude * sin(angle);
		offset += vec3(direction.x * sideways, amplitude * cos(angle), direction.y * sideways);
	}
	return offset;
}

/**
* Normal of the surface at the point that rests at a position
* @param crowding Out: how much the water is pushed together there (0: not at all, towards 1: the crest breaks)
* @param height Out: of the point above the calm water
*/
vec3 waveNormal(vec2 rest, float time, float swell, float distance, float near, float far, out float crowding, out float height)
{
	//Derivatives of the position of the point along x and z
	vec3 alongX = vec3(1.0, 0.0, 0.0);
	vec3 alongZ = vec3(0.0, 0.0, 1.0);
	height = 0.0;
	for (int i = 0; i < WAVE_COUNT; ++i)
	{
		vec2 direction = waveDirections[i].xy;
		float number = waveDirections[i].z;
		float angle = number * dot(direction, rest) - waveDirections[i].w * time + waveShapes[i].y;
		float amplitude = waveShapes[i].x * swell * waveDetail(i, distance, near, far);
		float steepness = amplitude * number;
		float squeeze = choppiness * steepness * cos(angle);
		float slope = steepness * sin(angle);
		alongX -= vec3(direction.x * direction.x * squeeze, direction.x * slope, direction.x * direction.y * squeeze);
		alongZ -= vec3(direction.x * direction.y * squeeze, direction.y * slope, direction.y * direction.y * squeeze);
		height += amplitude * cos(angle);
	}
	//The area of a patch of the surface seen from above, compared with calm water
	crowding = 1.0 - (alongX.x * alongZ.z - alongX.z * alongZ.x);
	return normalize(cross(alongZ, alongX));
}

#endif
