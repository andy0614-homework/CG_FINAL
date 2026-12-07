// bloom: upsample with a 3x3 tent filter, added onto the larger level
in vec2 vNDC;
uniform sampler2D uSrc;
uniform vec2 uTexel;   // texel size of the source (smaller level)
out vec4 FragColor;
void main()
{
	vec2 uv = vNDC * 0.5 + 0.5;
	vec2 t = uTexel;
	vec3 s = texture(uSrc, uv).rgb * 4.0;
	s += (texture(uSrc, uv + vec2(t.x, 0)).rgb + texture(uSrc, uv - vec2(t.x, 0)).rgb
	    + texture(uSrc, uv + vec2(0, t.y)).rgb + texture(uSrc, uv - vec2(0, t.y)).rgb) * 2.0;
	s += texture(uSrc, uv + t).rgb + texture(uSrc, uv - t).rgb
	   + texture(uSrc, uv + vec2(t.x, -t.y)).rgb + texture(uSrc, uv + vec2(-t.x, t.y)).rgb;
	FragColor = vec4(s / 16.0, 1.0);
}
