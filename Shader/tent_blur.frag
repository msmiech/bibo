#version 430 core
/*
* 3 x 3 tent filter: enlarges a level of the bloom smoothly (blended over the level above it, opacity says how much of the
* wide glow is taken) and evens out the dither of the sun shafts
*/
in vec2 uv;

layout(binding = 0) uniform sampler2D image;
uniform float opacity;

out vec4 fragColor;

void main()
{
	vec2 texel = 1.0 / vec2(textureSize(image, 0));
	vec3 sum = vec3(0.0);
	for (int y = -1; y <= 1; ++y)
	{
		for (int x = -1; x <= 1; ++x)
		{
			float weight = float((2 - abs(x)) * (2 - abs(y))) / 16.0;
			sum += texture(image, uv + vec2(x, y) * texel).rgb * weight;
		}
	}
	fragColor = vec4(sum, opacity);
}
