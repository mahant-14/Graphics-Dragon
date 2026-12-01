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

in vec4 vBoneIdx;
in vec4 vBoneWgt;
uniform int uSkinned;
layout(std140) uniform Bones { mat4 uBones[64]; };    // size = MAX_BONES in body.hpp

out vec3 restP;      // rest-pose position and normal: the texture coordinates of the skin
out vec3 restN;

void main (void)
{
  vec4 pos = vPosition;
  vec3 nrm = vec3(vNormal);
  if (uSkinned == 1)
    {
      mat4 M = mat4(0.0);
      for (int k = 0; k < 4; ++k)
        M += vBoneWgt[k] * uBones[int(vBoneIdx[k] + 0.5)];
      pos = M * vPosition;                  // sum w_i M_i v
      nrm = mat3(M) * nrm;                  // sum w_i R_i n (rigid M_i), normalised in the fragment shader
    }
  restP = vec3(vPosition);
  restN = vec3(vNormal);    
  gl_Position = uModelViewProjectMatrix * pos;
  depth = gl_Position.w;
  color = vColor;
  normal = uNormalMatrix * nrm;             // world space
  worldPos = vec3(uModelMatrix * pos);
  tex = texCoord;
}