#version 330

out vec2 ndc;

void main()
{
  // one triangle covering the screen: (-1,-1) (3,-1) (-1,3)
  vec2 p = vec2(float(gl_VertexID & 1) * 4.0 - 1.0, float(gl_VertexID >> 1) * 4.0 - 1.0);
  ndc = p;
  gl_Position = vec4(p, 1.0, 1.0);
}