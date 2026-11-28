#version 330

in vec4 color;
in vec3 normal;
in float depth;
out vec4 frag_color;

in vec2 tex;
uniform sampler2D uTexture;
uniform int uUseTexture;

uniform int uShowNormals;
uniform vec3 uFogColor;
uniform vec3 uKeyDir, uKeyColor, uFillDir, uFillColor;
uniform vec3 uSkyAmbient, uGroundAmbient;

const float FOG_START = 140.0;
const float FOG_END   = 320.0;

in vec3 worldPos;
uniform vec3 uEyePos;
uniform float uSpecular;
const float SHININESS = 32.0;

void main ()
{
  vec3 n = normalize(normal);

  if (uShowNormals == 1)
    {
      frag_color = vec4(n * 0.5 + 0.5, 1.0);     // debug: normal as colour
      return;
    }

  if (!gl_FrontFacing) n = -n;                   // two-sided lighting

  vec3 hemi = mix(uGroundAmbient, uSkyAmbient, 0.5 * n.y + 0.5);
  vec3 light = hemi
             + uKeyColor  * max(dot(n, normalize(uKeyDir)),  0.0)
             + uFillColor * max(dot(n, normalize(uFillDir)), 0.0);

  vec3 Lk = normalize(uKeyDir);
  vec3 V = normalize(uEyePos - worldPos);
  vec3 H = normalize(Lk + V);
  float spec = (dot(n, Lk) > 0.0) ? pow(max(dot(n, H), 0.0), SHININESS) : 0.0;

  vec4 albedo = color;
  if (uUseTexture == 1) albedo *= texture(uTexture, tex);

  vec3 lit = albedo.rgb * light + uSpecular * spec * uKeyColor;
  float f = clamp((FOG_END - depth) / (FOG_END - FOG_START), 0.0, 1.0);
  frag_color = vec4(mix(uFogColor, lit, f), albedo.a);
}