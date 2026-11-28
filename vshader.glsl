#version 330

in vec4 vPosition;
in vec4 vColor;
in vec4 vNormal;
in vec2 texCoord;
out vec2 tex;
out vec4 color;
out vec3 normal;
out float depth;
out vec3 worldPos;
uniform mat4 uModelViewProjectMatrix;
uniform mat3 uNormalMatrix;
uniform mat4 uModelMatrix;

void main (void)
{
  gl_Position = uModelViewProjectMatrix * vPosition;
  depth = gl_Position.w;
  color = vColor;
  normal = uNormalMatrix * vec3(vNormal);   // world space
  worldPos = vec3(uModelMatrix * vPosition);
  tex = texCoord;
}