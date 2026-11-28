#version 430 core
/*
* The water surface: square grids around the camera with cells that get larger from level to level (BIBO/World/WaterMesh.hpp),
* moved by the swell of the sea, and a flat rim from the last level to the horizon. No attributes: the vertices are computed from their number.
*/
#include "include/frame.glsl"
#include "include/waves.glsl"

layout(binding = 6) uniform sampler2D worldMap; //a: how much of the swell reaches the place

uniform int gridCells; //cells per side of a level
uniform vec2 levelCenter; //of the grid of the level (x, z)
uniform float cellSize;
uniform bool rim; //the flat sea around the last level: pairs of a vertex on its border and one far out
uniform float extent; //the rim reaches this far from the center of the level
uniform vec2 geometryDetail; //a wave moves the vertices up to x times its length away, not at all from y times its length on

out vec3 worldPosition;
out vec2 restPosition; //where the point of the surface is in calm water
out float swellAmount;

void main()
{
	float halfCells = float(gridCells / 2);
	vec2 cell;
	bool farOut = false;
	if (rim)
	{
		//Around the border of the level, over every second vertex (the others were moved onto these, see below)
		int perSide = gridCells / 2;
		int corner = (gl_VertexID >> 1) % (4 * perSide);
		float along = float(2 * (corner % perSide));
		float across = float(gridCells);
		int side = corner / perSide;
		cell = side == 0 ? vec2(along, 0.0) : side == 1 ? vec2(across, along) : side == 2 ? vec2(across - along, across) : vec2(0.0, across - along);
		farOut = (gl_VertexID & 1) == 1;
	}
	else
	{
		int perRow = gridCells + 1;
		cell = vec2(float(gl_VertexID % perRow), float(gl_VertexID / perRow));
		//Towards its border the level turns into the grid of the next level, whose cells are twice as large:
		//every second vertex moves onto its neighbor, so the levels fit together without gaps
		float border = max(abs(cell.x - halfCells), abs(cell.y - halfCells)) / halfCells;
		cell -= mod(cell, 2.0) * clamp((border - 0.8) / 0.15, 0.0, 1.0);
	}
	vec2 rest = levelCenter + (cell - halfCells) * cellSize;
	if (farOut)
	{
		rest = levelCenter + (rest - levelCenter) * (extent / (halfCells * cellSize));
	}

	vec2 mapPosition = (rest - frame.worldMap.xy) / frame.worldMap.z;
	swellAmount = textureLod(worldMap, clamp(mapPosition, 0.0, 1.0), 0.0).a;
	restPosition = rest;
	float distance = length(rest - cameraPosition().xz);
	worldPosition = vec3(rest.x, frame.worldMap.w, rest.y) + waveOffset(rest, frameTime(), swellAmount, distance, geometryDetail.x, geometryDetail.y);
	gl_Position = frame.viewProjection * vec4(worldPosition, 1.0);
}
