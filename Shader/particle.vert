#version 430 core
//The particles of the effects (BIBO/Scene/EffectsRenderer.cpp): every instance is a square that faces the camera or lies on the ground
#include "include/frame.glsl"

layout(location = 0) in vec4 positionSize;
layout(location = 1) in vec4 colorOpacity;
layout(location = 2) in vec4 shapeRotationGlow;

out vec2 corner;
out vec3 worldPosition;
flat out vec4 color;
flat out int shape;
flat out float glow;

//Shapes (Effects.hpp)
const int GROUND_RING = 3, PAPER = 4, LEAF = 6;

void main()
{
	corner = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1)) * 2.0 - 1.0;
	shape = int(shapeRotationGlow.x + 0.5);
	glow = shapeRotationGlow.z;
	color = colorOpacity;
	vec3 right = vec3(frame.view[0][0], frame.view[1][0], frame.view[2][0]);
	vec3 up = vec3(frame.view[0][1], frame.view[1][1], frame.view[2][1]);
	if (shape == GROUND_RING)
	{
		right = vec3(1.0, 0.0, 0.0);
		up = vec3(0.0, 0.0, 1.0);
	}
	float angle = shapeRotationGlow.y;
	vec2 turned = mat2(cos(angle), sin(angle), -sin(angle), cos(angle)) * corner;
	if (shape == PAPER || shape == LEAF)
	{
		//It tumbles: seen from the edge and from the flat side in turns
		turned = corner * vec2(1.0, 0.6 * cos(angle * 1.7));
		turned = mat2(cos(angle), sin(angle), -sin(angle), cos(angle)) * turned;
	}
	//At least about a pixel large
	float distance = length(positionSize.xyz - cameraPosition());
	float pixel = 2.0 * distance / (frame.projection[1][1] * frame.viewport.y);
	float size = max(positionSize.w, pixel);
	color.a *= positionSize.w / size;
	worldPosition = positionSize.xyz + (right * turned.x + up * turned.y) * size;
	gl_Position = frame.viewProjection * vec4(worldPosition, 1.0);
}
