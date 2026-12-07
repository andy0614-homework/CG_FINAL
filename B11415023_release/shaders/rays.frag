// god rays: march from each pixel toward the sun on screen and gather
// how much open sky near the sun is visible along the way
// (screen-space radial blur, Mitchell, GPU Gems 3 ch.13)
in vec2 vNDC;
uniform sampler2D uDepth;
uniform vec2  uSunUV;
uniform float uSunVis;
uniform float uAspect;
out vec4 FragColor;

void main()
{
	if (uSunVis <= 0.0) { FragColor = vec4(0.0); return; }
	const int STEPS = 48;
	vec2 uv = vNDC * 0.5 + 0.5;
	vec2 delta = (uSunUV - uv) / float(STEPS) * 0.95;
	float jitter = hash12(gl_FragCoord.xy + uTime);
	vec2 p = uv + delta * jitter;
	float sum = 0.0, decay = 1.0;
	for (int i = 0; i < STEPS; ++i) {
		p += delta;
		if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) break;
		float sky = texture(uDepth, p).r >= 0.99999 ? 1.0 : 0.0;
		vec2 d = (p - uSunUV) * vec2(uAspect, 1.0);
		float glow = exp(-dot(d, d) * 18.0);
		sum += sky * glow * decay;
		decay *= 0.965;
	}
	FragColor = vec4(vec3(sum / float(STEPS)) * uSunVis, 1.0);
}
