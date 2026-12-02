#version 330

in vec2 corner;
in float life;
in float seed;
out vec4 frag_color;

uniform vec3 uLight;                        // scene brightness: smoke is dim at night

void main()
{
  float r2 = dot(corner, corner);
  if (r2 > 1.0) discard;

  float soft = exp(-2.5 * r2);
  float fade = smoothstep(0.0, 0.15, life) * pow(1.0 - life, 1.2);
  vec3 col = mix(vec3(0.55, 0.28, 0.12), vec3(0.25, 0.25, 0.28), smoothstep(0.0, 0.35, life)) * uLight;
  float alpha = soft * fade * 0.30 * (0.7 + 0.5 * seed);
  frag_color = vec4(col, alpha);            // straight alpha: blended with GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA
}