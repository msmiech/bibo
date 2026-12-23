#ifndef GRADING_GLSL
#define GRADING_GLSL
//The look of the final image: a golden sun against cool, bluish shadows (colors are linear and already exposed)

const vec3 LUMINANCE = vec3(0.2126, 0.7152, 0.0722);
const float MIDDLE_GRAY = 0.18;

//Tints of the dark and the bright parts, and of dark places (the caves), where the eyes see less color and more blue
const vec3 SHADOW_TINT = vec3(0.95, 1.0, 1.07);
const vec3 HIGHLIGHT_TINT = vec3(1.07, 1.0, 0.88);
const vec3 DIM_TINT = vec3(0.92, 1.0, 1.08);
const float CONTRAST = 1.10;
const float SATURATION = 1.10;
//Haze in the darkest parts: they are a deep blue, never a black hole
const vec3 LIFT = vec3(0.0035, 0.0050, 0.0095);

/**
* A tint that changes the color but not the brightness
*/
vec3 neutral(vec3 tint)
{
	return tint / dot(tint, LUMINANCE);
}

/**
* @param dim 0 in daylight to 1 in the dark (the caves)
*/
vec3 grade(vec3 color, float dim)
{
	float luminance = dot(color, LUMINANCE);
	//Split toning
	float bright = smoothstep(0.03, 0.35, luminance);
	color *= mix(neutral(SHADOW_TINT), neutral(HIGHLIGHT_TINT), bright);
	color *= mix(vec3(1.0), neutral(DIM_TINT), dim);
	//Contrast around middle gray, of the brightness only (the hues stay)
	luminance = dot(color, LUMINANCE);
	color *= pow(max(luminance, 1e-5) / MIDDLE_GRAY, CONTRAST - 1.0);
	luminance = dot(color, LUMINANCE);
	//Pale colors get more saturation than the ones that are already vivid
	float most = max(color.r, max(color.g, color.b)), least = min(color.r, min(color.g, color.b));
	float vivid = (most - least) / max(most, 1e-5);
	color = mix(vec3(luminance), color, mix(SATURATION, 1.0, vivid));
	return max(color, 0.0) + LIFT;
}

//Fit of the ACES filmic tone mapping curve (Krzysztof Narkowicz)
vec3 aces(vec3 x)
{
	const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
	return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

#endif
