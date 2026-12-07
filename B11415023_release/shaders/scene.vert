layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;

uniform mat4 uModel;
uniform mat4 uViewProj;
uniform mat4 uLightVP;
uniform vec4 uClipPlane;
uniform int  uKind;

out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
out vec4 vLight;
out vec3 vColor;

void main()
{
	vec4 w = uModel * vec4(aPos, 1.0);
	if (uKind == 6) {
		// grass bends in the wind, only the tip moves
		float s = aUV.y * aUV.y;
		float ph = w.x * 0.21 + w.z * 0.17;
		w.xz += vec2(sin(uTime * 2.1 + ph), cos(uTime * 1.7 + ph * 1.3)) * 0.18 * s;
	}
	if (uKind == 4) {
		// palm leaves sway in the wind: more at the tip of the frond (uv.y)
		float s = aUV.y * aUV.y;
		float ph = w.x * 0.35 + w.z * 0.22;
		w.xyz += vec3(sin(uTime * 1.6 + ph) * 0.22,
		              sin(uTime * 2.3 + ph * 1.3) * 0.10 - 0.05,
		              cos(uTime * 1.2 + ph * 0.8) * 0.16) * s;
	}
	vWorld = w.xyz;
	vNormal = mat3(uModel) * aNormal;
	vUV = aUV;
	vColor = vec3(1.0);
	vLight = uLightVP * w;
	gl_ClipDistance[0] = dot(w, uClipPlane);
	gl_Position = uViewProj * w;
}
