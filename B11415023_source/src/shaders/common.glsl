// ---- shared by every shader (prepended after #version) ----
uniform float uTime;
uniform vec3  uSunDir;     // unit vector toward the sun
uniform vec3  uSunColor;   // sun irradiance (linear HDR)
uniform float uWaterLevel;

const float PI = 3.14159265;

// ---------------- noise ----------------
float hash12(vec2 p)
{
	vec3 p3 = fract(vec3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

float vnoise(vec2 p)
{
	vec2 i = floor(p), f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash12(i), hash12(i + vec2(1, 0)), u.x),
	           mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), u.x), u.y);
}

float fbm(vec2 p)
{
	float s = 0.0, a = 0.5;
	for (int i = 0; i < 5; ++i) {
		s += a * vnoise(p);
		p = p * 2.03 + vec2(1.7, 9.2);
		a *= 0.5;
	}
	return s;
}

// ---------------- sky ----------------
// HDR panorama (equirectangular, Poly Haven "pure sky") on texture unit 4;
// falls back to the procedural sky below if it could not be loaded
uniform sampler2D uSky;
uniform float uSkyScale;
uniform int   uHasSky;

vec2 equirect(vec3 d)
{
	return vec2(atan(d.z, d.x) / (2.0 * PI) + 0.5, acos(clamp(d.y, -1.0, 1.0)) / PI);
}

// lod 0 = sharp; higher = blurrier (used for ambient light and rough reflections)
vec3 skyTex(vec3 d, float lod, float maxValue)
{
	vec3 dd = normalize(vec3(d.x, max(d.y, 0.01), d.z));
	vec3 c = min(textureLod(uSky, equirect(dd), lod).rgb, vec3(maxValue)) * uSkyScale;
	if (d.y < 0.0) {   // below the horizon: distant sea
		vec3 hz = min(textureLod(uSky, equirect(normalize(vec3(d.x, 0.02, d.z))), 5.0).rgb, vec3(4.0)) * uSkyScale;
		c = mix(hz * 0.85, vec3(0.03, 0.14, 0.20), clamp(-d.y * 5.0, 0.0, 1.0));
	}
	return c;
}

vec3 proceduralSkyBase(vec3 d);
vec3 proceduralSky(vec3 d);

// sky without the sharp sun: fog, ambient
vec3 skyBase(vec3 d)
{
	return uHasSky == 1 ? skyTex(d, 3.0, 6.0) : proceduralSkyBase(d);
}

// what you see when you look at the sky (with the sun)
vec3 skyColor(vec3 d)
{
	return uHasSky == 1 ? skyTex(d, 0.0, 4000.0) : proceduralSky(d);
}

// diffuse light from the whole sky around direction n
vec3 skyIrradiance(vec3 n)
{
	return uHasSky == 1 ? skyTex(normalize(n + vec3(0.0, 0.3, 0.0)), 7.5, 6.0) : proceduralSkyBase(normalize(n + vec3(0.0, 0.6, 0.0)));
}

// reflection of the sky, blurrier for rough surfaces
vec3 skyReflect(vec3 r, float rough)
{
	return uHasSky == 1 ? skyTex(r, rough * 7.0, 30.0) : proceduralSkyBase(r);
}

vec3 proceduralSkyBase(vec3 d)
{
	vec3 zenith  = vec3(0.10, 0.27, 0.66);
	vec3 horizon = vec3(0.62, 0.77, 0.95);
	float y = max(d.y, 0.0);
	vec3 c = mix(horizon, zenith, pow(y, 0.5));
	float sd = max(dot(d, uSunDir), 0.0);
	c += uSunColor * (0.006 * pow(sd, 6.0) + 0.03 * pow(sd, 60.0));
	if (d.y < 0.0) // below the horizon: distant sea
		c = mix(horizon * 0.85, vec3(0.03, 0.14, 0.20), clamp(-d.y * 5.0, 0.0, 1.0));
	return c;
}

// full procedural sky with sun disk and clouds
vec3 proceduralSky(vec3 d)
{
	vec3 c = proceduralSkyBase(d);
	float sd = dot(d, uSunDir);
	if (d.y > 0.0) {
		vec2 uv = d.xz / (d.y + 0.12) * 1.3 + vec2(uTime * 0.004, uTime * 0.0015);
		float n = fbm(uv * 1.6);
		float cl = smoothstep(0.50, 0.85, n) * smoothstep(0.0, 0.25, d.y);
		float lit = 0.75 + 0.25 * smoothstep(0.5, 0.9, fbm(uv * 1.6 + uSunDir.xz * 0.08));
		vec3 cloud = vec3(1.05, 1.03, 1.0) * lit * (1.0 + 0.8 * pow(max(sd, 0.0), 8.0));
		c = mix(c, cloud * 1.15, cl * 0.9);
		if (sd > 0.99993) c += uSunColor * 40.0 * (1.0 - cl);
	}
	return c;
}

// ---------------- water surface: three ways to make it (P4) ----------------
// uWaveMode 0: sum of Gerstner sine waves (GPU Gems ch.1)
//           1: height maps: 200 animated frames, two layers (GPU Gems 2 ch.18)
//           2: wave equation solved on the GPU (sim.frag), sampled here
uniform int   uWaveMode;
uniform float uWaveScale;        // amplitude factor (the "waves" slider)
uniform sampler2DArray uHM;      // height map frames (R, 0.5 = rest)
uniform float uHMCount;
uniform sampler2D uSim;          // wave equation state (R = height in m)
uniform vec4  uSimRect;          // x0, z0, size (m)

// x: direction angle (rad), y: wavelength (m), z: amplitude (m)
const int NW = 8;
const vec3 WAVES[NW] = vec3[NW](
	vec3( 0.30, 9.0, 0.090), vec3(-0.45, 6.2, 0.065), vec3( 0.95, 4.3, 0.045),
	vec3(-1.10, 3.1, 0.032), vec3( 0.15, 2.2, 0.022), vec3( 1.70, 1.6, 0.016),
	vec3(-0.75, 1.15, 0.010), vec3( 2.30, 0.8, 0.007));

vec3 gerstner(vec2 xz, out vec3 N)
{
	vec3 d = vec3(0.0);
	vec3 n = vec3(0.0, 1.0, 0.0);
	for (int i = 0; i < NW; ++i) {
		vec2 D = vec2(cos(WAVES[i].x), sin(WAVES[i].x));
		float k = 2.0 * PI / WAVES[i].y;
		float A = WAVES[i].z * uWaveScale + 1e-5;
		float w = sqrt(9.81 * k);                 // deep-water dispersion
		float Q = 0.55 / (k * A * float(NW));     // steepness, sum(Q k A) < 1
		float th = k * dot(D, xz) - w * uTime;
		float c = cos(th), s = sin(th);
		d += vec3(Q * A * D.x * c, A * s, Q * A * D.y * c);
		n.x -= D.x * k * A * c;
		n.z -= D.y * k * A * c;
		n.y -= Q * k * A * s;
	}
	N = normalize(n);
	return d;
}

// one animated height map layer: frames played at 12 per second, blended
float hmLayer(vec2 uv, float frame)
{
	float f0 = mod(floor(frame), uHMCount);
	float f1 = mod(f0 + 1.0, uHMCount);
	float a = textureLod(uHM, vec3(uv, f0), 0.0).r;
	float b = textureLod(uHM, vec3(uv, f1), 0.0).r;
	return mix(a, b, fract(frame)) - 0.5;
}

// H = sum b(A x + B, A z + B, A t + B)  (two layers of different scale)
float heightMapHeight(vec2 xz)
{
	float h = 0.55 * hmLayer(xz / 22.0 + vec2(uTime * 0.008, 0.0), uTime * 12.0);
	h += 0.22 * hmLayer(mat2(0.8, -0.6, 0.6, 0.8) * xz / 8.0 + vec2(0.0, uTime * 0.015), uTime * 9.0 + 77.0);
	return h;
}

float simHeight(vec2 xz)
{
	return textureLod(uSim, (xz - uSimRect.xy) / uSimRect.z, 0.0).r;
}

float fieldHeight(vec2 xz)
{
	return (uWaveMode == 1 ? heightMapHeight(xz) : simHeight(xz)) * uWaveScale;
}

vec3 fieldNormal(vec2 xz)
{
	float e = uWaveMode == 1 ? 0.12 : 0.45;
	float hx = fieldHeight(xz + vec2(e, 0.0)) - fieldHeight(xz - vec2(e, 0.0));
	float hz = fieldHeight(xz + vec2(0.0, e)) - fieldHeight(xz - vec2(0.0, e));
	return normalize(vec3(-hx, 2.0 * e, -hz));
}

// displacement of the surface point at rest position xz; N = surface normal
vec3 waveDisplace(vec2 xz, out vec3 N)
{
	if (uWaveMode == 0)
		return gerstner(xz, N);
	N = fieldNormal(xz);
	return vec3(0.0, fieldHeight(xz), 0.0);
}

// small ripples for shading only (sum of sines, slopes)
vec2 rippleSlope(vec2 xz)
{
	vec2 g = vec2(0.0);
	for (int i = 0; i < 10; ++i) {
		float a = float(i) * 2.399 + 0.4;
		vec2 D = vec2(cos(a), sin(a));
		float L = 0.22 + 0.08 * float(i);
		float k = 2.0 * PI / L;
		float A = 0.0035 * L / 0.5;
		float th = k * dot(D, xz) - sqrt(9.81 * k) * uTime + float(i) * 1.7;
		g += D * (k * A * cos(th));
	}
	return g;
}

// full shading normal of the water at rest position xz
vec3 waterNormal(vec2 xz, float detail)
{
	vec3 N;
	waveDisplace(xz, N);
	// the wave equation surface is calm between ripples: less fine detail
	vec2 g = rippleSlope(xz) * detail * uWaveScale * (uWaveMode == 0 ? 1.0 : uWaveMode == 1 ? 0.35 : 0.5);
	return normalize(vec3(N.x - g.x, N.y, N.z - g.y));
}

// ---------------- PBR helpers ----------------
float D_GGX(float NdotH, float a)
{
	float a2 = a * a;
	float d = NdotH * NdotH * (a2 - 1.0) + 1.0;
	return a2 / (PI * d * d);
}

float G_Smith(float NdotV, float NdotL, float rough)
{
	float k = (rough + 1.0) * (rough + 1.0) / 8.0;
	return (NdotV / (NdotV * (1.0 - k) + k)) * (NdotL / (NdotL * (1.0 - k) + k));
}

vec3 F_Schlick(float c, vec3 F0)
{
	return F0 + (1.0 - F0) * pow(1.0 - c, 5.0);
}

// Karis' analytic approximation of the split-sum environment BRDF
vec3 envBRDF(vec3 F0, float rough, float NdotV)
{
	vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
	vec4 c1 = vec4(1.0, 0.0425, 1.04, -0.04);
	vec4 r = rough * c0 + c1;
	float a004 = min(r.x * r.x, exp2(-9.28 * NdotV)) * r.x + r.y;
	vec2 AB = vec2(-1.04, 1.04) * a004 + r.zw;
	return F0 * AB.x + AB.y;
}

vec3 applyFog(vec3 c, vec3 worldPos, vec3 camPos, float density)
{
	vec3 v = worldPos - camPos;
	float dist = length(v);
	// height fog: the haze lies low, high ground and tall things stay clear
	float f = (1.0 - exp(-dist * density)) * mix(1.0, exp(-max(worldPos.y, 0.0) * 0.025), 0.65);
	vec3 dir = normalize(vec3(v.x, max(v.y, 0.0) * 0.3 + 0.02, v.z));
	// looking toward the sun the haze scatters sunlight: brighter, warmer
	float toSun = pow(max(dot(normalize(v), uSunDir), 0.0), 6.0);
	vec3 fogC = skyBase(dir) * 0.95 + uSunColor * vec3(1.0, 0.8, 0.55) * 0.025 * toSun;
	return mix(c, fogC, f);
}
