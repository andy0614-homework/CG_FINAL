in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
in vec4 vLight;
in vec3 vColor;
uniform int uVertexColor;   // 1: albedo = vertex color (legacy geometry)

uniform vec3  uCamPos;
uniform vec3  uColor;
uniform float uRough;
uniform float uMetal;
uniform int   uKind;      // see MaterialKind in Renderer.H
uniform vec3  uEmissive;
uniform sampler2DShadow uShadow;     // depth compare
uniform sampler2D       uShadowRaw;  // same texture, raw depth (blocker search)
uniform float uShadowTexel;
uniform float uShadowDepthRange;     // meters covered by depth 0..1
uniform float uShadowWorldSize;      // meters covered by the map width
uniform int   uShadowQuality;        // 1: soft (PCSS), 0: 4 taps
uniform int   uCascade;              // 1: a sharper near shadow map too
uniform mat4  uLightVPNear;
uniform sampler2DShadow uShadowNear;
uniform float uShadowNearTexel;
uniform int   uCaustics;
uniform float uFogDensity;
uniform int   uHeadOn;      // the engine's headlight (spot light)
uniform vec3  uHeadPos;
uniform vec3  uHeadDir;

out vec4 FragColor;

const vec2 POISSON[16] = vec2[16](
	vec2(-0.94201624, -0.39906216), vec2(0.94558609, -0.76890725), vec2(-0.09418410, -0.92938870),
	vec2(0.34495938, 0.29387760), vec2(-0.91588581, 0.45771432), vec2(-0.81544232, -0.87912464),
	vec2(-0.38277543, 0.27676845), vec2(0.97484398, 0.75648379), vec2(0.44323325, -0.97511554),
	vec2(0.53742981, -0.47373420), vec2(-0.26496911, -0.41893023), vec2(0.79197514, 0.19090188),
	vec2(-0.24188840, 0.99706507), vec2(-0.81409955, 0.91437590), vec2(0.19984126, 0.78641367),
	vec2(0.14383161, -0.14100790));

// the near cascade: 16-tap PCF in a sharper map
float shadowNearFactor(out bool inside)
{
	vec4 l = uLightVPNear * vec4(vWorld, 1.0);
	vec3 p = l.xyz / l.w * 0.5 + 0.5;
	inside = p.x > 0.02 && p.x < 0.98 && p.y > 0.02 && p.y < 0.98 && p.z < 1.0;
	if (!inside) return 1.0;
	float a = hash12(gl_FragCoord.xy) * 6.2831853;
	mat2 rot = mat2(cos(a), sin(a), -sin(a), cos(a));
	float s = 0.0;
	for (int i = 0; i < 16; ++i)
		s += texture(uShadowNear, vec3(p.xy + rot * POISSON[i] * uShadowNearTexel * 2.0, p.z - 0.0004));
	return s / 16.0;
}

float shadowFarFactor();

// cascades: near map close to the camera, the big map further away
float shadowFactor()
{
	if (uCascade == 1) {
		bool inside;
		float n = shadowNearFactor(inside);
		if (inside) {
			vec4 l = uLightVPNear * vec4(vWorld, 1.0);
			vec2 e = abs(l.xy / l.w);                 // 0 in the middle, 1 at the edge
			float edge = smoothstep(0.75, 0.95, max(e.x, e.y));
			return edge > 0.0 ? mix(n, shadowFarFactor(), edge) : n;
		}
	}
	return shadowFarFactor();
}

// soft shadows (simplified PCSS): the further the occluder is from the
// receiver, the wider the penumbra
float shadowFarFactor()
{
	vec3 p = vLight.xyz / vLight.w * 0.5 + 0.5;
	if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0 || p.z > 1.0) return 1.0;
	if (uShadowQuality == 0) {
		float s = 0.0;
		for (int i = 0; i < 4; ++i)
			s += texture(uShadow, vec3(p.xy + POISSON[i * 4] * uShadowTexel * 1.5, p.z - 0.0005));
		return s * 0.25;
	}
	float a = hash12(gl_FragCoord.xy) * 6.2831853;
	mat2 rot = mat2(cos(a), sin(a), -sin(a), cos(a));
	const float bias = 0.0005;

	// 1. blocker search
	float searchR = uShadowTexel * 10.0;
	float sum = 0.0, cnt = 0.0;
	for (int i = 0; i < 16; ++i) {
		float d = texture(uShadowRaw, p.xy + rot * POISSON[i] * searchR).r;
		if (d < p.z - bias) { sum += d; cnt += 1.0; }
	}
	if (cnt == 0.0) return 1.0;

	// 2. penumbra width from the occluder-receiver distance (meters)
	float gap = (p.z - sum / cnt) * uShadowDepthRange;
	float pen = gap * 0.035 / uShadowWorldSize;           // in shadow-map uv
	float r = clamp(pen, uShadowTexel * 1.0, uShadowTexel * 12.0);

	// 3. filter
	float s = 0.0;
	for (int i = 0; i < 16; ++i)
		s += texture(uShadow, vec3(p.xy + rot * POISSON[i] * r, p.z - bias));
	return s / 16.0;
}

vec2 noiseGrad(vec2 p)
{
	float e = 0.06;
	float s0 = fbm(p);
	return vec2(fbm(p + vec2(e, 0.0)) - s0, fbm(p + vec2(0.0, e)) - s0) / e;
}

// ---------------- photo textures (Poly Haven / ambientCG, CC0) ----------------
uniform vec3  uTint;        // albedo texture factor (models)
uniform float uRoughMul;    // roughness texture factor (models)
uniform int   uTexMode;     // TexMode in Renderer.H: 0 none, 1 uv, 2 triplanar, 3 ground
uniform float uTexScale;    // repeats per meter
uniform sampler2D uAlb,  uNor,  uRgh;    // main set
uniform sampler2D uAlb2, uNor2, uRgh2;   // ground: damp sand
uniform sampler2D uAlb3, uNor3, uRgh3;   // ground: grass
uniform sampler2D uAlb4;                 // ground: rock (steep slopes, mountains)

// tangent frame from screen-space derivatives (Schueler 2013): no tangents needed
mat3 cotangentFrame(vec3 N, vec3 p, vec2 uv)
{
	vec3 dp1 = dFdx(p), dp2 = dFdy(p);
	vec2 duv1 = dFdx(uv), duv2 = dFdy(uv);
	vec3 dp2perp = cross(dp2, N), dp1perp = cross(N, dp1);
	vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
	vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;
	float m = max(dot(T, T), dot(B, B));
	if (m < 1e-12) return mat3(vec3(1, 0, 0), vec3(0, 0, 1), N);
	float inv = inversesqrt(m);
	return mat3(T * inv, B * inv, N);
}

vec3 tsNormal(sampler2D s, vec2 uv) { return texture(s, uv).xyz * 2.0 - 1.0; }

bool texturedMaterial(inout vec3 n, inout vec3 albedo, inout float rough)
{
	if (uTexMode == 1) {
		vec2 uv = vUV * uTexScale;
		albedo = texture(uAlb, uv).rgb * uTint;
		rough = clamp(texture(uRgh, uv).g * uRoughMul, 0.04, 1.0);
		n = normalize(cotangentFrame(n, vWorld, uv) * tsNormal(uNor, uv));
		return true;
	}
	if (uTexMode == 2) {                                // triplanar (rocks)
		vec3 w = pow(abs(n), vec3(4.0));
		w /= (w.x + w.y + w.z);
		vec3 p = vWorld * uTexScale;
		albedo = texture(uAlb, p.zy).rgb * w.x + texture(uAlb, p.xz).rgb * w.y + texture(uAlb, p.xy).rgb * w.z;
		rough = texture(uRgh, p.zy).g * w.x + texture(uRgh, p.xz).g * w.y + texture(uRgh, p.xy).g * w.z;
		vec2 uv = abs(n.y) > max(abs(n.x), abs(n.z)) ? p.xz : (abs(n.x) > abs(n.z) ? p.zy : p.xy);
		n = normalize(cotangentFrame(n, vWorld, uv) * tsNormal(uNor, uv));
		return true;
	}
	if (uTexMode == 3) {                                // ground: sand / damp sand / grass
		vec2 xz = vWorld.xz;
		float h = vWorld.y;
		float var = fbm(xz * 0.05);
		// two scales against visible tiling
		vec2 uvA = xz * uTexScale;
		vec2 uvB = mat2(0.8, -0.6, 0.6, 0.8) * xz * uTexScale * 0.31 + 0.37;
		float wetF   = smoothstep(uWaterLevel + 0.8, uWaterLevel + 0.05, h);
		float underF = smoothstep(uWaterLevel, uWaterLevel - 0.4, h);
		float gr = smoothstep(9.0, 22.0, vUV.x + 14.0 * (fbm(xz * 0.03) - 0.5));
		float wd = max(wetF, underF) * (1.0 - gr);
		float ws = (1.0 - wd) * (1.0 - gr);

		vec3 aS = mix(texture(uAlb, uvA).rgb, texture(uAlb, uvB).rgb, 0.4);
		vec3 aD = mix(texture(uAlb2, uvA).rgb, texture(uAlb2, uvB).rgb, 0.4);
		vec2 uvG = xz * 0.5;
		vec3 aG = mix(texture(uAlb3, uvG).rgb, texture(uAlb3, uvG * 0.23 + 0.5).rgb, 0.4);
		albedo = (aS * ws + aD * wd * mix(1.0, 1.25, underF) + aG * gr) * (0.85 + 0.3 * var);
		rough = texture(uRgh, uvA).g * ws + mix(texture(uRgh2, uvA).g, 0.35, wetF * (1.0 - underF)) * wd + texture(uRgh3, uvG).g * gr;
		// rock where it is steep or high (the mountains, the volcano)
		// mountains: dark jungle on the lower slopes, bare rock higher up and
		// where it is steep, dark basalt near the volcano's top
		float jungle = smoothstep(14.0, 30.0, h) * (1.0 - smoothstep(90.0, 130.0, h));
		vec3 aJ = mix(vec3(0.025, 0.055, 0.015), vec3(0.06, 0.09, 0.03), fbm(xz * 0.02));
		albedo = mix(albedo, aJ, jungle);
		float rockF = max(smoothstep(0.8, 0.6, n.y) * smoothstep(5.0, 15.0, h), smoothstep(100.0, 140.0, h));
		vec3 aR = texture(uAlb4, xz * 0.08).rgb * mix(0.55, 0.22, smoothstep(120.0, 220.0, h));
		albedo = mix(albedo, aR, rockF);
		rough = mix(rough, 0.85, max(rockF, jungle));
		vec3 t = tsNormal(uNor, uvA) * ws + tsNormal(uNor2, uvA) * wd + tsNormal(uNor3, uvG) * gr;
		mat3 tbn = mat3(normalize(vec3(1, 0, 0) - n * n.x), normalize(vec3(0, 0, 1) - n * n.z), n);
		n = normalize(tbn * vec3(t.xy, max(t.z, 0.2)));
		if (underF > 0.0) {                             // sand ripples on the lagoon floor
			float rp = cos(dot(xz, vec2(0.8, 0.6)) * 4.0 + fbm(xz * 0.4) * 7.0);
			n = normalize(n + vec3(0.8, 0.0, 0.6) * rp * 0.05 * underF);
		}
		return true;
	}
	return false;
}

void material(inout vec3 n, out vec3 albedo, out float rough, out float metal)
{
	albedo = uVertexColor == 1 ? vColor : uColor; rough = uRough; metal = uMetal;
	vec2 xz = vWorld.xz;

	if (texturedMaterial(n, albedo, rough)) {
		if (uKind == 5 && vWorld.y < uWaterLevel + 0.3) { albedo *= 0.6; rough *= 0.6; }   // wet rock
		return;
	}

	if (uKind == 1) {                                   // ground: sand, wet sand, lagoon floor, grass
		float h = vWorld.y;
		float var = fbm(xz * 0.15);
		vec2 g = noiseGrad(xz * 1.4);
		n = normalize(n + vec3(-g.x, 0.0, -g.y) * 0.06);
		vec3 dry   = vec3(0.36, 0.30, 0.20) * (0.85 + 0.3 * var);
		vec3 wet   = vec3(0.27, 0.22, 0.15);
		vec3 under = vec3(0.42, 0.38, 0.28) * (0.8 + 0.3 * var);
		float wetF   = smoothstep(uWaterLevel + 0.7, uWaterLevel + 0.05, h);
		float underF = smoothstep(uWaterLevel, uWaterLevel - 0.4, h);
		albedo = mix(mix(dry, wet, wetF), under, underF);
		rough = mix(mix(0.92, 0.4, wetF), 0.8, underF);
		if (underF > 0.0) {                             // sand ripples on the floor
			float rp = cos(dot(xz, vec2(0.8, 0.6)) * 4.0 + fbm(xz * 0.4) * 7.0);
			n = normalize(n + vec3(0.8, 0.0, 0.6) * rp * 0.06 * underF);
		}
		float gr = smoothstep(9.0, 20.0, vUV.x + 12.0 * (fbm(xz * 0.035) - 0.5));
		vec3 grass = mix(vec3(0.04, 0.09, 0.015), vec3(0.10, 0.12, 0.03), fbm(xz * 0.4));
		albedo = mix(albedo, grass, gr);
		rough = mix(rough, 0.85, gr);
	} else if (uKind == 2) {                            // wood ties
		float grain = fbm(vec2(vUV.x * 6.0, vUV.y * 0.6) + floor(vWorld.xz * 3.0));
		albedo = vec3(0.23, 0.14, 0.07) * (0.6 + 0.7 * grain);
	} else if (uKind == 3) {                            // palm bark
		float rings = 0.7 + 0.3 * smoothstep(0.2, 0.8, fract(vUV.y * 2.6));
		albedo = vec3(0.24, 0.20, 0.15) * rings * (0.75 + 0.5 * fbm(vUV * vec2(10.0, 3.0)));
	} else if (uKind == 4) {                            // palm leaf
		albedo = mix(vec3(0.05, 0.13, 0.02), vec3(0.14, 0.20, 0.04), fbm(vWorld.xz * 0.6 + vWorld.y));
		albedo *= mix(1.0, 0.75, vUV.x);
	} else if (uKind == 6) {                            // grass blades: darker at the root
		float v = fbm(vWorld.xz * 0.15);
		albedo = mix(vec3(0.09, 0.15, 0.035), vec3(0.20, 0.24, 0.07), v) * mix(0.75, 1.15, vUV.y);
		n = normalize(vec3(0.0, 1.0, 0.0) + n * 0.3);	// light it like the ground under it
	} else if (uKind == 5) {                            // rock
		vec2 p = xz * 1.3 + vWorld.y * 0.9;
		float r = fbm(p);
		vec2 g = noiseGrad(p * 2.0);
		n = normalize(n + vec3(-g.x, 0.0, -g.y) * 0.15);
		albedo = vec3(0.31, 0.29, 0.26) * (0.55 + 0.75 * r);
		if (vWorld.y < uWaterLevel + 0.3) { albedo *= 0.6; rough = 0.5; }
	}
}

void main()
{
	vec3 V = normalize(uCamPos - vWorld);
	vec3 n = normalize(vNormal);
	if ((uKind == 4 || uKind == 6) && dot(n, V) < 0.0) n = -n;   // two-sided leaves and grass

	vec3 albedo; float rough, metal;
	material(n, albedo, rough, metal);

	vec3 L = uSunDir;
	vec3 H = normalize(V + L);
	float NdotL = max(dot(n, L), 0.0);
	float NdotV = max(dot(n, V), 1e-3);
	vec3 F0 = mix(vec3(0.04), albedo, metal);
	float a = max(rough * rough, 0.002);
	float sh = shadowFactor();

	// sunlight that reaches points under water is absorbed on the way down
	float depthW = max(uWaterLevel - vWorld.y, 0.0);
	vec3 sunT = exp(-vec3(0.40, 0.075, 0.06) * depthW * 1.4);

	vec3 F = F_Schlick(max(dot(H, V), 0.0), F0);
	vec3 spec = D_GGX(max(dot(n, H), 0.0), a) * G_Smith(NdotV, NdotL, rough) * F / (4.0 * NdotV * NdotL + 1e-4);
	vec3 kd = (1.0 - F) * (1.0 - metal);
	vec3 sunLight = uSunColor * NdotL * sh * sunT;

	// caustics: focusing of sunlight by the waves = area ratio of the
	// refracted light bundle (idea of GPU Gems ch.2, evaluated per pixel)
	if (uCaustics == 1 && depthW > 0.0) {
		vec3 Nw = waterNormal(vWorld.xz, 0.6);
		vec3 rd = refract(-uSunDir, Nw, 1.0 / 1.33);
		vec2 hit = vWorld.xz + rd.xz * (depthW / max(-rd.y, 0.2));
		vec2 dx0 = dFdx(vWorld.xz), dy0 = dFdy(vWorld.xz);
		vec2 dx1 = dFdx(hit), dy1 = dFdy(hit);
		float a0 = abs(dx0.x * dy0.y - dx0.y * dy0.x);
		float a1 = abs(dx1.x * dy1.y - dx1.y * dy1.x);
		float c = clamp(a0 / max(a1, 1e-7), 0.0, 5.0);
		float fade = smoothstep(0.0, 0.6, depthW) * (1.0 - smoothstep(25.0, 90.0, length(uCamPos - vWorld)));
		sunLight *= mix(1.0, c, fade);
	}

	vec3 col = (kd * albedo / PI + spec) * sunLight;

	// headlight: a warm spot light in front of the engine (local light,
	// falls off with distance, soft edge between 18 and 26 degrees)
	if (uHeadOn == 1) {
		vec3 toL = uHeadPos - vWorld;
		float d2 = dot(toL, toL);
		vec3 Lh = toL * inversesqrt(d2);
		float cone = smoothstep(cos(radians(32.0)), cos(radians(20.0)), dot(-Lh, uHeadDir));
		float NdotLh = max(dot(n, Lh), 0.0);
		if (cone > 0.0 && NdotLh > 0.0) {
			vec3 Hh = normalize(V + Lh);
			vec3 Fh = F_Schlick(max(dot(Hh, V), 0.0), F0);
			vec3 sh2 = D_GGX(max(dot(n, Hh), 0.0), a) * G_Smith(NdotV, NdotLh, rough) * Fh / (4.0 * NdotV * NdotLh + 1e-4);
			vec3 radiance = vec3(1.0, 0.86, 0.62) * 2600.0 * cone / (d2 + 4.0);
			col += ((1.0 - Fh) * (1.0 - metal) * albedo / PI + sh2) * radiance * NdotLh;
		}
	}
	if (uKind == 4 || uKind == 6) // light through the leaves and blades
		col += albedo * uSunColor * max(dot(-n, L), 0.0) * sh * 0.12;

	// ambient: sky dome + warm ground bounce; sky reflection for specular
	vec3 skyAmb = skyIrradiance(n);
	vec3 bounce = vec3(0.30, 0.26, 0.18) * 0.45;
	vec3 irr = mix(bounce, skyAmb, clamp(n.y * 0.5 + 0.5, 0.0, 1.0));
	// places the sun cannot reach are lit by the blue sky only: cool shadows
	irr *= mix(vec3(0.82, 0.94, 1.18), vec3(1.0), sh);
	vec3 R = reflect(-V, n);
	vec3 env = R.y > 0.0 ? skyReflect(R, rough) : bounce;
	float occ = 0.7 + 0.3 * sh;
	vec3 waterTint = mix(vec3(1.0), vec3(0.35, 0.75, 0.8), clamp(depthW * 0.5, 0.0, 1.0));
	col += (kd * albedo * irr + env * envBRDF(F0, rough, NdotV)) * occ * waterTint;

	col += uEmissive;
	if (uCascade == 2) {		// debug: show the near cascade (red) and its shadow value
		bool inside;
		float nn = shadowNearFactor(inside);
		if (inside) col = vec3(1.0, nn, nn);
	}
	col = applyFog(col, vWorld, uCamPos, uFogDensity);
	FragColor = vec4(col, 1.0);
}
