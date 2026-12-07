// old fixed-function geometry (glBegin / glColor / glu quadrics) drawn
// with the new lighting. The GL modelview holds the MODEL matrix only.
uniform mat4 uViewProj;
uniform mat4 uLightVP;
uniform vec4 uClipPlane;

out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
out vec4 vLight;
out vec3 vColor;

void main()
{
	vec4 w = gl_ModelViewMatrix * gl_Vertex;
	vWorld = w.xyz;
	vNormal = gl_NormalMatrix * gl_Normal;
	vUV = vec2(0.0);
	vColor = pow(clamp(gl_Color.rgb, 0.0, 1.0), vec3(2.2));   // sRGB colors -> linear albedo
	vLight = uLightVP * w;
	gl_ClipDistance[0] = dot(w, uClipPlane);
	gl_Position = uViewProj * w;
}
