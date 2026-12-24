#version 430 core
/*
* The mist low over the ground (BIBO/World/GroundFog.hpp), at half the resolution of the frame: the view ray is followed
* through the fog up to the depth of the scene (the samples get further apart with the distance, jittered from pixel
* to pixel), the fog of every sample is lit by the sky and the sun (with the shadows of the trees) and dims what is
* behind it. rgb: light scattered towards the camera, a: how much of the scene behind is still seen.
* The fog fills the hollows up to the height of its top (groundFogTop), denser deeper in it, rolls with the
* wind and is thinned out where the field of the bodies (Shader/ground_fog_field.frag) pushed it away, churned where
* they stirred it.
*/
#include "include/lighting.glsl"
#include "include/noise.glsl"

in vec2 uv;

layout(binding = 8) uniform sampler2D groundFogField; //xy: velocity, z: pushed away, w: churned
layout(binding = 9) uniform sampler2D sceneDepth;
layout(binding = 10) uniform sampler2D groundFogTop; //height of the top of the ground fog (the view of the world map)
uniform int steps;

layout(location = 0) out vec4 fog;

const vec3 FOG_ALBEDO = vec3(0.86, 0.92, 0.93);

/**
* Extinction of the fog at a point (per unit)
* @param distance From the camera (the fog fades out before frame.groundFog.z)
*/
float density(vec3 p, float distance)
{
	vec2 mapPosition = (p.xz - frame.worldMap.xy) / frame.worldMap.z;
	float top = textureLod(groundFogTop, clamp(mapPosition, 0.0, 1.0), 0.0).r;
	//Over the water, never in it
	if (p.y > top || p.y < frame.worldMap.w)
	{
		return 0.0;
	}
	float time = frameTime();
	vec2 drift = frame.wind.xy * time * 0.35;
	//The top of the layer rolls (only down: where the top is at the ground, there is no fog), its upper part is thin
	float rolls = valueNoise((p.xz - drift) * 0.09);
	float layer = frame.groundFog.y;
	float below = top - layer * 0.6 * rolls - p.y;
	if (below <= 0.0)
	{
		return 0.0;
	}
	float profile = smoothstep(0.0, layer, below);
	//Banks and thin places
	float banks = smoothstep(0.2, 0.75, valueNoise((p.xz - drift * 0.6) * 0.03 + vec2(3.1, 7.7)));
	//Wisps that drift faster than the banks, and where the bodies churned it, quick small swirls
	vec2 fieldPosition = (p.xz - frame.groundFogField.xy) * frame.groundFogField.w;
	vec4 stirred = textureLod(groundFogField, fieldPosition, 0.0);
	vec2 edges = min(fieldPosition, 1.0 - fieldPosition);
	stirred.zw *= smoothstep(0.0, 0.12, min(edges.x, edges.y));
	vec3 q = vec3(p.x - drift.x * 1.8, p.y * 1.4 - time * 0.06, p.z - drift.y * 1.8);
	float wisps = 0.65 * valueNoise(q * 0.35) + 0.35 * valueNoise(q * 0.9 + 5.3);
	if (stirred.w > 0.01)
	{
		//Small quick swirls where it was churned, the edges of the wake are ragged
		vec3 r = vec3(p.x * 1.2 - stirred.x * 0.4, p.y * 1.6 + time * 0.8, p.z * 1.2 - stirred.y * 0.4);
		float swirl = valueNoise(r);
		wisps = mix(wisps, swirl * 1.2, stirred.w * 0.8);
		stirred.z *= mix(1.0, 0.5 + 0.7 * swirl, stirred.w);
	}
	float fade = 1.0 - smoothstep(frame.groundFog.z * 0.6, frame.groundFog.z, distance);
	return frame.groundFog.x * profile * mix(0.3, 1.0, banks) * mix(0.2, 1.45, wisps) * (1.0 - clamp(stirred.z, 0.0, 1.0)) * fade;
}

/**
* Henyey-Greenstein phase function, 1 for scattering into all directions alike
*/
float phase(float cosine, float g)
{
	return (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * cosine, 1.5);
}

void main()
{
	//The depth of the top left full resolution pixel of this one (the composite pass uses the same)
	ivec2 pixel = ivec2(gl_FragCoord.xy);
	ivec2 fullSize = textureSize(sceneDepth, 0);
	ivec2 fullPixel = min(pixel * 2, fullSize - 1);
	float depth = texelFetch(sceneDepth, fullPixel, 0).r;
	vec2 ndc = (vec2(fullPixel) + 0.5) / vec2(fullSize) * 2.0 - 1.0;
	vec4 world = frame.inverseViewProjection * vec4(ndc, depth * 2.0 - 1.0, 1.0);
	vec3 origin = cameraPosition();
	vec3 ray = world.xyz / world.w - origin;
	float sceneDistance = length(ray);
	vec3 direction = ray / max(sceneDistance, 1e-4);
	float end = min(sceneDistance, frame.groundFog.z);

	//Light of the fog: the sky from above and the horizon, the sun (stronger towards it)
	vec3 ambient = mix(skyLight(vec3(0.0, 1.0, 0.0), 0.95), skyLight(normalize(vec3(direction.x, 0.05, direction.z)), 0.7), 0.5);
	//The droplets mix the light of all directions: paler than the blue sky above, with the sunlight from the ground
	ambient = mix(ambient, vec3(dot(ambient, vec3(0.2126, 0.7152, 0.0722))), 0.45) * 0.85 + frame.groundAmbient.rgb * 0.3;
	float towardsSun = dot(direction, sunDirection());
	vec3 sun = frame.sunColorNormalMapping.rgb * 0.24 * mix(1.0, phase(towardsSun, 0.55), 0.6);

	//A different start along the ray for each pixel of a 4 x 4 block (ordered dither), the blur evens them out
	const float BAYER[16] = float[16](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
	float jitter = (BAYER[(pixel.x & 3) + (pixel.y & 3) * 4] + 0.5) / 16.0;
	vec3 light = vec3(0.0);
	float transmittance = 1.0;
	float stepCount = float(steps);
	for (int i = 0; i < steps; ++i)
	{
		//Closer together near the camera
		float near = float(i) / stepCount, far = float(i + 1) / stepCount;
		float t0 = end * near * near, t1 = end * far * far;
		float t = mix(t0, t1, jitter);
		vec3 p = origin + direction * t;
		float sigma = density(p, t);
		if (sigma <= 0.0)
		{
			continue;
		}
		float shadow = sunShadowCoarse(p);
		vec3 scattered = FOG_ALBEDO * (ambient + sun * shadow);
		float through = exp(-sigma * (t1 - t0));
		light += transmittance * (1.0 - through) * scattered;
		transmittance *= through;
		if (transmittance < 0.01)
		{
			break;
		}
	}
	fog = vec4(light, transmittance);
}
