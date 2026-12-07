// bloom: 2x downsample with a 13-tap filter (Call of Duty / Jimenez 2014)
in vec2 vNDC;
uniform sampler2D uSrc;
uniform vec2 uTexel;   // texel size of the source
out vec4 FragColor;
void main()
{
	vec2 uv = vNDC * 0.5 + 0.5;
	vec2 t = uTexel;
	vec3 a = texture(uSrc, uv + t * vec2(-2, 2)).rgb;
	vec3 b = texture(uSrc, uv + t * vec2( 0, 2)).rgb;
	vec3 c = texture(uSrc, uv + t * vec2( 2, 2)).rgb;
	vec3 d = texture(uSrc, uv + t * vec2(-2, 0)).rgb;
	vec3 e = texture(uSrc, uv).rgb;
	vec3 f = texture(uSrc, uv + t * vec2( 2, 0)).rgb;
	vec3 g = texture(uSrc, uv + t * vec2(-2,-2)).rgb;
	vec3 h = texture(uSrc, uv + t * vec2( 0,-2)).rgb;
	vec3 i = texture(uSrc, uv + t * vec2( 2,-2)).rgb;
	vec3 j = texture(uSrc, uv + t * vec2(-1, 1)).rgb;
	vec3 k = texture(uSrc, uv + t * vec2( 1, 1)).rgb;
	vec3 l = texture(uSrc, uv + t * vec2(-1,-1)).rgb;
	vec3 m = texture(uSrc, uv + t * vec2( 1,-1)).rgb;
	vec3 r = e * 0.125 + (a + c + g + i) * 0.03125 + (b + d + f + h) * 0.0625 + (j + k + l + m) * 0.125;
	FragColor = vec4(r, 1.0);
}
