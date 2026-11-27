#version 330

in vec4 vPosition;
in vec4 vColor;
in vec4 vNormal;
out vec4 color;
out vec3 normal;
out float depth;
uniform mat4 uModelViewProjectMatrix;
uniform mat3 uNormalMatrix;

void main (void)
{
  gl_Position = uModelViewProjectMatrix * vPosition;
  depth = gl_Position.w;
  color = vColor;
  normal = uNormalMatrix * vec3(vNormal);   // world space
}