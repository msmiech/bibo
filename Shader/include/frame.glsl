#ifndef FRAME_GLSL
#define FRAME_GLSL
//Data of the frame, the same for all shaders of the scene (BIBO/Render/FrameUniforms.hpp, uniform buffer binding 0)
layout(std140, binding = 0) uniform Frame
{
	mat4 view;
	mat4 projection;
	mat4 viewProjection;
	mat4 inverseViewProjection;
	mat4 lightSpace[4]; //shadow cascades: world to light space
	vec4 cascadeSplits; //view depth where every cascade ends
	vec4 cascadeTexelSizes; //size of a texel of every cascade in world units
	vec4 cameraPositionTime; //xyz: camera, w: time in seconds
	vec4 sunDirectionShadows; //xyz: towards the sun, w: 1 if shadows are enabled
	vec4 sunColorNormalMapping; //rgb: radiance of the sun, w: 1 if normal mapping is enabled
	vec4 skyAmbientSnow; //rgb: average light from the sky, w: how much snow lies on things (0 to 1)
	vec4 groundAmbient; //rgb: sunlight scattered back by the surroundings, w: aurora intensity
	vec4 fogDensity; //x: density, y: height falloff, z: height where the density is x, w: maximum opacity
	vec4 wind; //xy: direction, z: strength, w: number of foliage interactors
	vec4 viewport; //width, height, 1 / width, 1 / height
	vec4 worldMap; //xy: world position of the corner of the world map, z: its size, w: sea level
	vec4 shadowSettings; //x: number of cascades, y: strength of the sun inscattering in the fog
	vec4 groundFog; //mist low over the ground, x: extinction per unit (0: none), y: height of the layer, z: distance it is drawn to
	vec4 groundFogField; //field of the stirred up ground fog (texture unit 8), xy: world position (xz) of its corner, z: its size, w: 1 / size
	vec4 sunPosition; //xyz: towards the sun, also below the horizon
	vec4 moonPosition; //xyz: towards the moon, w: its brightness
	vec4 skyZenith; //rgb: the sky above, w: brightness of the stars
	vec4 skyHorizon; //rgb: the sky at the horizon
	vec4 skyWarmHorizon; //rgb: the haze at the horizon below the sun
	vec4 skyPinkHorizon; //rgb: the haze at the horizon across from the sun
	vec4 sunGlow; //rgb: the light that the air scatters around the sun
	vec4 cloudLight; //rgb: the light on the clouds (1: a sunny day)
	vec4 foliageInteractors[16]; //animals that push the plants aside (or where they just were), xyz: center of the body, w: its radius
	vec4 foliagePushes[16]; //x: how far the plants are pushed aside (1: fully, negative: they spring back past upright), yz: motion (xz)
} frame;

vec3 cameraPosition()
{
	return frame.cameraPositionTime.xyz;
}

float frameTime()
{
	return frame.cameraPositionTime.w;
}

/**
* Towards the light that casts the shadows: the sun, the moon at night
*/
vec3 sunDirection()
{
	return frame.sunDirectionShadows.xyz;
}

/**
* Distance along the view axis of a value of the depth buffer (inverse of the perspective projection)
*/
float viewDepth(float depth)
{
	return frame.projection[3][2] / (depth * 2.0 - 1.0 + frame.projection[2][2]);
}

#endif
