#version 330

layout(location = 0) in vec2 aCorner;       // quad corner in (-1, 1)
layout(location = 1) in vec4 aPosSize;      // world-space centre, radius
layout(location = 2) in vec2 aLife;         // age fraction 0..1, per-particle seed

uniform mat4 uViewProj;
uniform vec3 uCamRight, uCamUp;             // camera axes in world space

out vec2 corner;
out float life;
out float seed;

void main()
{
  vec3 p = aPosSize.xyz + (uCamRight * aCorner.x + uCamUp * aCorner.y) * aPosSize.w;
  gl_Position = uViewProj * vec4(p, 1.0);
  corner = aCorner;
  life = aLife.x;
  seed = aLife.y;
}