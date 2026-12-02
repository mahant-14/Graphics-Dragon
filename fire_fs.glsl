#version 330

in vec2 corner;
in float life;
in float seed;
out vec4 frag_color;

uniform float uGain;                        // brightness of one particle

vec3 ramp(float t)                          // white-yellow -> orange -> dark red
{
  const vec3 hot   = vec3(1.00, 0.95, 0.65);
  const vec3 mid   = vec3(1.00, 0.50, 0.10);
  const vec3 cool  = vec3(0.55, 0.08, 0.02);
  if (t < 0.35) return mix(hot, mid, t / 0.35);
  return mix(mid, cool, (t - 0.35) / 0.65);
}

void main()
{
  float r2 = dot(corner, corner);
  if (r2 > 1.0) discard;

  float soft = exp(-3.0 * r2);                                      // Gaussian blob
  float fade = smoothstep(0.0, 0.08, life) * pow(1.0 - life, 1.5);  // fade in, then out
  float flicker = 0.75 + 0.5 * seed;
  frag_color = vec4(ramp(life) * soft * fade * flicker * uGain, 1.0);   // additive: rgb is the energy
}