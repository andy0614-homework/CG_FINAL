// P4 wave equation: one Verlet step of  d2y/dt2 = c^2 (d2y/dx2 + d2y/dz2)
// on the GPU (ping-pong between two RG32F textures: R = height now,
// G = height one step ago). See docs/References.md section 3.
//
//   y(t+1) = (2 - d) y(t) - (1 - d) y(t-1) + k * laplacian(y(t))
//   k = (c dt / dx)^2   (stable for k <= 0.5)
in vec2 vNDC;
uniform sampler2D uPrev;      // RG32F state
uniform sampler2D uMask;      // 1 = water, 0 = shore (fixed at rest)
uniform float uK;
uniform float uDamp;
uniform int   uNumDrops;
uniform vec4  uDrops[16];     // uv.x, uv.y, radius (uv), height (m)
out vec4 FragColor;

void main()
{
	ivec2 size = textureSize(uPrev, 0);
	ivec2 p = ivec2(gl_FragCoord.xy);
	vec2 s = texelFetch(uPrev, p, 0).rg;
	float h = s.r, hp = s.g;
	float l = texelFetch(uPrev, clamp(p + ivec2(1, 0), ivec2(0), size - 1), 0).r
	        + texelFetch(uPrev, clamp(p - ivec2(1, 0), ivec2(0), size - 1), 0).r
	        + texelFetch(uPrev, clamp(p + ivec2(0, 1), ivec2(0), size - 1), 0).r
	        + texelFetch(uPrev, clamp(p - ivec2(0, 1), ivec2(0), size - 1), 0).r
	        - 4.0 * h;
	float hn = (2.0 - uDamp) * h - (1.0 - uDamp) * hp + uK * l;

	// a drop pushes the surface (now and one step ago alike: a displacement
	// without speed, otherwise Verlet keeps moving it the same way forever)
	vec2 uv = (vec2(p) + 0.5) / vec2(size);
	float push = 0.0;
	for (int i = 0; i < uNumDrops; ++i) {
		vec2 d = uv - uDrops[i].xy;
		push += uDrops[i].w * exp(-dot(d, d) / (uDrops[i].z * uDrops[i].z));
	}
	float m = texelFetch(uMask, p, 0).r;
	FragColor = vec4((hn + push) * m, (h + push) * m, 0.0, 1.0);
}
