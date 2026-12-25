#version 430 core
/*
* The sky behind everything (drawn after the opaque geometry, at the far plane): the environment cube map, the sun, the
* moon and the stars
*/
#include "include/frame.glsl"

in vec2 uv;

layout(binding = 5) uniform samplerCube environmentMap;

layout(location = 0) out vec4 fragColor;

/**
* Stars in cells on the faces of a cube around the camera, they turn with the hours (with the sun)
*/
vec3 stars(vec3 direction)
{
	//Around the axis of the path of the sun
	vec3 axis = normalize(vec3(0.0, 0.848, -0.530));
	vec3 noon = cross(axis, vec3(1.0, 0.0, 0.0));
	vec2 sun = normalize(vec2(frame.sunPosition.x, dot(frame.sunPosition.xyz, noon)));
	vec2 across = vec2(direction.x, dot(direction, noon));
	vec3 d = vec3(dot(across, sun), dot(across, vec2(-sun.y, sun.x)), dot(direction, axis));
	vec3 size = abs(d);
	float most = max(size.x, max(size.y, size.z));
	vec2 face = size.x == most ? d.yz / d.x : size.y == most ? d.xz / d.y : d.xy / d.z;
	float side = size.x == most ? 0.0 : size.y == most ? 17.0 : 43.0;
	side += dot(vec3(greaterThan(d, vec3(0.0))), vec3(5.0, 7.0, 11.0));
	const float CELLS = 46.0;
	vec2 position = (face * 0.5 + 0.5) * CELLS;
	vec2 cell = floor(position);
	vec3 random = fract(sin(vec3(dot(cell, vec2(127.1, 311.7)), dot(cell, vec2(269.5, 183.3)), dot(cell, vec2(419.2, 371.9))) + side) * 43758.5453);
	vec2 center = cell + 0.2 + 0.6 * random.xy;
	//Few bright ones, many faint ones
	float magnitude = pow(random.z, 7.0);
	float pixel = CELLS * 0.5 * frame.viewport.w * 2.0 / frame.projection[1][1]; //size of a pixel in cells (about)
	float radius = max(0.045 * (0.5 + 0.5 * magnitude), 0.7 * pixel);
	float spot = 1.0 - smoothstep(0.35 * radius, radius, length(position - center));
	float twinkle = 0.75 + 0.25 * sin(frameTime() * (2.0 + 3.0 * random.x) + 40.0 * random.y);
	vec3 color = mix(vec3(1.0, 0.82, 0.66), vec3(0.70, 0.82, 1.0), random.x);
	return color * (0.05 + 1.1 * magnitude) * spot * twinkle;
}

/**
* The full moon with a few dark plains
* @param a How much of the sky behind it is covered
*/
vec4 moon(vec3 direction)
{
	const float RADIUS = 0.028; //about three times as large as the real one
	vec3 L = frame.moonPosition.xyz;
	if (dot(direction, L) < 0.0)
	{
		return vec4(0.0);
	}
	vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), L));
	vec3 up = cross(L, right);
	vec2 p = vec2(dot(direction, right), dot(direction, up)) / RADIUS;
	float distance = length(p);
	float disk = 1.0 - smoothstep(0.96, 1.0, distance);
	if (disk <= 0.0)
	{
		return vec4(0.0);
	}
	float plains = smoothstep(0.42, 0.1, length(p - vec2(-0.35, 0.35))) + 0.8 * smoothstep(0.36, 0.1, length(p - vec2(0.25, 0.45)))
		+ 0.7 * smoothstep(0.5, 0.15, length(p - vec2(-0.45, -0.15))) + 0.5 * smoothstep(0.25, 0.05, length(p - vec2(0.45, 0.0)));
	vec3 color = vec3(0.92, 0.95, 1.0) * mix(1.0, 0.68, min(plains, 1.0)) * mix(0.75, 1.0, sqrt(max(1.0 - distance * distance, 0.0)));
	return vec4(color, disk);
}

void main()
{
	vec4 clip = vec4(uv * 2.0 - 1.0, 1.0, 1.0);
	vec4 world = frame.inverseViewProjection * clip;
	vec3 direction = normalize(world.xyz / world.w - cameraPosition());
	vec4 sky = textureLod(environmentMap, direction, 0.0);
	vec3 color = sky.rgb;
	float aboveSea = smoothstep(-0.01, 0.03, direction.y);
	vec4 moonDisk = moon(direction);
	if (frame.skyZenith.w > 0.0)
	{
		color += stars(direction) * (frame.skyZenith.w * sky.a * sky.a * aboveSea * (1.0 - moonDisk.a));
	}
	color += moonDisk.rgb * (moonDisk.a * 1.3 * frame.moonPosition.w * sky.a * smoothstep(-0.01, 0.01, direction.y));
	//The disk of the sun (0.55 degrees), darker at its edge
	float cosine = dot(direction, frame.sunPosition.xyz);
	float disk = smoothstep(0.99995, 0.99997, cosine);
	float limb = mix(0.6, 1.0, smoothstep(0.99995, 0.99999, cosine));
	color += frame.sunGlow.rgb * 60.0 * disk * limb * smoothstep(-0.01, 0.01, direction.y);
	fragColor = vec4(color, 1.0);
}
