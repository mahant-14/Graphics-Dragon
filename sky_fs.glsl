#version 330

in vec2 ndc;
out vec4 frag_color;

uniform mat4 uInvViewProj;
uniform vec3 uEye;
uniform vec3 uHorizon, uZenith, uGlow, uSunDir;
uniform float uGlowAmt;

void main()
{
  vec4 w = uInvViewProj * vec4(ndc, 1.0, 1.0);
  vec3 d = normalize(w.xyz / w.w - uEye);

  float t = pow(smoothstep(0.0, 1.0, clamp(d.y, 0.0, 1.0)), 0.7);   // zero slope at the horizon: no crease
  vec3 col = mix(uHorizon, uZenith, t);

  float s = max(dot(d, normalize(uSunDir)), 0.0);
  float glow = 0.45 * pow(s, 6.0) + 0.8 * pow(s, 60.0) + 2.0 * pow(s, 1500.0);
  col += uGlow * glow * uGlowAmt;

  frag_color = vec4(col, 1.0);
}