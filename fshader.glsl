#version 330

in vec4 color;
in vec3 normal;
out vec4 frag_color;
uniform int uShowNormals;

void main ()
{
  if (uShowNormals == 1)
    frag_color = vec4(normalize(normal) * 0.5 + 0.5, 1.0);   // debug: normal as colour
  else
    frag_color = color;
}