in vec3 vWorld;
in vec2 vRest;
in float vEdge;
uniform int uPond;

uniform vec3 uCamPos;
uniform mat4 uInvViewProj;
uniform vec2 uScreen;
uniform int  uPlanar;          // 1 = multi-pass scene reflection, 0 = sky map only
uniform sampler2D uReflTex;
uniform sampler2D uRefrColor;
uniform sampler2D uRefrDepth;
uniform sampler2D uAlb;        // sand texture for the sky-mapping floor
uniform float uFogDensity;

out vec4 FragColor;

vec3 worldFromDepth(vec2 uv, float d)
{
	vec4 p = uInvViewProj * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
	return p.xyz / p.w;
}

void main()
{
	float dist = length(uCamPos - vWorld);
	float detail = 1.0 - smoothstep(25.0, 140.0, dist);
	vec3 N = waterNormal(vRest, detail);
	vec3 V = normalize(uCamPos - vWorld);
	float NdotV = max(dot(N, V), 0.02);
	vec2 suv = gl_FragCoord.xy / uScreen;

	// ---- refraction
	// the true depth of the scene behind the surface (for the shore foam)
	vec3 bp0 = worldFromDepth(suv, texture(uRefrDepth, suv).r);
	float thick0 = length(bp0 - vWorld);
	vec3 scatter = vec3(0.012, 0.11, 0.12) * (0.5 + uSunDir.y);
	vec3 refr;
	float thick;
	if (uPond == 1) {
		// a small pond: the ground under it seen through ~1 m of water
		vec2 ruv = clamp(suv + N.xz * 0.02, 0.001, 0.999);
		float depth = mix(1.1, 0.05, smoothstep(0.55, 1.0, vEdge));
		thick = depth / max(NdotV, 0.25);
		vec3 T = exp(-vec3(0.40, 0.075, 0.06) * thick * 2.0);
		refr = texture(uRefrColor, ruv).rgb * T * 0.85 + scatter * (1.0 - T);
	} else if (uPlanar == 1) {
		// multi-pass: the rendered scene behind the surface, bent by the
		// waves and absorbed by the water on the way
		vec2 ruv = clamp(suv + N.xz * 0.05, 0.001, 0.999);
		vec3 bp = worldFromDepth(ruv, texture(uRefrDepth, ruv).r);
		if (bp.y > vWorld.y + 0.02) {          // offset sample hit something above the water
			ruv = suv;
			bp = bp0;
		}
		thick = length(bp - vWorld);
		vec3 T = exp(-vec3(0.40, 0.075, 0.06) * thick);
		refr = texture(uRefrColor, ruv).rgb * T + scatter * (1.0 - T);
	} else {
		// sky mapping: no second pass. The refracted ray meets an imagined
		// sandy floor (a texture map for the "box", GPU Gems ch.1)
		vec3 rd = refract(-V, N, 1.0 / 1.33);
		float depth = 3.0;
		float t = depth / max(-rd.y, 0.05);
		vec3 hit = vWorld + rd * t;
		vec3 sand = texture(uAlb, hit.xz * 0.33).rgb;
		vec3 light = uSunColor * max(uSunDir.y, 0.0) * exp(-vec3(0.40, 0.075, 0.06) * depth) / PI + skyIrradiance(vec3(0, 1, 0)) * 0.5;
		thick = t;
		vec3 T = exp(-vec3(0.40, 0.075, 0.06) * thick);
		refr = sand * light * T + scatter * (1.0 - T);
	}

	// ---- reflection
	vec3 R = reflect(-V, N);
	R.y = abs(R.y);
	vec3 refl = (uPlanar == 1 && uPond == 0) ? texture(uReflTex, clamp(suv + N.xz * 0.03, 0.001, 0.999)).rgb
	                                         : skyColor(R);

	float F = 0.02 + 0.98 * pow(1.0 - NdotV, 5.0);

	// ---- sun glints (GGX, very smooth surface)
	vec3 H = normalize(V + uSunDir);
	float NdotL = max(dot(N, uSunDir), 0.0);
	float Fs = 0.02 + 0.98 * pow(1.0 - max(dot(H, V), 0.0), 5.0);
	float spec = D_GGX(max(dot(N, H), 0.0), 0.012) * Fs / (4.0 * NdotV + 1e-3);
	vec3 glint = uSunColor * spec * step(0.001, NdotL);

	vec3 col = mix(refr, refl, F) + glint;

	// ---- foam where the water is very shallow (shore line)
	float foam = (uPond == 1 ? 0.0 : 1.0) * (1.0 - smoothstep(0.0, 0.45, thick0))
	           * smoothstep(0.4, 0.75, fbm(vRest * 1.3 + vec2(uTime * 0.12, uTime * 0.05)));
	vec3 foamC = vec3(0.85) * (0.5 + 0.15 * uSunColor.g * max(uSunDir.y, 0.0));
	col = mix(col, foamC, foam * 0.85);

	col = applyFog(col, vWorld, uCamPos, uFogDensity);
	// ponds fade into the ground at the rim (wet edge)
	FragColor = vec4(col, uPond == 1 ? 1.0 - smoothstep(0.82, 1.0, vEdge) : 1.0);
}
