layout(location = 0) in vec3 aPos;
uniform mat4 uViewProj;
uniform int  uPond;          // 1: a small pond (unit disc placed by uPlace / uPondShape)
uniform vec4 uPlace;         // pond center x, z, -, water level
uniform vec4 uPondShape;     // radius x, radius z, cos(angle), sin(angle)
out vec3 vWorld;
out vec2 vRest;
out float vEdge;             // 0 in the middle, 1 at the rim (ponds)
void main()
{
	vec2 xz = aPos.xz;
	float level = uWaterLevel;
	vEdge = 0.0;
	if (uPond == 1) {
		vec2 e = aPos.xz * uPondShape.xy;
		xz = uPlace.xy + vec2(e.x * uPondShape.z + e.y * uPondShape.w, -e.x * uPondShape.w + e.y * uPondShape.z);
		level = uPlace.w;
		vEdge = length(aPos.xz);
	}
	vec3 N;
	vec3 d = waveDisplace(xz, N);
	if (uPond == 1) d *= vec3(0.0, 0.3, 0.0);       // ripples, no sideways motion
	vec3 p = vec3(xz.x, level, xz.y) + d;
	vWorld = p;
	vRest = xz;
	gl_Position = uViewProj * vec4(p, 1.0);
}
