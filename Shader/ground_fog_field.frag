#version 430 core
/*
* One step of the stirred up ground fog around the bear (BIBO/World/GroundFogRenderer.cpp). A texel is the fog above a
* spot of the ground: xy its velocity (xz, units per second), z how much of it is pushed away (0: all of it is there,
* 1: none), w how much it is churned (wisps). The fog is carried along by its velocity (the state is fetched from where
* it came from), spreads to the neighbors, slows down and flows back in. The bodies push it out of their way and drag
* it along behind them, so a running bear leaves a wake.
*/
#include "include/frame.glsl"

in vec2 uv;

layout(binding = 0) uniform sampler2D previousField;
layout(binding = 10) uniform sampler2D groundFogTop; //height of the top of the ground fog (the view of the world map)
uniform vec4 field; //xy: world position (xz) of the corner, z: size, w: 1 / size
uniform vec2 previousOrigin; //corner of the previous field (it follows the bear)
uniform float timeDelta;
uniform int bodyCount;
uniform vec4 bodies[8]; //xyz: center, w: radius
uniform vec4 bodyMotions[8]; //xy: velocity (xz)

layout(location = 0) out vec4 state;

const float DAMPING = 1.4; //of the velocity, per second
const float REFILL_TIME = 2.6; //seconds until most of a clearing has filled again
const float CALMING = 0.6; //of the churning, per second
const float SPREAD = 2.0; //how fast the fog mixes with its neighbors, per second
const float MAX_SPEED = 9.0;

vec4 previousAt(vec2 position)
{
	//The border of the texture is 0 (calm fog)
	return texture(previousField, (position - previousOrigin) * field.w);
}

float fogTop(vec2 position)
{
	vec2 mapPosition = (position - frame.worldMap.xy) / frame.worldMap.z;
	return textureLod(groundFogTop, clamp(mapPosition, 0.0, 1.0), 0.0).r;
}

void main()
{
	vec2 position = field.xy + uv * field.z;
	float texel = field.z / float(textureSize(previousField, 0).x);

	//Carried along: the fog here came from where its velocity points back to
	vec2 velocity = previousAt(position).xy;
	vec2 from = position - velocity * timeDelta;
	vec4 s = previousAt(from);
	vec4 around = previousAt(from + vec2(texel, 0.0)) + previousAt(from - vec2(texel, 0.0))
		+ previousAt(from + vec2(0.0, texel)) + previousAt(from - vec2(0.0, texel));
	s = mix(s, around * 0.25, min(SPREAD * timeDelta, 1.0));
	s.xy *= exp(-DAMPING * timeDelta);
	s.z *= exp(-timeDelta / REFILL_TIME);
	s.w *= exp(-CALMING * timeDelta);

	float layer = frame.groundFog.y;
	float blend = min(timeDelta * 10.0, 1.0);
	for (int i = 0; i < bodyCount; ++i)
	{
		vec4 body = bodies[i];
		vec2 bodyVelocity = bodyMotions[i].xy;
		float speed = length(bodyVelocity);
		vec2 offset = position - body.xz;
		float distance = length(offset);
		//Only a body that is down in the fog stirs it (not one high in a jump)
		float aboveFog = body.y - body.w * 0.5 - fogTop(body.xz);
		float inFog = 1.0 - smoothstep(0.0, layer * 0.6, aboveFog);
		if (inFog <= 0.0)
		{
			continue;
		}
		//Pushed away where the body is
		float inside = (1.0 - smoothstep(body.w * 0.45, body.w * 0.95, distance)) * inFog;
		s.z = max(s.z, inside);
		//Around it the fog is dragged along and pushed out to the sides, more the faster it runs
		float reach = 1.0 - smoothstep(body.w * 0.5, body.w * (1.6 + 0.12 * speed), distance);
		vec2 outward = distance > 1e-3 ? offset / distance : vec2(0.0);
		vec2 push = bodyVelocity * 0.75 + outward * (0.35 + 0.45 * speed);
		s.xy = mix(s.xy, push, reach * inFog * blend);
		s.w = max(s.w, reach * inFog * clamp(0.25 + speed / 6.0, 0.0, 1.0));
	}
	float speed = length(s.xy);
	if (speed > MAX_SPEED)
	{
		s.xy *= MAX_SPEED / speed;
	}
	state = vec4(s.xy, clamp(s.zw, 0.0, 1.0));
}
