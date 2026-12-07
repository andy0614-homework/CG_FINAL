out vec2 vNDC;
void main()
{
	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
	vNDC = p;
	gl_Position = vec4(p, 0.0, 1.0);
}
