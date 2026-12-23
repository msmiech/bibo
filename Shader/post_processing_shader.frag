#version 430 core
/*
* Final image: the HDR image with its bloom and the shafts of sunlight, exposed (auto exposure), graded (grading.glsl), tone
* mapped (ACES filmic curve) and gamma corrected, with a slight vignette and dithering (no banding in the gradients of the
* sky). Without HDR only the gamma correction (bright parts are clipped).
*/
#include "include/grading.glsl"

in vec2 uv;

layout(binding = 0) uniform sampler2D sceneTex;
layout(binding = 1) uniform sampler2D bloomTex;
layout(binding = 2) uniform sampler2D exposureTexture;
layout(binding = 3) uniform sampler2D shaftsTex;
uniform bool hdrEnabled;
uniform bool bloomEnabled;
uniform float bloomStrength;
uniform float shaftsStrength; //0: there are none
uniform vec2 dimExposure; //exposures between which a place is dark for the eyes

out vec4 fragColor;

void main()
{
	const float GAMMA = 2.2;
	vec3 color = texture(sceneTex, uv).rgb;
	if (hdrEnabled)
	{
		float exposure = texelFetch(exposureTexture, ivec2(0), 0).r;
		if (shaftsStrength > 0.0)
		{
			color += texture(shaftsTex, uv).rgb * shaftsStrength;
		}
		color *= exposure;
		if (bloomEnabled)
		{
			//The bloom is already exposed (bright pass)
			color += texture(bloomTex, uv).rgb * bloomStrength;
		}
		//Vignette: less light in the corners, like in a lens
		vec2 centered = uv - 0.5;
		color *= 1.0 - 0.5 * smoothstep(0.15, 0.9, dot(centered, centered) * 1.6);
		color = aces(grade(color, smoothstep(dimExposure.x, dimExposure.y, exposure)));
	}
	color = pow(clamp(color, 0.0, 1.0), vec3(1.0 / GAMMA));
	//Dithering against banding (less than one step of 8 bit)
	float noise = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
	color += (noise - 0.5) / 255.0;
	fragColor = vec4(color, 1.0);
}
