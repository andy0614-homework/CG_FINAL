// bloom step 1: keep only the bright part of the HDR image (soft knee)
in vec2 vNDC;
uniform sampler2D uSrc;
out vec4 FragColor;
void main()
{
	vec3 c = min(texture(uSrc, vNDC * 0.5 + 0.5).rgb, vec3(40.0));
	float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
	float k = clamp(l - 0.9, 0.0, 1.0);
	float w = max(l - 1.1, 0.0) + k * k * 0.25;
	FragColor = vec4(c * (w / max(l, 1e-4)), 1.0);
}
