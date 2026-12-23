#version 330 core
//Based on http://learnopengl.com/#!Advanced-Lighting/Shadows/Shadow-Mapping
//The signs along the track: they glow (brighter than white, the bloom makes it visible)
layout (location = 0) out vec4 color;

void main()
{
	color = vec4(3.0, 3.0, 3.0, 1.0);
}
