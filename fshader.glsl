#version 330

in vec4 color;
in vec3 normal;
out vec4 frag_color;
uniform int uShowNormals;

const float AMBIENT = 0.25;

void main ()
{
  vec3 n = normalize(normal);

  if (uShowNormals == 1)
    {
      frag_color = vec4(n * 0.5 + 0.5, 1.0);     // debug: normal as colour
      return;
    }

  vec3 L = normalize(vec3(-0.5, 1.0, 0.4));      // direction TOWARD the light, world space
  if (!gl_FrontFacing) n = -n;                   // two-sided lighting

  float diff = max(dot(n, L), 0.0);
  frag_color = vec4(color.rgb * (AMBIENT + (1.0 - AMBIENT) * diff), color.a);
}