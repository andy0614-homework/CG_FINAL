// SSAO: how much of the hemisphere above each pixel is blocked by nearby
// geometry, from the depth buffer only (Crytek-style, normal-oriented)
in vec2 vNDC;
uniform sampler2D uDepth;
uniform mat4 uProj;
uniform mat4 uInvProj;
uniform float uRadius;      // world units
out vec4 FragColor;

vec3 viewPos(vec2 uv)
{
	float d = textureLod(uDepth, uv, 0.0).r;
	vec4 p = uInvProj * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
	return p.xyz / p.w;
}

void main()
{
	vec2 uv = vNDC * 0.5 + 0.5;
	float d = textureLod(uDepth, uv, 0.0).r;
	if (d >= 0.99999) { FragColor = vec4(1.0); return; }   // sky
	vec3 P = viewPos(uv);
	vec3 N = normalize(cross(dFdx(P), dFdy(P)));
	if (dot(N, -P) < 0.0) N = -N;

	// a random rotation per pixel, then a fixed hemisphere kernel
	float a = hash12(gl_FragCoord.xy) * 6.2831853;
	vec3 rnd = vec3(cos(a), sin(a), 0.0);
	vec3 T = normalize(rnd - N * dot(rnd, N));
	vec3 B = cross(N, T);
	mat3 tbn = mat3(T, B, N);

	const int K = 12;
	float occ = 0.0;
	for (int i = 0; i < K; ++i) {
		float fi = float(i);
		vec3 k = normalize(vec3(hash12(vec2(fi, 1.3)) * 2.0 - 1.0, hash12(vec2(fi, 7.1)) * 2.0 - 1.0, hash12(vec2(fi, 3.7)) * 0.9 + 0.1));
		float sc = mix(0.15, 1.0, (fi / float(K)) * (fi / float(K)));
		vec3 S = P + tbn * k * (uRadius * sc);
		vec4 c = uProj * vec4(S, 1.0);
		vec2 suv = c.xy / c.w * 0.5 + 0.5;
		if (suv.x < 0.0 || suv.x > 1.0 || suv.y < 0.0 || suv.y > 1.0) continue;
		float sz = viewPos(suv).z;
		float range = smoothstep(0.0, 1.0, uRadius / max(abs(P.z - sz), 1e-3));
		occ += (sz >= S.z + 0.05 ? 1.0 : 0.0) * range;
	}
	FragColor = vec4(vec3(1.0 - occ / float(K)), 1.0);
}
