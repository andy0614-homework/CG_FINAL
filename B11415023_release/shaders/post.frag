in vec2 vNDC;
uniform sampler2D uHDR;
uniform sampler2D uBloom;
uniform sampler2D uRays;
uniform float uExposure;
uniform float uBloomStrength;
uniform float uRayStrength;
uniform int   uFXAA;        // 1: smooth the jagged edges (FXAA)
out vec4 FragColor;

// ACES filmic curve (Narkowicz 2015)
vec3 aces(vec3 x)
{
	return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

// the final color of one pixel of the HDR image: bloom, god rays, tone
// mapping, the shader-pack grading (warm highlights, cool shadows, a little
// more saturation) and gamma
vec3 mapped(vec2 uv)
{
	vec3 c = texture(uHDR, uv).rgb;
	c += texture(uBloom, uv).rgb * uBloomStrength;
	c += texture(uRays, uv).rgb * uSunColor * vec3(1.0, 0.85, 0.6) * uRayStrength;
	c = aces(c * uExposure);
	float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
	c = mix(c * vec3(0.93, 0.98, 1.07), c, smoothstep(0.0, 0.35, l));
	c = mix(c, c * vec3(1.05, 1.0, 0.92), smoothstep(0.45, 1.0, l));
	c = mix(vec3(l), c, 1.12);
	return pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2));
}

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

// FXAA (Lottes 2009, the small "console" version): find the edge direction
// from the luminance of the 4 diagonal neighbours and blur along it
vec3 fxaa(vec2 uv)
{
	vec2 px = 1.0 / vec2(textureSize(uHDR, 0));
	vec3 rgbM = mapped(uv);
	float lM = luma(rgbM);
	float lNW = luma(mapped(uv + vec2(-1.0, -1.0) * px));
	float lNE = luma(mapped(uv + vec2( 1.0, -1.0) * px));
	float lSW = luma(mapped(uv + vec2(-1.0,  1.0) * px));
	float lSE = luma(mapped(uv + vec2( 1.0,  1.0) * px));
	float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
	float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
	if (lMax - lMin < max(0.0312, lMax * 0.125))
		return rgbM;			// no edge here
	vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), (lNW + lSW) - (lNE + lSE));
	float reduce = max((lNW + lNE + lSW + lSE) * 0.25 * 0.125, 1.0 / 128.0);
	float rcp = 1.0 / (min(abs(dir.x), abs(dir.y)) + reduce);
	dir = clamp(dir * rcp, -8.0, 8.0) * px;
	vec3 rgbA = 0.5 * (mapped(uv + dir * (1.0 / 3.0 - 0.5)) + mapped(uv + dir * (2.0 / 3.0 - 0.5)));
	vec3 rgbB = rgbA * 0.5 + 0.25 * (mapped(uv - dir * 0.5) + mapped(uv + dir * 0.5));
	float lB = luma(rgbB);
	return (lB < lMin || lB > lMax) ? rgbA : rgbB;
}

void main()
{
	vec2 uv = vNDC * 0.5 + 0.5;
	vec3 c = uFXAA == 1 ? fxaa(uv) : mapped(uv);
	float vig = 1.0 - 0.2 * dot(vNDC * 0.7, vNDC * 0.7);
	FragColor = vec4(c * vig, 1.0);
}
