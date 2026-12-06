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
uniform float uBumpScale;     // relief height in world units; 0 = off

const float FOG_START = 140.0;
const float FOG_END   = 320.0;

in vec3 worldPos;
uniform vec3 uEyePos;
uniform float uSpecular;
const float SHININESS = 32.0;

in vec3 restP;
in vec3 restN;
uniform int uTriplanar;       // 1 = the skin: scales from the rest-pose position
const float TRI_TILE = 8.0;   // world units per texture tile in the rest pose
const float HEAD_Z = 49.0;    // rest-pose z of the neck tip = 2 TORSO_LEN + NECK_COUNT NECK_LEN (spine_params)

uniform float uTranslucency;  // > 0 on the wing membrane: warm light through the sheet

uniform vec3 uFirePos;        // world-space position of the flame light
uniform vec3 uFireColor;      // colour * strength (zero = off)
uniform float uFireRange;

// body palette (set from C++, see Palette in dragon.hpp): stop colours at the body coordinates below
uniform vec3 uBodyStop[5];
uniform vec3 uPale;
uniform vec3 uRim;
const float STOP_A[5] = float[5](-50.0, -15.0, 5.0, 30.0, 60.0);

uniform vec3 uBone;        // keratin colour: horns, toes, spikes (alpha 0.5)
uniform vec3 uTint;        // multiplies the albedo: the ground's palette colour while it draws, 1 otherwise
uniform float uEyeBlue;    // 0..1: swap red and blue of the albedo (eyes only)

uniform vec3 uSunDir;         // same sun as the sky pass
uniform vec3 uSunGlow;        // glow colour * strength; zero = no glow in the fog

uniform vec4 uLeg[8];         // rest-pose +X legs (uploaded by Skin::init): [0..3] hind, [4..7] fore; xyz = hip, knee, ankle, toe base; w = capsule radius there
uniform int uFore;            // 1 = the dragon build: the foreleg polyline at uLeg[4..7] is valid
const float LEG_TILES = 3.0;  // texture tiles around a limb (4 scales each, so 12 around). Must be an integer: the texture wraps
const float TWO_PI = 6.2831853;

vec3 palette_color(float a, float belly)
{
  vec3 c = uBodyStop[0];
  for (int i = 0; i < 4; ++i)
    c = mix(c, uBodyStop[i + 1], smoothstep(STOP_A[i], STOP_A[i + 1], a));
  return mix(c, uPale, 0.75 * belly);
}

// n perturbed by a height field whose screen-space change is (dhdx, dhdy), in world units
vec3 bumped(vec3 n, vec3 P, float dhdx, float dhdy)
{
  vec3 sx = dFdx(P), sy = dFdy(P);
  vec3 r1 = cross(sy, n), r2 = cross(n, sx);
  float det = dot(sx, r1);
  vec3 grad = sign(det) * (dhdx * r1 + dhdy * r2);
  return normalize(abs(det) * n - grad);
}

// scales per unit length, as a function of the rest-pose position (pelvis frame: z = body coordinate)
float density(vec3 p)
{
  float d = 1.0;
  d += 0.6 * smoothstep(24.0, 49.0, p.z);            // neck: finer
  d += 0.8 * smoothstep(48.0, 52.0, p.z);            // head: finest
  d += 1.0 * (1.0 - smoothstep(-45.0, 0.0, p.z));    // tail: finer toward the tip
  d += 0.8 * (1.0 - smoothstep(-12.0, -6.0, p.y));   // lower legs
  return d;
}

// weighted blend of the three axis projections; w = triplanar weights
vec4 tri_sample(vec3 p, vec3 w)
{
  vec3 q = p * (density(p) / TRI_TILE);
  return w.x * texture(uTexture, q.yz)
       + w.y * texture(uTexture, q.xz)
       + w.z * texture(uTexture, q.xy);
}

// Limb coordinates of a rest-pose point on the +X leg whose polyline starts at uLeg[base] (|x| mirrors the other leg).
// ang = (e.x, e.n): the offset from the axis in the limb frame (x outward, n the in-plane normal)
// rows = distance along the limb in tile rows, with square scales at the local radius (integral of K / (2 pi r) ds)
// dist = distance to the nearest limb surface, arc = distance along the limb from the hip
void leg_coords(int base, vec3 p, out vec2 ang, out float rows, out float dist, out float arc)
{
  vec3 q = vec3(abs(p.x), p.y, p.z);
  float best = 1e9, v0 = 0.0, s0 = 0.0;
  ang = vec2(1.0, 0.0); rows = 0.0; dist = 0.0; arc = 0.0;
  for (int i = 0; i < 3; ++i)
  {
    vec3 a = uLeg[base + i].xyz, b = uLeg[base + i + 1].xyz;
    float ra = uLeg[base + i].w, rb = uLeg[base + i + 1].w;
    vec3 ab = b - a;
    float len = length(ab);
    vec3 axis = ab / len;
    float t = clamp(dot(q - a, ab) / (len * len), 0.0, 1.0);
    vec3 e = q - (a + ab * t);
    float r = mix(ra, rb, t);
    float k = LEG_TILES / TWO_PI;
    float seg = (abs(rb - ra) > 1e-3) ? k * len / (rb - ra) * log(r / ra) * 1.0 : k * t * len / ra;   // rows to this point
    float seg_end = (abs(rb - ra) > 1e-3) ? k * len / (rb - ra) * log(rb / ra) : k * len / ra;      // rows over the whole bone
    float d = length(e) - r;
    if (d < best)
    {
      best = d;
      vec3 n = normalize(cross(axis, vec3(1.0, 0.0, 0.0)));
      ang = vec2(e.x + 1e-5, dot(e, n));
      rows = v0 + seg;
      dist = d;
      arc = s0 + t * len;
    }
    v0 += seg_end;
    s0 += len;
  }
}

// scale texture at a rest-pose point: body triplanar, blended into the limb mapping on the legs
vec4 skin_sample(vec3 p, vec3 w)
{
  vec4 body = tri_sample(p, w);

  vec2 ang; float rows, dist, arc;
  leg_coords(0, p, ang, rows, dist, arc);                               // hind leg
  if (uFore == 1)                                                       // the nearer of the two legs wins
  {
    vec2 ang2; float rows2, dist2, arc2;
    leg_coords(4, p, ang2, rows2, dist2, arc2);
    if (dist2 < dist) { ang = ang2; rows = rows2; dist = dist2; arc = arc2; }
  }
  float on = (color.a < 0.25) ? 1.0 : 0.0;                              // palette-class skin only (not toes, horns, claws)
  float wl = on * (1.0 - smoothstep(0.4, 1.6, dist)) * smoothstep(0.3, 3.0, arc);

  float v  = -rows;                                                     // tips point toward -v: toward the foot
  float uA = atan(ang.y, ang.x) * (LEG_TILES / TWO_PI);                 // seam on the inner side of the limb
  float uB = atan(-ang.y, -ang.x) * (LEG_TILES / TWO_PI);               // the same angle turned half a revolution: seam on the outer side
  vec2 gAx = dFdx(vec2(uA, v)), gAy = dFdy(vec2(uA, v));
  vec2 gBx = dFdx(vec2(uB, v)), gBy = dFdy(vec2(uB, v));
  bool useB = (abs(gAx.x) + abs(gAy.x)) > (abs(gBx.x) + abs(gBy.x));    // pick the version with no seam under this pixel
  vec2 uv = useB ? vec2(uB + 0.5 * LEG_TILES, v) : vec2(uA, v);         // + K/2 tiles undoes the half turn (K/2 = 0.5 mod 1)
  vec4 limb = textureGrad(uTexture, uv, useB ? gBx : gAx, useB ? gBy : gAy);

  return mix(body, limb, wl);
}

const float PLATE_TILE = 3.0;   // world units per belly plate (before the density factor)

// 1 on the underside of the torso, neck and tail; 0 on flanks, back, limbs, horns and spikes
float belly_mask(vec3 p, vec3 nrm, float strength)
{
  float down   = smoothstep(0.15, 0.75, -normalize(nrm).y);   // same ramp paint_body uses for the pale colour
  float centre = 1.0 - smoothstep(3.0, 5.0, abs(p.x));        // keeps plates off thighs, shins and toes
  return down * centre * smoothstep(0.7, 1.0, strength);
}

// transverse plate height: 1 on the plate, 0 in the groove at each boundary
float plate_h(vec3 p)
{
  float f = fract(p.z * density(p) / PLATE_TILE);
  return smoothstep(0.0, 0.15, f) * smoothstep(0.0, 0.15, 1.0 - f);
}

void main ()
{
  vec3 n = normalize(normal);

  if (uShowNormals == 1)
    {
      frag_color = vec4(n * 0.5 + 0.5, 1.0);     // debug: normal as colour
      return;
    }

  if (!gl_FrontFacing) n = -n;                   // two-sided lighting

  if (uUseTexture == 1 && uBumpScale != 0.0)
  {
    float h0  = texture(uTexture, tex).a;
    float dhx = (texture(uTexture, tex + dFdx(tex)).a - h0) * uBumpScale;
    float dhy = (texture(uTexture, tex + dFdy(tex)).a - h0) * uBumpScale;
    n = bumped(n, worldPos, dhx, dhy);
  }

  vec4 tri = vec4(1.0);
  float strength = tex.x;                        // 1 on the body, less on horns and spikes
  float belly = 0.0, plate = 1.0;

  // mouth lining and nostrils: decals in rest-pose coordinates, palette-class skin only (body and jaw)
  float mouth = 0.0, nostril = 0.0, nring = 0.0, hz = 0.0;
  if (uTriplanar == 1 && color.a < 0.25)
  {
    vec3 rn = normalize(restN);
    float ax = abs(restP.x);
    hz = restP.z - HEAD_Z;

    float roof = smoothstep(3.2, 3.8, hz) * (1.0 - smoothstep(8.2, 8.7, hz))
               * smoothstep(0.2, 0.6, -rn.y) * smoothstep(-1.0, -0.8, restP.y);
    float jawtop = smoothstep(0.7, 1.3, hz) * (1.0 - smoothstep(7.0, 7.6, hz))
                 * smoothstep(0.2, 0.6, rn.y) * (1.0 - smoothstep(-0.25, 0.0, restP.y));
    mouth = max(roof, jawtop) * (1.0 - smoothstep(0.7, 1.1, ax));

    vec2 d = vec2(ax - 0.40, hz - 7.7);
    vec2 dr = vec2(0.94 * d.x + 0.34 * d.y, -0.34 * d.x + 0.94 * d.y);    // slit tilted about 20 degrees
    vec2 qn = dr / vec2(0.14, 0.27);
    float e = dot(qn, qn);
    float up = smoothstep(0.4, 0.7, rn.y);
    nostril = (1.0 - smoothstep(0.55, 1.0, e)) * up;
    nring   = smoothstep(0.5, 1.0, e) * (1.0 - smoothstep(1.4, 2.4, e)) * up;

    strength *= 1.0 - max(mouth, nostril);               // no scale tint, bump or cavity on the lining
  }

  if (uTriplanar == 1)
  {
    vec3 w = pow(abs(normalize(restN)), vec3(8.0));
    w /= (w.x + w.y + w.z);
    tri = skin_sample(restP, w);
    belly = belly_mask(restP, restN, strength);
    plate = plate_h(restP);
    if (uBumpScale != 0.0)
    {
      float amp = uBumpScale * strength / density(restP);
      vec3 px = restP + dFdx(restP), py = restP + dFdy(restP);
      float h0 = mix(tri.a, 1.5 * plate, belly);
      float hx = mix(skin_sample(px, w).a, 1.5 * plate_h(px), belly);
      float hy = mix(skin_sample(py, w).a, 1.5 * plate_h(py), belly);
      n = bumped(n, worldPos, (hx - h0) * amp, (hy - h0) * amp);
    }
  }

  // ambient occlusion: baked per vertex in tex.y (skin only), times a cavity term from the scale height
  float ao = 1.0;
  if (uTriplanar == 1)
  {
    float cav = mix(0.6, 1.0, smoothstep(0.0, 0.6, tri.a));
    ao = clamp(tex.y, 0.0, 1.0) * mix(1.0, mix(cav, 1.0, belly), strength);
  }
  float aod = mix(1.0, ao, 0.6);           // direct light is occluded less than ambient

  vec3 hemi = mix(uGroundAmbient, uSkyAmbient, 0.5 * n.y + 0.5) * ao;
  vec3 light = hemi
             + (uKeyColor  * max(dot(n, normalize(uKeyDir)),  0.0)
              + uFillColor * max(dot(n, normalize(uFillDir)), 0.0)) * aod;

  vec3 toF = uFirePos - worldPos;
  float dF = length(toF);
  float fa = clamp(1.0 - (dF * dF) / (uFireRange * uFireRange), 0.0, 1.0);
  light += uFireColor * (fa * fa) * max(dot(n, toF / max(dF, 1e-3)), 0.0) * aod;

  vec3 Lk = normalize(uKeyDir);
  vec3 V = normalize(uEyePos - worldPos);
  vec3 H = normalize(Lk + V);
  float spec = (dot(n, Lk) > 0.0) ? pow(max(dot(n, H), 0.0), SHININESS) : 0.0;

  vec4 albedo = color;
  if (color.a < 0.75)                 // colour class marker, set in Skin::init: 0 body palette, 0.5 keratin, 1 own colour
  {
    if (color.a < 0.25)
    {
      float pb = smoothstep(0.15, 0.75, -normalize(restN).y) * smoothstep(0.7, 1.0, strength);
      albedo = vec4(palette_color(restP.z, pb), 1.0);
    }
    else albedo = vec4(uBone, 1.0);
  }

  if (uUseTexture == 1) albedo.rgb *= texture(uTexture, tex).rgb;
  albedo.rgb = mix(albedo.rgb, albedo.bgr, uEyeBlue);
  albedo.rgb *= uTint;
  
  if (uTriplanar == 1)
  {
    albedo.rgb *= mix(vec3(1.0), tri.rgb, strength * (1.0 - 0.7 * belly));   // plates replace most of the scale tint
    albedo.rgb *= mix(1.0, 0.7 + 0.3 * plate, belly);                       // dark grooves between plates
    float back = smoothstep(0.6, 0.95, normalize(restN).y) * smoothstep(0.7, 1.0, strength);
    albedo.rgb *= mix(1.0, 0.68, back);                                     // darker dorsal band (neutral: works for both palettes)
    albedo.rgb *= 0.92 + 0.08 * sin(0.31 * restP.x + 0.17 * restP.y) * sin(0.23 * restP.z + 0.4 * restP.y);
  }

  if (uTriplanar == 1 && color.a < 0.25)
  {
    vec3 mouth_col = mix(vec3(0.07, 0.01, 0.02), vec3(0.40, 0.10, 0.12), smoothstep(2.0, 8.0, hz));
    albedo.rgb *= mix(1.0, 0.6, nring);
    albedo.rgb = mix(albedo.rgb, mouth_col, mouth);
    albedo.rgb = mix(albedo.rgb, vec3(0.02, 0.01, 0.01), nostril);
  }

  vec3 lit = albedo.rgb * light + uSpecular * spec * uKeyColor * aod;

  lit += mouth * uFireColor * 0.12;                      // the lining glows a little while breathing fire

  // n faces the viewer here, so a key light behind the sheet gives dot(n, Lk) < 0
  lit += albedo.rgb * vec3(1.0, 0.55, 0.30) * uKeyColor * uTranslucency * max(-dot(n, Lk), 0.0);  
  
  if (uTriplanar == 1)                           // cool rim glow, stronger on upward-facing edges
    lit += uRim * 0.6 * pow(1.0 - clamp(dot(n, V), 0.0, 1.0), 3.0)
         * (0.35 + 0.65 * (0.5 + 0.5 * n.y));
  float f = clamp((FOG_END - depth) / (FOG_END - FOG_START), 0.0, 1.0);

  // fog colour = what the sky shows in this direction (horizon + sun glow), so distant ground melts into the sky
  float sd = max(dot(normalize(worldPos - uEyePos), normalize(uSunDir)), 0.0);
  vec3 fogc = uFogColor + uSunGlow * (0.45 * pow(sd, 6.0) + 0.8 * pow(sd, 60.0) + 2.0 * pow(sd, 1500.0));
  frag_color = vec4(mix(fogc, lit, f), albedo.a);
}