// multiply the blurred SSAO into the HDR image (blend: dst * src)
in vec2 vNDC;
uniform sampler2D uAO;
uniform float uStrength;
out vec4 FragColor;
void main()
{
	vec2 uv = vNDC * 0.5 + 0.5;
	vec2 px = 1.0 / vec2(textureSize(uAO, 0));
	float s = 0.0;
	for (int x = -1; x <= 1; ++x)
		for (int y = -1; y <= 1; ++y)
			s += texture(uAO, uv + vec2(x, y) * px * 1.5).r;
	float ao = s / 9.0;
	FragColor = vec4(vec3(mix(1.0, ao, uStrength)), 1.0);
}
