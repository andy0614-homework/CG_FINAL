in vec2 vNDC;
uniform mat4 uInvViewProj;
uniform vec3 uCamPos;
out vec4 FragColor;
void main()
{
	vec4 w = uInvViewProj * vec4(vNDC, 1.0, 1.0);
	vec3 d = normalize(w.xyz / w.w - uCamPos);
	FragColor = vec4(skyColor(d), 1.0);
}
