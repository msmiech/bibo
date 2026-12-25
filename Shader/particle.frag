#version 430 core
//The shapes of the particles (Effects.hpp), the color is multiplied with the opacity
#include "include/lighting.glsl"

in vec2 corner;
in vec3 worldPosition;
flat in vec4 color;
flat in int shape;
flat in float glow;

layout(location = 0) out vec4 fragColor;

const int SOFT = 0, SPARK = 1, RING = 2, GROUND_RING = 3, PAPER = 4, DROP = 5, LEAF = 6, STAR = 7;

void main()
{
	float radius = length(corner);
	float alpha = 0.0;
	float brightness = 1.0;
	if (shape == SOFT)
	{
		alpha = 1.0 - smoothstep(0.0, 1.0, radius);
		alpha *= alpha;
	}
	else if (shape == SPARK)
	{
		//Four thin points and a soft glow around the middle
		vec2 p = abs(corner);
		float points = max(0.0, 1.0 - (sqrt(p.x) + sqrt(p.y)));
		alpha = clamp(points * 3.0 + 0.45 * exp(-radius * radius * 9.0), 0.0, 1.0) * (1.0 - smoothstep(0.8, 1.0, radius));
		brightness = 1.0 + 2.0 * exp(-radius * radius * 24.0);
	}
	else if (shape == RING || shape == GROUND_RING)
	{
		alpha = smoothstep(0.8, 0.96, radius) * (1.0 - smoothstep(0.96, 1.0, radius));
	}
	else if (shape == PAPER)
	{
		alpha = 1.0;
	}
	else if (shape == DROP)
	{
		alpha = 1.0 - smoothstep(0.6, 1.0, radius);
		brightness = 0.8 + 0.5 * smoothstep(-0.2, 0.7, corner.y);
	}
	else if (shape == LEAF)
	{
		alpha = 1.0 - smoothstep(0.92, 1.0, abs(corner.y) / max(1.0 - corner.x * corner.x, 0.001));
		brightness = 1.0 - 0.35 * (1.0 - smoothstep(0.03, 0.09, abs(corner.y))); //its rib
	}
	else if (shape == STAR)
	{
		//A star with five points: the distance to its closest edge
		float sector = 6.2831853 / 5.0;
		float angle = abs(mod(atan(corner.x, corner.y) + 0.5 * sector, sector) - 0.5 * sector);
		vec2 p = radius * vec2(sin(angle), cos(angle));
		vec2 tip = vec2(0.0, 1.0), notch = 0.45 * vec2(sin(0.5 * sector), cos(0.5 * sector));
		vec2 edge = notch - tip;
		float inside = (p.x - tip.x) * edge.y - (p.y - tip.y) * edge.x;
		alpha = smoothstep(0.0, 0.05, inside);
	}
	alpha *= color.a;
	if (alpha < 0.004)
	{
		discard;
	}
	vec3 light = skyLight(vec3(0.0, 1.0, 0.0), 0.9) * 0.9 + frame.sunColorNormalMapping.rgb * 0.25;
	vec3 lit = applyFog(color.rgb * light * brightness, worldPosition);
	vec3 shining = color.rgb * (2.6 * brightness);
	//What glows covers less of what is behind it
	fragColor = vec4(mix(lit, shining, glow) * alpha, alpha * mix(1.0, 0.35, glow));
}
