#include "body.hpp"
#include "spine.hpp"
#include "glm/glm.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>
#include <cassert>
#include <functional>
#include <utility>
#include "glm/gtc/type_ptr.hpp"
#include "leg.hpp"
#include "textures.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

extern GLuint vPosition, vColor, vNormal, texCoord, vBoneIdx, vBoneWgt;
extern GLuint uModelViewProjectMatrix, uNormalMatrix, uModelMatrix, uUseTexture,  uSkinned, uTriplanar;
extern glm::mat4 view_matrix, projection_matrix;
extern GLuint shaderProgram;

namespace drg
{
  namespace
  {
    // grid is sampled finer than this, so thinner radii would shred
    const float MIN_RADIUS = 0.5f;

    struct Bone { glm::vec3 a, b; float ra, rb; float sx = 1.0f, sy = 1.0f; float rmin = MIN_RADIUS; };

    // polynomial smooth minimum: blend width k, largest bulge k/4. Unused in R1 (see notes), used from R3.
    float smin(float a, float b, float k)
    {
      float h = std::max(k - std::fabs(a - b), 0.0f) / k;
      return std::min(a, b) - h * h * k * 0.25f;
    }

    // smooth maximum: used to subtract shapes with a rounded rim
    float smax(float a, float b, float k) { return -smin(-a, -b, k); }    

    float bone_dist(const glm::vec3& p, const Bone& bn)
    {
      glm::vec3 ab = bn.b - bn.a;
      float t = glm::clamp(glm::dot(p - bn.a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
      float r = std::max(glm::mix(bn.ra, bn.rb, t), bn.rmin);
      glm::vec3 e = p - (bn.a + ab * t);
      e.x /= bn.sx;  e.y /= bn.sy;                       // elliptical section
      return (glm::length(e) - r) * std::min(bn.sx, bn.sy);   // min scale keeps |grad| <= 1
    }

    // rest-pose bones in the pelvis frame
    std::vector<Bone> rest_bones()
    {
      using namespace spine_params;
      std::vector<Bone> bones;
      auto seg = [&](float z0, float z1, float r0, float r1)
      {
        bones.push_back(Bone{glm::vec3(0.0f, 0.0f, z0), glm::vec3(0.0f, 0.0f, z1), r0, r1});
      };

      seg(0.0f, TORSO_LEN, PELVIS_R0, PELVIS_R1);                 // pelvis
      seg(TORSO_LEN, 2.0f * TORSO_LEN, PELVIS_R1, CHEST_R1);      // chest

      float neck0 = 2.0f * TORSO_LEN;
      for (int k = 0; k < NECK_COUNT; ++k)
        seg(neck0 + k * NECK_LEN, neck0 + (k + 1) * NECK_LEN,
            glm::mix(CHEST_R1, NECK_R1, (float)k / NECK_COUNT),
            glm::mix(CHEST_R1, NECK_R1, (float)(k + 1) / NECK_COUNT));

      for (int k = 0; k < TAIL_COUNT; ++k)
        seg(-k * TAIL_LEN, -(k + 1) * TAIL_LEN,
            glm::mix(PELVIS_R0, TAIL_R1, (float)k / TAIL_COUNT),
            glm::mix(PELVIS_R0, TAIL_R1, (float)(k + 1) / TAIL_COUNT));

      // head bone: used ONLY for skin weights (the SDF skips it, see head_sdf)
      float tip = neck0 + NECK_COUNT * NECK_LEN;
      bones.push_back(Bone{glm::vec3(0.0f, 0.2f, tip), glm::vec3(0.0f, 0.2f, tip + 8.5f), 1.0f, 1.0f});
      return bones;
    }

    float head_z() { return 2.0f * spine_params::TORSO_LEN + spine_params::NECK_COUNT * spine_params::NECK_LEN; }

    // upper head in the pelvis frame: skull + snout (min, collinear), brows and cheeks (smin)
    float head_sdf(const glm::vec3& p)
    {
      const float z0 = head_z();
      glm::vec3 q(std::fabs(p.x), p.y, p.z);              // mirror: features are written for +X
      auto cap = [&](const glm::vec3& pt, const glm::vec3& a, const glm::vec3& b,
                     float ra, float rb, float sx, float sy)
      {
        return bone_dist(pt, Bone{a, b, ra, rb, sx, sy});
      };

      float skull = cap(p, glm::vec3(0.0f, 0.2f, z0), glm::vec3(0.0f, 0.2f, z0 + 3.5f), 1.8f, 1.5f, 1.0f, 0.8f);
      float snout = cap(p, glm::vec3(0.0f, 0.3f, z0 + 3.5f), glm::vec3(0.0f, 0.1f, z0 + 8.5f), 1.5f, 0.85f, 0.9f, 0.6f);
      float d = std::min(skull, snout);

      // eye sockets: carve a sphere slightly bigger than the eyeball (r 0.55) at the eye centre
      const glm::vec3 eye_c(1.15f, 0.5f, z0 + 2.3f);
      d = smax(d, -(glm::length(q - eye_c) - 0.62f), 0.25f);      

      float brow  = cap(q, glm::vec3(0.7f, 1.45f, z0 + 1.4f), glm::vec3(1.4f, 1.2f, z0 + 3.5f), 0.5f, 0.4f, 1.0f, 1.0f);
      float cheek = cap(q, glm::vec3(1.1f, -0.3f, z0 + 0.6f), glm::vec3(1.0f, -0.2f, z0 + 2.6f), 0.7f, 0.5f, 1.0f, 1.0f);
      d = smin(d, brow, 0.6f);
      d = smin(d, cheek, 0.6f);
      return d;
    }

    // lower jaw: its own surface, bound rigidly to the jaw node
    float jaw_sdf(const glm::vec3& p)
    {
      const float z0 = head_z();
      return bone_dist(p, Bone{glm::vec3(0.0f, -0.9f, z0 + 0.6f), glm::vec3(0.0f, -0.85f, z0 + 7.3f),
                               0.95f, 0.6f, 0.85f, 0.55f});
    }

    // horn: swept-back curved chain of 3 tapered capsules, mirrored with |x|, with rings along its length
    float horn_sdf(const glm::vec3& p)
    {
      const float z0 = head_z();
      glm::vec3 q(std::fabs(p.x), p.y, p.z);
      const glm::vec3 P[4] = { glm::vec3(0.9f, 1.2f, z0 + 0.9f), glm::vec3(1.5f, 2.4f, z0 - 0.8f),
                               glm::vec3(2.1f, 3.0f, z0 - 3.2f), glm::vec3(2.5f, 2.9f, z0 - 5.6f) };
      const float R[4] = { 0.45f, 0.36f, 0.24f, 0.12f };
      const float RIDGE_LEN = 0.8f, RIDGE_AMP = 0.2f;

      float best = 1e9f, s_best = 0.0f, r_best = R[0], s0 = 0.0f;
      for (int i = 0; i < 3; ++i)
        {
          float d = bone_dist(q, Bone{P[i], P[i + 1], R[i], R[i + 1], 1.0f, 1.0f, 0.1f});
          glm::vec3 ab = P[i + 1] - P[i];
          float len = glm::length(ab);
          if (d < best)
            {
              float t = glm::clamp(glm::dot(q - P[i], ab) / glm::dot(ab, ab), 0.0f, 1.0f);
              best = d;
              s_best = s0 + t * len;                       // arc length along the horn
              r_best = glm::mix(R[i], R[i + 1], t);
            }
          s0 += len;
        }
      float fade = glm::smoothstep(0.4f, 1.2f, s_best);    // smooth where the horn leaves the skull
      return best + RIDGE_AMP * r_best * fade * std::sin(6.2831853f * s_best / RIDGE_LEN);
    }

    glm::vec3 pitched(float deg)       // where Rx(deg) sends +Z
    {
      float r = glm::radians(deg);
      return glm::vec3(0.0f, -std::sin(r), std::cos(r));
    }

    // the +X leg of a pair in the pelvis frame: thigh, shin, metatarsus (the -X leg is the mirror image).
    // origin = the parent frame's origin in the pelvis frame (zero for the hind legs, the chest for the forelegs)
    std::vector<Bone> bones_of(const LegDims& d, const glm::vec3& origin)
    {
      const float a1 = d.thigh_rest, a2 = a1 + d.shin_rest, a3 = a2 + d.meta_rest;
      glm::vec3 hip = origin + d.hip_pos;
      glm::vec3 knee = hip + d.thigh_len * pitched(a1);
      glm::vec3 ankle = knee + d.shin_len * pitched(a2);
      glm::vec3 toe = ankle + d.meta_len * pitched(a3);
      return { Bone{hip, knee, d.thigh_r0, d.thigh_r1}, Bone{knee, ankle, d.shin_r0, d.shin_r1},
               Bone{ankle, toe, d.meta_r0, d.meta_r1} };
    }

    std::vector<Bone> leg_bones()  { return bones_of(hind_dims(), glm::vec3(0.0f)); }
    std::vector<Bone> fore_bones() { return bones_of(fore_dims(), glm::vec3(0.0f, 0.0f, spine_params::TORSO_LEN)); }

    float limb_sdf(const glm::vec3& p, const std::vector<Bone>& b)
    {
      glm::vec3 q(std::fabs(p.x), p.y, p.z);                       // mirror
      float d = bone_dist(q, b[0]);
      d = smin(d, bone_dist(q, b[1]), 0.8f);                       // knee bulge
      return smin(d, bone_dist(q, b[2]), 0.8f);                    // ankle bulge
    }

    float leg_sdf(const glm::vec3& p)  { static const std::vector<Bone> b = leg_bones();  return limb_sdf(p, b); }
    float fore_sdf(const glm::vec3& p) { static const std::vector<Bone> b = fore_bones(); return limb_sdf(p, b); }

    // three fanned toes per foot, both feet (|x|); fine radii, so extracted on its own fine grid
    float toes_dist(const glm::vec3& p, const std::vector<Bone>& lb, const LegDims& dm)
    {
      using namespace leg_params;                                  // TOE_COUNT, TOE_FAN
      glm::vec3 q(std::fabs(p.x), p.y, p.z);
      const glm::vec3 base = lb[2].b;
      const float a4 = glm::radians(dm.thigh_rest + dm.shin_rest + dm.meta_rest + dm.toe_rest);
      float d = 1e9f;
      for (int t = 0; t < TOE_COUNT; ++t)
        {
          float phi = glm::radians((t - (TOE_COUNT - 1) * 0.5f) * TOE_FAN);
          // Rx(a4) * Ry(phi) * z, the same order leg.cpp uses
          glm::vec3 dir(std::sin(phi), -std::sin(a4) * std::cos(phi), std::cos(a4) * std::cos(phi));
          d = std::min(d, bone_dist(q, Bone{base, base + dm.toe_len * dir, dm.toe_r0, dm.toe_r1, 1.0f, 1.0f, 0.1f}));
        }
      return d;
    }

    float toe_sdf(const glm::vec3& p)
    {
      static const std::vector<Bone> lb = leg_bones();
      static const LegDims dm = hind_dims();
      return toes_dist(p, lb, dm);
    }

    float fore_toe_sdf(const glm::vec3& p)
    {
      static const std::vector<Bone> lb = fore_bones();
      static const LegDims dm = fore_dims();
      return toes_dist(p, lb, dm);
    }

    const float SPIKE_TILT = 40.0f;       // degrees back from vertical
    const float SPIKE_GAP  = 3.0f;        // spacing along the spine

    // index of the spine bone whose z-range holds z, and the body radius there (head bone excluded)
    int spine_bone_at(float z, const std::vector<Bone>& bones, float& r)
    {
      for (int i = 0; i + 1 < (int)bones.size(); ++i)
        {
          float lo = std::min(bones[i].a.z, bones[i].b.z), hi = std::max(bones[i].a.z, bones[i].b.z);
          if (z < lo || z > hi) continue;
          float t = (z - bones[i].a.z) / (bones[i].b.z - bones[i].a.z);
          r = std::max(glm::mix(bones[i].ra, bones[i].rb, t), MIN_RADIUS);
          return i;
        }
      return -1;
    }
    
    // flight-muscle mass on the chest, around the wing root (chest frame z = WING_ROOT_Z; pelvis frame z = TORSO_LEN + that)
    float shoulder_sdf(const glm::vec3& p)
    {
      glm::vec3 q(std::fabs(p.x), p.y, p.z);
      const float z = spine_params::TORSO_LEN + WING_ROOT_Z;
      return bone_dist(q, Bone{glm::vec3(1.8f, 1.2f, z - 2.5f), glm::vec3(4.3f, 2.3f, z + 1.5f), 2.4f, 1.9f, 1.0f, 0.9f});
    }

    // the spine bones joined by min, plus the head (the last bone is the head's skinning bone only)
    float body_sdf(const glm::vec3& p, const std::vector<Bone>& bones, bool fore)
    {
      float d = head_sdf(p);
      for (std::size_t i = 0; i + 1 < bones.size(); ++i)
        d = std::min(d, bone_dist(p, bones[i]));
      d = smin(d, shoulder_sdf(p), 1.5f);                          // flight muscles
      d = smin(d, leg_sdf(p), 1.0f);                               // haunches grow out of the pelvis
      if (fore) d = smin(d, fore_sdf(p), 1.0f);                    // forelegs grow out of the chest
      return d;
    }
  }

  using Field = std::function<float(const glm::vec3&)>;

  static Mesh extract_mesh(const Field& sdf, const glm::vec3& lo, const glm::vec3& hi, float h)
  {
    int n[3], c[3];                                   // samples and cells per axis
    for (int i = 0; i < 3; ++i)
      {
        n[i] = (int)std::ceil((hi[i] - lo[i]) / h) + 1;
        c[i] = n[i] - 1;
      }
    auto sidx = [&](int i, int j, int k) { return (k * n[1] + j) * n[0] + i; };
    auto cidx = [&](int i, int j, int k) { return (k * c[1] + j) * c[0] + i; };

    // 1. sample the field
    std::vector<float> d((std::size_t)n[0] * n[1] * n[2]);
    for (int k = 0; k < n[2]; ++k)
      for (int j = 0; j < n[1]; ++j)
        for (int i = 0; i < n[0]; ++i)
          d[sidx(i, j, k)] = sdf(lo + h * glm::vec3(i, j, k));

    // 2. one vertex in every cell the surface crosses
    std::vector<int> cell_vertex((std::size_t)c[0] * c[1] * c[2], -1);
    std::vector<glm::vec3> verts;
    for (int k = 0; k < c[2]; ++k)
      for (int j = 0; j < c[1]; ++j)
        for (int i = 0; i < c[0]; ++i)
          {
            float v[8];
            int mask = 0;
            for (int m = 0; m < 8; ++m)
              {
                v[m] = d[sidx(i + (m & 1), j + ((m >> 1) & 1), k + ((m >> 2) & 1))];
                if (v[m] < 0.0f) mask |= 1 << m;
              }
            if (mask == 0 || mask == 255) continue;

            glm::vec3 sum(0.0f);
            int cnt = 0;
            for (int m = 0; m < 8; ++m)
              for (int b = 0; b < 3; ++b)
                {
                  if ((m >> b) & 1) continue;
                  int m2 = m | (1 << b);                       // the edge m -> m2 runs along axis b
                  if ((v[m] < 0.0f) == (v[m2] < 0.0f)) continue;
                  float t = v[m] / (v[m] - v[m2]);
                  glm::vec3 p0((float)(m & 1),  (float)((m >> 1) & 1),  (float)((m >> 2) & 1));
                  glm::vec3 p1((float)(m2 & 1), (float)((m2 >> 1) & 1), (float)((m2 >> 2) & 1));
                  sum += glm::mix(p0, p1, t);
                  ++cnt;
                }
            cell_vertex[cidx(i, j, k)] = (int)verts.size();
            verts.push_back(lo + h * (glm::vec3(i, j, k) + sum / (float)cnt));
          }

    // 3. smooth normals from the gradient of the field
    std::vector<glm::vec3> norms(verts.size());
    const float e = 0.5f * h;
    for (std::size_t i = 0; i < verts.size(); ++i)
      {
        const glm::vec3& p = verts[i];
        glm::vec3 g(sdf(p + glm::vec3(e, 0, 0)) - sdf(p - glm::vec3(e, 0, 0)),
                    sdf(p + glm::vec3(0, e, 0)) - sdf(p - glm::vec3(0, e, 0)),
                    sdf(p + glm::vec3(0, 0, e)) - sdf(p - glm::vec3(0, 0, e)));
        float len = glm::length(g);
        norms[i] = (len > 1e-8f) ? g / len : glm::vec3(0.0f, 1.0f, 0.0f);
      }

    // 4. a quad around every grid edge that changes sign
    Mesh mesh;
    auto emit = [&](int q) {
      mesh.positions.push_back(glm::vec4(verts[q], 1.0f));
      mesh.colors.push_back(glm::vec4(1.0f));
      mesh.normals.push_back(glm::vec4(norms[q], 0.0f));
      mesh.texcoords.push_back(glm::vec2(0.0f));
    };

    const int ob[4] = {-1, 0, 0, -1}, oc[4] = {-1, -1, 0, 0};     // (b-,c-) (b+,c-) (b+,c+) (b-,c+)
    for (int a = 0; a < 3; ++a)
      {
        int b = (a + 1) % 3, cc = (a + 2) % 3;                    // b x c = a, so the order above is CCW from +a
        for (int k = 0; k < n[2]; ++k)
          for (int j = 0; j < n[1]; ++j)
            for (int i = 0; i < n[0]; ++i)
              {
                int s[3] = {i, j, k};
                if (s[a] >= n[a] - 1) continue;
                if (s[b] < 1 || s[b] > n[b] - 2 || s[cc] < 1 || s[cc] > n[cc] - 2) continue;

                int s2[3] = {i, j, k};
                s2[a] += 1;
                bool in0 = d[sidx(s[0], s[1], s[2])] < 0.0f;
                bool in1 = d[sidx(s2[0], s2[1], s2[2])] < 0.0f;
                if (in0 == in1) continue;

                int q[4];
                for (int t = 0; t < 4; ++t)
                  {
                    int p[3] = {s[0], s[1], s[2]};
                    p[b] += ob[t];
                    p[cc] += oc[t];
                    q[t] = cell_vertex[cidx(p[0], p[1], p[2])];
                  }
                if (!in0) std::swap(q[1], q[3]);                  // outside -> inside along +a: reverse
                emit(q[0]); emit(q[1]); emit(q[2]);
                emit(q[0]); emit(q[2]); emit(q[3]);
              }
      }

    return mesh;
  }

  // texcoord.y = ambient occlusion (1 = open) for the first 'count' vertices: how much of the field's
  // surface lies within a few steps along the normal. s corrects fields whose gradient is below 1.
  static void bake_ao(Mesh& m, std::size_t count, const Field& sdf)
  {
    const int STEPS = 5;
    const float H0 = 0.4f, K = 1.6f;
    for (std::size_t v = 0; v < count; ++v)
      {
        glm::vec3 p(m.positions[v]), n(m.normals[v]);
        float s = glm::clamp((sdf(p + 0.1f * n) - sdf(p)) / 0.1f, 0.3f, 1.0f);
        float occ = 0.0f, w = 0.5f;
        for (int i = 1; i <= STEPS; ++i)
          {
            float h = H0 * i;
            occ += w * std::max(0.0f, h - sdf(p + h * n) / s);
            w *= 0.5f;
          }
        m.texcoords[v].y = glm::clamp(1.0f - K * occ, 0.0f, 1.0f);
      }
  }

  Mesh build_body_mesh(float h, bool fore)
  {
    const std::vector<Bone> bones = rest_bones();
    return extract_mesh([&](const glm::vec3& p) { return body_sdf(p, bones, fore); },
                        glm::vec3(-10.0f, -20.0f, -54.0f), glm::vec3(10.0f, 9.0f, 64.0f), h);
  }

  Mesh build_jaw_mesh(float h)
  {
    const float z0 = head_z();
    return extract_mesh(jaw_sdf, glm::vec3(-4.0f, -4.0f, z0 - 1.0f), glm::vec3(4.0f, 2.0f, z0 + 10.0f), h);
  }  

  Mesh build_horn_mesh(float h)
  {
    const float z0 = head_z();
    Mesh m = extract_mesh(horn_sdf, glm::vec3(-3.5f, 0.0f, z0 - 7.0f), glm::vec3(3.5f, 4.5f, z0 + 3.0f), h);
    const glm::vec4 cream(0.90f, 0.88f, 0.75f, 1.0f);
    for (std::size_t i = 0; i < m.size(); ++i) m.colors[i] = cream;
    return m;
  }  

  Mesh build_toe_mesh(float h)
  {
    Mesh m = extract_mesh(toe_sdf, glm::vec3(-9.5f, -19.5f, 7.0f), glm::vec3(9.5f, -14.5f, 16.0f), h);
    const glm::vec4 cream(0.85f, 0.80f, 0.60f, 1.0f);              // TOE_COLOR in leg.cpp
    for (std::size_t i = 0; i < m.size(); ++i) m.colors[i] = cream;
    return m;
  }

  Mesh build_fore_toe_mesh(float h)
  {
    Mesh m = extract_mesh(fore_toe_sdf, glm::vec3(-9.5f, -19.5f, 17.0f), glm::vec3(9.5f, -15.0f, 28.0f), h);
    const glm::vec4 cream(0.85f, 0.80f, 0.60f, 1.0f);              // same as the hind toes (class 0.5 ignores it anyway)
    for (std::size_t i = 0; i < m.size(); ++i) m.colors[i] = cream;
    return m;
  }

  Mesh build_spike_mesh(std::vector<int>& bone_of, float h)
  {
    const std::vector<Bone> bones = rest_bones();
    const float tilt = glm::radians(SPIKE_TILT);
    const glm::vec3 dir(0.0f, std::cos(tilt), -std::sin(tilt));
    const glm::vec4 col(0.80f, 0.74f, 0.58f, 1.0f);
    const float m = 0.3f;                                          // box margin

    Mesh all;
    bone_of.clear();
    for (float z = 47.0f; z >= -46.0f; z -= SPIKE_GAP)
      {
        float r = 0.0f;
        int bi = spine_bone_at(z, bones, r);
        if (bi < 0) continue;

        float L  = glm::clamp(0.55f * r + 0.6f, 0.9f, 3.2f);
        float rb = 0.18f * L + 0.25f;
        glm::vec3 base(0.0f, r - 0.35f, z), tip = base + L * dir;  // base sunk into the body
        Bone sp{base, tip, rb, 0.1f, 1.0f, 1.0f, 0.1f};

        Mesh one = extract_mesh([&](const glm::vec3& p) { return bone_dist(p, sp); },
                                glm::vec3(-rb - m, base.y - rb - m, tip.z - m),
                                glm::vec3( rb + m, tip.y + m,       base.z + rb + m), h);
        for (std::size_t i = 0; i < one.size(); ++i) one.colors[i] = col;
        all.append(one);
        bone_of.insert(bone_of.end(), one.size(), bi);
      }
    return all;
  }

  // flat tapered blade: base -> base + L u. v = width axis (world up made perpendicular to u), w = thin axis
  struct Blade { glm::vec3 base, u, v, w; float L, hw, ht; };

  static Blade make_blade(const glm::vec3& base, const glm::vec3& dir, float L, float hw, float ht)
  {
    Blade b;
    b.base = base;
    b.u = glm::normalize(dir);
    const glm::vec3 up(0.0f, 1.0f, 0.0f);
    b.v = glm::normalize(up - b.u * glm::dot(up, b.u));
    b.w = glm::cross(b.u, b.v);
    b.L = L; b.hw = hw; b.ht = ht;
    return b;
  }

  static float blade_dist(const glm::vec3& p, const Blade& b)
  {
    glm::vec3 r = p - b.base;
    float ax = glm::dot(r, b.u);
    float t = glm::clamp(ax, 0.0f, b.L);
    float f = t / b.L;
    float hw = b.hw * (1.0f - f) + 0.06f;
    float ht = b.ht * (1.0f - 0.6f * f) + 0.05f;
    glm::vec3 q = r - b.u * t;
    float d = glm::length(glm::vec2(glm::dot(q, b.v) / hw, glm::dot(q, b.w) / ht)) - 1.0f;
    return std::max(d * std::min(hw, ht), std::abs(ax - 0.5f * b.L) - 0.5f * b.L);   // signed: flat end caps at base and tip
  }

  Mesh build_frill_mesh(const WingRig& rig, std::vector<int>& bone_of, float h, int fore_toes)
  {
    const std::vector<Bone> bones = rest_bones();
    const float z0 = head_z();
    const int HEAD = (int)bones.size() - 1, JAW = (int)bones.size();

    Mesh all;
    bone_of.clear();
    auto add = [&](int bi, const Blade& b)
    {
      glm::vec3 tip = b.base + b.L * b.u;
      float pad = std::max(b.hw, b.ht) + 0.3f;
      Mesh one = extract_mesh([&](const glm::vec3& p) { return blade_dist(p, b); },
                              glm::min(b.base, tip) - glm::vec3(pad), glm::max(b.base, tip) + glm::vec3(pad), h);
      all.append(one);
      bone_of.insert(bone_of.end(), one.size(), bi);
    };

    struct Spec { glm::vec3 base, dir; float L, hw; };
    const Spec cheek[3] = {
      { glm::vec3(0.9f, -0.4f, z0 + 1.2f), glm::vec3(0.55f, -0.15f, -0.8f), 4.5f, 0.9f },
      { glm::vec3(0.9f, -0.3f, z0 + 0.4f), glm::vec3(0.60f, -0.05f, -0.8f), 3.6f, 0.8f },
      { glm::vec3(0.9f, -0.2f, z0 - 0.3f), glm::vec3(0.60f,  0.10f, -0.8f), 2.6f, 0.6f } };
    const Spec jaw[3] = {
      { glm::vec3(0.6f, -0.9f, z0 + 3.0f), glm::vec3(0.45f, -0.30f, -0.84f), 3.5f, 0.6f },
      { glm::vec3(0.6f, -0.9f, z0 + 2.0f), glm::vec3(0.45f, -0.30f, -0.84f), 2.8f, 0.5f },
      { glm::vec3(0.6f, -0.9f, z0 + 1.0f), glm::vec3(0.45f, -0.30f, -0.84f), 2.0f, 0.4f } };

    for (int side = -1; side <= 1; side += 2)
      for (int i = 0; i < 3; ++i)
        {
          const Spec& c = cheek[i];
          add(HEAD, make_blade(glm::vec3(side * c.base.x, c.base.y, c.base.z),
                               glm::vec3(side * c.dir.x, c.dir.y, c.dir.z), c.L, c.hw, 0.14f));
          const Spec& j = jaw[i];
          add(JAW, make_blade(glm::vec3(side * j.base.x, j.base.y, j.base.z),
                              glm::vec3(side * j.dir.x, j.dir.y, j.dir.z), j.L, j.hw, 0.12f));
        }

    // neck mane: sagittal blades on the dorsal midline, each bound to the neck bone under it
    const float tilt = glm::radians(55.0f);
    const glm::vec3 dir(0.0f, std::cos(tilt), -std::sin(tilt));
    for (float z = 47.0f; z >= 26.0f; z -= 2.4f)
      {
        float r = 0.0f;
        int bi = spine_bone_at(z, bones, r);
        if (bi < 0) continue;
        float L = 2.4f + 0.6f * r;
        add(bi, make_blade(glm::vec3(0.0f, r - 0.5f, z), dir, L, 0.28f * L, 0.13f));
      }

    auto push = [&](const Mesh& one, int bi)
    {
      all.append(one);
      bone_of.insert(bone_of.end(), one.size(), bi);
    };

    // tail spade: a flat leaf at the tail tip, rigid on the last tail bone
    {
      const float Z0 = -45.0f, L = 6.0f, W = 1.8f, HT = 0.16f;
      auto spade = [&](const glm::vec3& p)
      {
        float ax = Z0 - p.z;                                       // distance along the blade (the tail runs toward -z)
        float t = glm::clamp(ax, 0.0f, L), f = t / L;
        float hw = 0.06f + W * std::sin(3.14159265f * std::pow(f, 0.7f));
        float d = (glm::length(glm::vec2(p.x / hw, p.y / HT)) - 1.0f) * std::min(hw, HT);
        return std::max(d, std::abs(ax - 0.5f * L) - 0.5f * L);
      };
      push(extract_mesh(spade, glm::vec3(-W - 0.5f, -0.8f, Z0 - L - 0.4f), glm::vec3(W + 0.5f, 0.8f, Z0 + 0.4f), h),
           (int)bones.size() - 2);                                 // the last tail bone (node 14)
    }

    // toe claws: two curved capsules continuing each toe, rigid on the toes node (node = +X foot, node + 1 = -X foot)
    auto toe_claws = [&](const std::vector<Bone>& lb, const LegDims& dm, int node)
    {
      using namespace leg_params;                                  // TOE_COUNT, TOE_FAN
      const float a4 = glm::radians(dm.thigh_rest + dm.shin_rest + dm.meta_rest + dm.toe_rest);
      const glm::vec3 down(0.0f, -1.0f, 0.0f);
      for (int side = -1; side <= 1; side += 2)
        {
          const glm::vec3 base(side * lb[2].b.x, lb[2].b.y, lb[2].b.z);
          for (int t = 0; t < TOE_COUNT; ++t)
            {
              float phi = glm::radians((t - (TOE_COUNT - 1) * 0.5f) * TOE_FAN);
              glm::vec3 d(side * std::sin(phi), -std::sin(a4) * std::cos(phi), std::cos(a4) * std::cos(phi));
              glm::vec3 tip = base + dm.toe_len * d;
              glm::vec3 d1 = glm::normalize(d + 0.35f * down), d2 = glm::normalize(d + 1.1f * down);
              glm::vec3 P0 = tip - 0.4f * d, P1 = P0 + 1.2f * d1, P2 = P1 + 1.0f * d2;
              Bone c1{P0, P1, 0.22f, 0.17f, 1.0f, 1.0f, 0.07f}, c2{P1, P2, 0.17f, 0.07f, 1.0f, 1.0f, 0.07f};
              push(extract_mesh([&](const glm::vec3& p) { return std::min(bone_dist(p, c1), bone_dist(p, c2)); },
                                glm::min(glm::min(P0, P1), P2) - glm::vec3(0.5f),
                                glm::max(glm::max(P0, P1), P2) + glm::vec3(0.5f), 0.04f),
                   side > 0 ? node : node + 1);
            }
        }
    };
    toe_claws(leg_bones(), hind_dims(), (int)bones.size() + 7);    // hind toes: node 23 (+X), 24 (-X)
    if (fore_toes >= 0) toe_claws(fore_bones(), fore_dims(), fore_toes);

    // wing thumb claws: two curved capsules at each wrist, rigid on the wrist node (WING0 + 2 + 11 s)
    {
      const int WRIST0 = (int)bones.size() + 9 + 2;
      const glm::vec3 down(0.0f, -1.0f, 0.0f);
      for (int s = 0; s < 2; ++s)
        {
          const Wing& w = rig.wings[s];
          glm::vec3 O(w.arm.joints[2]->get_world_matrix()[3]);
          glm::vec3 f = glm::normalize(glm::vec3(0.25f * w.side, 0.15f, 1.0f));
          glm::vec3 d2 = glm::normalize(f + 1.0f * down);
          glm::vec3 P0 = O + glm::vec3(0.0f, 0.35f, 0.45f), P1 = P0 + 1.5f * f, P2 = P1 + 1.7f * d2;
          Bone c1{P0, P1, 0.50f, 0.38f, 1.0f, 1.0f, 0.07f}, c2{P1, P2, 0.38f, 0.07f, 1.0f, 1.0f, 0.07f};
          push(extract_mesh([&](const glm::vec3& p) { return std::min(bone_dist(p, c1), bone_dist(p, c2)); },
                            glm::min(glm::min(P0, P1), P2) - glm::vec3(0.6f),
                            glm::max(glm::max(P0, P1), P2) + glm::vec3(0.6f), 0.04f),
               WRIST0 + 11 * s);
        }
    }

    return all;
  }

  Mesh build_teeth_mesh(std::vector<int>& bone_of, float h)
  {
    const std::vector<Bone> bones = rest_bones();
    const float z0 = head_z();
    const int HEAD = (int)bones.size() - 1, JAW = (int)bones.size();
    const glm::vec4 ivory(0.93f, 0.90f, 0.80f, 1.0f);

    Mesh all;
    bone_of.clear();
    auto add = [&](int bi, const glm::vec3& base, const glm::vec3& dir, float L, float rb)
    {
      glm::vec3 tip = base + L * glm::normalize(dir);
      Bone t{base, tip, rb, 0.05f, 1.0f, 1.0f, 0.05f};
      float pad = rb + 0.2f;
      Mesh one = extract_mesh([&](const glm::vec3& p) { return bone_dist(p, t); },
                              glm::min(base, tip) - glm::vec3(pad), glm::max(base, tip) + glm::vec3(pad), h);
      for (std::size_t i = 0; i < one.size(); ++i) one.colors[i] = ivory;
      all.append(one);
      bone_of.insert(bone_of.end(), one.size(), bi);
    };

    const float zu[5] = { 4.0f, 5.0f, 6.0f, 7.0f, 8.0f }, Lu[5] = { 0.5f, 0.7f, 1.0f, 0.7f, 0.45f };
    const float zl[3] = { 4.5f, 5.5f, 6.5f },             Ll[3] = { 0.45f, 0.6f, 0.45f };

    for (int side = -1; side <= 1; side += 2)
      {
        for (int i = 0; i < 5; ++i)                      // upper row: hangs from the underside of the snout
          {
            float z = z0 + zu[i], t = (z - (z0 + 3.5f)) / 5.0f;
            float cy = 0.3f - 0.2f * t, r = 1.5f - 0.65f * t;
            add(HEAD, glm::vec3(side * 0.63f * r, cy - 0.43f * r + 0.12f, z),
                glm::vec3(-side * 0.05f, -1.0f, -0.15f), Lu[i], 0.16f);
          }
        for (int i = 0; i < 3; ++i)                      // lower row: rises from the top of the jaw
          {
            float z = z0 + zl[i], t = (z - (z0 + 0.6f)) / 6.7f;
            float cy = -0.9f + 0.05f * t, r = 0.95f - 0.35f * t;
            add(JAW, glm::vec3(side * 0.595f * r, cy + 0.393f * r - 0.12f, z),
                glm::vec3(-side * 0.05f, 1.0f, 0.10f), Ll[i], 0.14f);
          }
      }
    return all;
  }

  Mesh build_wing_mesh(const WingRig& rig, std::vector<int>& bone_of, float h)
  {
    auto O = [](const HNode* n) { return glm::vec3(n->get_world_matrix()[3]); };
    auto Z = [](const HNode* n) { return glm::normalize(glm::vec3(n->get_world_matrix()[2])); };
    const glm::vec4 arm_col(0.40f, 0.28f, 0.45f, 1.0f), fin_col(0.34f, 0.22f, 0.40f, 1.0f);
    const float m = 0.3f;                                          // box margin

    Mesh all;
    bone_of.clear();
    auto add = [&](int bi, const glm::vec3& a, const glm::vec3& b, float ra, float rb,
                   const glm::vec4& col, float strength)
    {
      Bone bn{a, b, ra, rb, 1.0f, 1.0f, 0.08f};
      float pad = std::max(ra, rb) + m;
      Mesh one = extract_mesh([&](const glm::vec3& p) { return bone_dist(p, bn); },
                              glm::min(a, b) - glm::vec3(pad), glm::max(a, b) + glm::vec3(pad), h);
      for (std::size_t i = 0; i < one.size(); ++i)
        {
          one.colors[i] = col;
          one.texcoords[i] = glm::vec2(strength, 0.0f);            // scale strength (see R4a)
        }
      all.append(one);
      bone_of.insert(bone_of.end(), one.size(), bi);
    };

    for (int s = 0; s < 2; ++s)
      {
        const Wing& w = rig.wings[s];
        const int base = 11 * s;
        const HNode *sh = w.arm.joints[0], *el = w.arm.joints[1], *wr = w.arm.joints[2];
        add(base + 0, O(sh), O(el), 1.9f, 1.5f, arm_col, 0.8f);              // upper arm
        add(base + 1, O(el), O(wr), 1.5f, 0.9f, arm_col, 0.8f);              // forearm
        add(base + 2, O(wr), O(w.fingers[0].joints[0]), 0.9f, 0.55f, arm_col, 0.8f);   // palm
        for (int f = 0; f < NUM_FINGERS; ++f)
          {
            const HNode *a = w.fingers[f].joints[0], *b = w.fingers[f].joints[1];
            add(base + 3 + 2 * f, O(a), O(b), 0.55f, 0.35f, fin_col, 0.3f);
            add(base + 4 + 2 * f, O(b), O(b) + Z(b) * w.tip_len[f], 0.35f, 0.12f, fin_col, 0.3f);
          }
      }
    return all;
  }

  namespace
  {
    const float SKIN_TAU = 0.7f;      // blend softness: weight ~ exp(-(d - dmin) / tau)

    // signed distance to the bone's capsule surface (negative inside); comparable between thick and thin bones
    float surf_dist(const glm::vec3& p, const Bone& bn)
    {
      glm::vec3 ab = bn.b - bn.a;
      float t = glm::clamp(glm::dot(p - bn.a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
      return glm::length(p - (bn.a + ab * t)) - glm::mix(bn.ra, bn.rb, t);
    }

    // 4 strongest bones per vertex; weights normalised to sum 1
    void compute_skin_weights(const Mesh& m, const std::vector<Bone>& bones, 
                              const std::vector<int>& node_of, 
                              std::vector<glm::vec4>& idx, std::vector<glm::vec4>& wgt)
    {
      const int nb = (int)bones.size();
      assert(nb >= 4);
      idx.assign(m.size(), glm::vec4(0.0f));
      wgt.assign(m.size(), glm::vec4(0.0f));

      std::vector<float> d(nb);
      std::vector<std::pair<float, int> > cand(nb);
      for (std::size_t v = 0; v < m.size(); ++v)
        {
          glm::vec3 p(m.positions[v]);
          float dmin = 1e9f;
          for (int i = 0; i < nb; ++i)
            {
              d[i] = surf_dist(p, bones[i]);
              dmin = std::min(dmin, d[i]);
            }
          for (int i = 0; i < nb; ++i)
            cand[i] = std::make_pair(std::exp(-(d[i] - dmin) / SKIN_TAU), i);

          std::partial_sort(cand.begin(), cand.begin() + 4, cand.end(),
                            std::greater<std::pair<float, int> >());
          float sum = 0.0f;
          for (int k = 0; k < 4; ++k) sum += cand[k].first;
          for (int k = 0; k < 4; ++k)
            {
              idx[v][k] = (float)node_of[cand[k].second];
              wgt[v][k] = cand[k].first / sum;
            }
        }
    }
  }

  // ---- skin cache: the expensive part of Skin::init (meshes, AO, weights) saved to disk ----
  namespace
  {
    static_assert(sizeof(glm::vec4) == 16 && sizeof(glm::vec2) == 8, "the cache writes raw glm vectors");

    const char* const SKIN_CACHE_FILE = "skin.cache";
    const char SKIN_CACHE_MAGIC[8] = {'D', 'R', 'G', 'S', 'K', 'I', 'N', '1'};
    // changes with every compile of this file, so a cache is only valid for the binary that wrote it
    const char SKIN_CACHE_STAMP[32] = __DATE__ " " __TIME__;
    // positions, colors, normals, bone idx, bone weights (vec4) + texcoords (vec2) = 88 bytes
    const std::size_t BYTES_PER_VERTEX = 5 * sizeof(glm::vec4) + sizeof(glm::vec2);

    struct SkinCacheHeader
    {
      char magic[8];
      char stamp[32];
      float cell;
      std::uint32_t count;      // vertices
    };

    template <class T> void put(std::ofstream& f, const std::vector<T>& v)
    {
      f.write(reinterpret_cast<const char*>(v.data()), (std::streamsize)(v.size() * sizeof(T)));
    }

    template <class T> bool get(std::ifstream& f, std::vector<T>& v, std::size_t n)
    {
      v.resize(n);
      f.read(reinterpret_cast<char*>(v.data()), (std::streamsize)(n * sizeof(T)));
      return (bool)f;
    }

    bool load_skin_cache(const std::string& file, Mesh& m, std::vector<glm::vec4>& idx,
                         std::vector<glm::vec4>& wgt, float cell)
    {
      std::ifstream f(file.c_str(), std::ios::binary);
      if (!f) return false;

      SkinCacheHeader h;
      f.read(reinterpret_cast<char*>(&h), sizeof h);
      if (!f || std::memcmp(h.magic, SKIN_CACHE_MAGIC, 8) != 0
             || std::memcmp(h.stamp, SKIN_CACHE_STAMP, 32) != 0 || h.cell != cell || h.count == 0)
        return false;

      const std::size_t n = h.count;
      f.seekg(0, std::ios::end);
      if ((std::size_t)f.tellg() != sizeof h + n * BYTES_PER_VERTEX) return false;   // truncated or foreign file
      f.seekg((std::streamoff)sizeof h);

      Mesh loaded;
      std::vector<glm::vec4> i2, w2;
      if (!get(f, loaded.positions, n) || !get(f, loaded.colors, n) || !get(f, loaded.normals, n)
          || !get(f, loaded.texcoords, n) || !get(f, i2, n) || !get(f, w2, n))
        return false;

      m = loaded;
      idx = i2;
      wgt = w2;
      return true;
    }

    void save_skin_cache(const std::string& file, const Mesh& m, const std::vector<glm::vec4>& idx,
                         const std::vector<glm::vec4>& wgt, float cell)
    {
      const std::string tmp = file + ".tmp";
      std::ofstream f(tmp.c_str(), std::ios::binary);
      if (!f) { std::cerr << "Skin cache: cannot write " << tmp << std::endl; return; }

      SkinCacheHeader h;
      std::memset(&h, 0, sizeof h);
      std::memcpy(h.magic, SKIN_CACHE_MAGIC, 8);
      std::memcpy(h.stamp, SKIN_CACHE_STAMP, 32);
      h.cell = cell;
      h.count = (std::uint32_t)m.size();
      f.write(reinterpret_cast<const char*>(&h), sizeof h);
      put(f, m.positions); put(f, m.colors); put(f, m.normals); put(f, m.texcoords); put(f, idx); put(f, wgt);
      f.close();

      if (f.fail()) { std::remove(tmp.c_str()); std::cerr << "Skin cache: write failed" << std::endl; return; }
      std::rename(tmp.c_str(), file.c_str());                  // atomic: a crash never leaves a half-written cache
    }
  }

  namespace
  {
    // Node numbers of the skin's bone table (a node number indexes Skin::nodes and the Bones UBO).
    // The wyvern layout comes first; the forelegs are APPENDED, so wyvern numbers never move.
    struct SkinNodes
    {
      int tail_last, head, jaw;
      int leg0;                  // hind legs: +X hip, knee, ankle, then -X hip, knee, ankle
      int toes;                  // +X hind toes; -X is toes + 1
      int wing0;                 // 22 wing nodes; the wrist of side s is wing0 + 2 + 11 s
      int fore_leg0, fore_toes;  // same layout as the hind legs; -1 when there are no forelegs
      int total;
    };

    SkinNodes skin_nodes(bool four_legs)
    {
      using namespace spine_params;
      const int spine = 2 + NECK_COUNT + TAIL_COUNT;      // pelvis, chest, neck, tail: nodes 0..14
      SkinNodes n;
      n.tail_last = spine - 1;                            // 14
      n.head = spine;                                     // 15
      n.jaw  = spine + 1;                                 // 16
      n.leg0 = spine + 2;                                 // 17..22
      n.toes = n.leg0 + 6;                                // 23, 24
      n.wing0 = n.toes + 2;                               // 25..46
      n.total = n.wing0 + 22;                             // 47
      n.fore_leg0 = n.fore_toes = -1;
      if (four_legs)
        {
          n.fore_leg0 = n.total;                          // 47..52
          n.fore_toes = n.total + 6;                      // 53, 54
          n.total += 8;                                   // 55
        }
      return n;
    }
  }

  // Everything slow: builds every sub-mesh, paints, classifies, weights, binds rigid parts, bakes AO.
  // The result (mesh + bone indices + weights) is what the cache stores.
  static void build_skin_arrays(const std::vector<Bone>& bones, const WingRig& wings, const SkinNodes& N, float cell,
                                Mesh& mesh, std::vector<glm::vec4>& idx, std::vector<glm::vec4>& wgt)
  {
    const bool fore = N.fore_leg0 >= 0;
    mesh = build_body_mesh(cell, fore);
    const std::size_t body_count = mesh.size();
    mesh.append(build_jaw_mesh(cell));
    paint_body(mesh, 0.0f, 1.0f);                                  // pelvis frame: z is the body coordinate
    const std::size_t jaw_end = mesh.size();
    mesh.append(build_horn_mesh());                                // appended AFTER painting so these keep their colour
    const std::size_t horn_end = mesh.size();
    mesh.append(build_toe_mesh());
    const std::size_t toe_end = mesh.size();
    std::vector<int> spike_bone;
    mesh.append(build_spike_mesh(spike_bone));
    const std::size_t spike_end = mesh.size();
    std::vector<int> wing_bone;
    mesh.append(build_wing_mesh(wings, wing_bone));
    const std::size_t wing_end = mesh.size();
    std::vector<int> frill_bone;
    mesh.append(build_frill_mesh(wings, frill_bone, 0.08f, N.fore_toes));   // after the wings, so the other ranges do not move
    const std::size_t frill_end = mesh.size();
    std::vector<int> tooth_bone;
    mesh.append(build_teeth_mesh(tooth_bone));
    const std::size_t tooth_end = mesh.size();
    if (fore) mesh.append(build_fore_toe_mesh());                  // appended LAST: the wyvern ranges never move

    // colour classes read by fshader: alpha 0 = body palette, 0.5 = keratin palette, 1 = own colour
    for (std::size_t v = 0; v < mesh.size(); ++v)
      {
        if (v >= tooth_end)      mesh.colors[v].a = 0.5f;          // fore toes: keratin
        else if (v >= frill_end) mesh.colors[v].a = 1.0f;          // teeth: own ivory colour
        else mesh.colors[v].a = (v < jaw_end || (v >= spike_end && v < wing_end)) ? 0.0f : 0.5f;
      }

    // weight bones: the spine bones plus the legs; node_of maps each to its node number
    std::vector<Bone> wbones = bones;
    std::vector<int> node_of;
    for (std::size_t i = 0; i < bones.size(); ++i) node_of.push_back((int)i);
    auto add_legs = [&](const std::vector<Bone>& lb, int first_node)
    {
      for (int s = 0; s < 2; ++s)
        for (int i = 0; i < 3; ++i)
          {
            Bone b = lb[i];
            if (s == 1) { b.a.x = -b.a.x; b.b.x = -b.b.x; }        // -X leg
            wbones.push_back(b);
            node_of.push_back(first_node + 3 * s + i);
          }
    };
    add_legs(leg_bones(), N.leg0);
    if (fore) add_legs(fore_bones(), N.fore_leg0);

    compute_skin_weights(mesh, wbones, node_of, idx, wgt);

    const float JAW = (float)N.jaw, HEAD = (float)N.head;
    const float TOES = (float)N.toes, WING0 = (float)N.wing0;
    for (std::size_t v = body_count; v < mesh.size(); ++v)         // jaw, horns, toes, spikes, wings, frills, teeth, fore toes: one rigid bone each
      {
        float bone;
        if (v < jaw_end)        bone = JAW;
        else if (v < horn_end)  bone = HEAD;
        else if (v < toe_end)   bone = TOES + (mesh.positions[v].x < 0.0f ? 1.0f : 0.0f);
        else if (v < spike_end) bone = (float)spike_bone[v - toe_end];
        else if (v < wing_end)  bone = WING0 + (float)wing_bone[v - spike_end];
        else if (v < frill_end) bone = (float)frill_bone[v - wing_end];
        else if (v < tooth_end) bone = (float)tooth_bone[v - frill_end];
        else                    bone = (float)N.fore_toes + (mesh.positions[v].x < 0.0f ? 1.0f : 0.0f);
        idx[v] = glm::vec4(bone, 0.0f, 0.0f, 0.0f);
        wgt[v] = glm::vec4(1.0f, 0.0f, 0.0f, 0.0f);
      }

    for (std::size_t v = 0; v < spike_end; ++v)                    // texcoord.x = scale strength (wings set their own)
      {
        float st = 1.0f;                                           // body, jaw, toes
        if (v >= jaw_end && v < horn_end) st = 0.0f;               // horns: smooth ridged keratin, no scales
        else if (v >= toe_end)            st = 0.4f;               // spikes
        mesh.texcoords[v] = glm::vec2(st, 0.0f);
      }
    for (std::size_t v = tooth_end; v < mesh.size(); ++v)          // fore toes: scales, like the hind toes
      mesh.texcoords[v] = glm::vec2(1.0f, 0.0f);
    // texcoord.y = ambient occlusion: body and jaw from the SDF, everything else open
    for (std::size_t v = 0; v < mesh.size(); ++v) mesh.texcoords[v].y = 1.0f;
    bake_ao(mesh, jaw_end, [&](const glm::vec3& p) { return std::min(body_sdf(p, bones, fore), jaw_sdf(p)); });
  }

  void Skin::init(const Spine& spine, const LegRig& legs, const WingRig& wings, float cell)
  {
    std::vector<Bone> bones = rest_bones();
    const bool four_legs = (legs.count == 4);
    const SkinNodes N = skin_nodes(four_legs);
    assert(N.head == (int)bones.size() - 1 && N.jaw == (int)bones.size());   // the table agrees with rest_bones()
    const std::string cache_file = four_legs ? "skin_dragon.cache" : SKIN_CACHE_FILE;

    // leg axes for the limb-space scale mapping in fshader (7a): per polyline hip, knee, ankle, toe base (xyz) and the capsule radius there (w)
    // uLeg[0..3] = hind leg, uLeg[4..7] = foreleg (zeros when there are none)
    {
      float pts[32] = {0};
      auto pack = [&](const std::vector<Bone>& lb, int o)
      {
        for (int i = 0; i < 4; ++i)
          {
            const glm::vec3& p = (i < 3) ? lb[i].a : lb[2].b;
            pts[4 * (o + i) + 0] = p.x;
            pts[4 * (o + i) + 1] = p.y;
            pts[4 * (o + i) + 2] = p.z;
            pts[4 * (o + i) + 3] = (i < 3) ? lb[i].ra : lb[2].rb;
          }
      };
      pack(leg_bones(), 0);
      if (four_legs) pack(fore_bones(), 4);
      glUniform4fv(glGetUniformLocation(shaderProgram, "uLeg"), 8, pts);   // the main program is current during init
      glUniform1i(glGetUniformLocation(shaderProgram, "uFore"), four_legs ? 1 : 0);
    }

    nodes.clear();
    nodes.push_back(spine.root);                                   // pelvis
    nodes.push_back(spine.chains[TORSO].joints.back());            // chest
    for (HNode* n : spine.chains[NECK].joints) nodes.push_back(n);
    for (HNode* n : spine.chains[TAIL].joints) nodes.push_back(n);
    nodes.push_back(spine.chains[HEAD].joints[0]);                 // head
    nodes.push_back(spine.jaw);                                    // the lower jaw

    for (int s = 0; s < 2; ++s)                                    // hind legs: hip, knee, ankle (+X first)
      for (int i = 0; i < 3; ++i) nodes.push_back(legs.legs[s].chain.joints[i]);
    for (int s = 0; s < 2; ++s) nodes.push_back(legs.legs[s].chain.joints[3]);   // hind toes
    for (int s = 0; s < 2; ++s)                                    // wings
      {
        const Wing& w = wings.wings[s];
        for (HNode* n : w.arm.joints) nodes.push_back(n);
        for (int f = 0; f < NUM_FINGERS; ++f)
          for (HNode* n : w.fingers[f].joints) nodes.push_back(n);
      }
    if (four_legs)                                                 // forelegs are appended last: the wyvern numbers never move
      {
        for (int s = 0; s < 2; ++s)
          for (int i = 0; i < 3; ++i) nodes.push_back(legs.legs[2 + s].chain.joints[i]);
        for (int s = 0; s < 2; ++s) nodes.push_back(legs.legs[2 + s].chain.joints[3]);
      }

    assert((int)nodes.size() == N.total && N.total <= MAX_BONES);

    inv_bind.clear();
    for (HNode* n : nodes) inv_bind.push_back(glm::inverse(n->get_world_matrix()));

    // the slow part: from the cache if it matches this binary and mode, otherwise built and saved
    const auto t_start = std::chrono::steady_clock::now();
    Mesh mesh;
    std::vector<glm::vec4> idx, wgt;
    const bool cached = load_skin_cache(cache_file, mesh, idx, wgt, cell);
    if (!cached)
      {
        build_skin_arrays(bones, wings, N, cell, mesh, idx, wgt);
        save_skin_cache(cache_file, mesh, idx, wgt, cell);
      }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t_start).count();
    std::cout << "Skin (" << (four_legs ? "dragon" : "wyvern") << "): " << (cached ? "loaded from cache" : "built and cached")
              << " in " << (int)ms << " ms, " << mesh.size() << " vertices, " << mesh.size() / 3 << " triangles" << std::endl;

    count = (GLsizei)mesh.size();
    const std::size_t s4 = mesh.size() * sizeof(glm::vec4), s2 = mesh.size() * sizeof(glm::vec2);
    // [positions | colors | normals | texcoords | bone indices | bone weights]
    const std::size_t o_col = s4, o_nrm = 2 * s4, o_tex = 3 * s4, o_idx = 3 * s4 + s2, o_wgt = 4 * s4 + s2;

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ubo);
    glBindBuffer(GL_UNIFORM_BUFFER, ubo);
    glBufferData(GL_UNIFORM_BUFFER, MAX_BONES * sizeof(glm::mat4), NULL, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, ubo);
    glUniformBlockBinding(shaderProgram, glGetUniformBlockIndex(shaderProgram, "Bones"), 0);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, 5 * s4 + s2, NULL, GL_STATIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0,     s4, mesh.positions.data());
    glBufferSubData(GL_ARRAY_BUFFER, o_col, s4, mesh.colors.data());
    glBufferSubData(GL_ARRAY_BUFFER, o_nrm, s4, mesh.normals.data());
    glBufferSubData(GL_ARRAY_BUFFER, o_tex, s2, mesh.texcoords.data());
    glBufferSubData(GL_ARRAY_BUFFER, o_idx, s4, idx.data());
    glBufferSubData(GL_ARRAY_BUFFER, o_wgt, s4, wgt.data());

    glEnableVertexAttribArray(vPosition);
    glVertexAttribPointer(vPosition, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(0));
    glEnableVertexAttribArray(vColor);
    glVertexAttribPointer(vColor, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(o_col));
    glEnableVertexAttribArray(vNormal);
    glVertexAttribPointer(vNormal, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(o_nrm));
    glEnableVertexAttribArray(texCoord);
    glVertexAttribPointer(texCoord, 2, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(o_tex));
    glEnableVertexAttribArray(vBoneIdx);
    glVertexAttribPointer(vBoneIdx, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(o_idx));
    glEnableVertexAttribArray(vBoneWgt);
    glVertexAttribPointer(vBoneWgt, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(o_wgt));
  }

  void Skin::render()
  {
    std::vector<glm::mat4> M(nodes.size());
    for (std::size_t i = 0; i < nodes.size(); ++i)
      M[i] = nodes[i]->get_world_matrix() * inv_bind[i];           // M_i = W_i * B_i^-1

    glBindBuffer(GL_UNIFORM_BUFFER, ubo);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, M.size() * sizeof(glm::mat4), M.data());

    glm::mat4 vp = projection_matrix * view_matrix;                // skinned vertices are already in world space
    glUniformMatrix4fv(uModelViewProjectMatrix, 1, GL_FALSE, glm::value_ptr(vp));
    glUniformMatrix3fv(uNormalMatrix, 1, GL_FALSE, glm::value_ptr(glm::mat3(1.0f)));
    glUniformMatrix4fv(uModelMatrix, 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
    glUniform1i(uUseTexture, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex_scales);
    glUniform1i(uTriplanar, 1);
    glUniform1i(uSkinned, 1);

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, count);
    glUniform1i(uSkinned, 0);
    glUniform1i(uTriplanar, 0);
  }  
}