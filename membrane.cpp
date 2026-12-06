#include "membrane.hpp"
#include "textures.hpp"
#include "glm/gtc/type_ptr.hpp"
#include <algorithm>

extern GLuint vPosition, vColor, vNormal, texCoord, uModelViewProjectMatrix, uNormalMatrix, uModelMatrix, uUseTexture, uTranslucency;
extern glm::mat4 view_matrix, projection_matrix;

namespace drg
{
  namespace membrane_params
  {
    const int MAX_VERTS = 2 * Membrane::MAX_TRI * 3;
    const glm::vec3 BODY_CHEST(3.6f, 2.0f, WING_ROOT_Z - 1.0f);   // chest frame, x mirrored per side: 1 behind the shoulder
    const glm::vec3 BODY_FRONT(2.4f, 2.2f, 11.0f);  // chest frame: front panel anchor near the neck base, x mirrored
    const glm::vec3 HIND_ON_THIGH(2.0f, 3.0f, 3.4f);// hip frame: top of the thigh, x (outward) mirrored per side

    const int SCALLOP_SEGS = 6;                    // segments along each trailing edge between finger tips
    const float SCALLOP = 0.35f;                   // sag as a fraction of the distance to the knuckle line
    const int HIND_SEGS = 8;
    const float HIND_SAG = 0.25f;
    const float TRANSLUCENCY = 0.9f;
    const float UV_TILE = 16.0f;                   // world units per texture repeat, measured in the rest pose

    // the bone-attached corner points
    const int P_S = 0, P_W = 1, P_K = 2, P_T = 2 + NUM_FINGERS, P_H = 2 + 2 * NUM_FINGERS, P_C = P_H + 1, P_N = P_C + 1;
  }
  static_assert(membrane_params::P_N + 1 == Membrane::NUM_PTS, "point table out of sync");

  namespace
  {
    glm::vec3 origin(const HNode* n) { return glm::vec3(n->get_world_matrix()[3]); }
    glm::vec3 at(const glm::mat4& M, const glm::vec3& p) { return glm::vec3(M * glm::vec4(p, 1.0f)); }
    
    struct MP { glm::vec3 p; glm::vec2 uv; };      // a point on the sheet: world position + fixed rest UV

    MP mix_mp(const MP& a, const MP& b, float t) { return MP{glm::mix(a.p, b.p, t), glm::mix(a.uv, b.uv, t)}; }

    // quadratic Bezier from a to b whose midpoint sags toward 'target' by s * (target - chord midpoint)
    MP sag_point(const MP& a, const MP& b, const MP& target, float s, float t)
    {
      MP mid = mix_mp(a, b, 0.5f);
      MP c{mid.p + (target.p - mid.p) * (2.0f * s), mid.uv + (target.uv - mid.uv) * (2.0f * s)};
      float u = 1.0f - t;
      return MP{u * u * a.p + 2.0f * u * t * c.p + t * t * b.p,
                u * u * a.uv + 2.0f * u * t * c.uv + t * t * b.uv};
    }    
  }

  void Membrane::init()
  {
    using namespace membrane_params;
    std::size_t pos_size = MAX_VERTS * sizeof(glm::vec4);

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    // [positions | colors | normals | texcoords]
    glBufferData(GL_ARRAY_BUFFER, 3 * pos_size + MAX_VERTS * sizeof(glm::vec2), NULL, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(vPosition);
    glVertexAttribPointer(vPosition, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(0));
    glEnableVertexAttribArray(vColor);
    glVertexAttribPointer(vColor, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(pos_size));
    glEnableVertexAttribArray(vNormal);
    glVertexAttribPointer(vNormal, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(2 * pos_size));
    glEnableVertexAttribArray(texCoord);
    glVertexAttribPointer(texCoord, 2, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(3 * pos_size));
  }

  void Membrane::update(const Spine& spine, const WingRig& rig, const LegRig& legs,
                const glm::vec4& skin_a, const glm::vec4& skin_b)
  {
    using namespace membrane_params;
    const glm::vec4 &SKIN_A = skin_a, &SKIN_B = skin_b;     // the palette's wing colours (the old constants)
    positions.clear();
    colors.clear();
    normals.clear();
    texcoords.clear();

    const glm::mat4& chest  = spine.chains[TORSO].joints.back()->get_world_matrix();
    const glm::mat4 chest_inv = glm::inverse(chest);       // rigid, so this is cheap and exact
    const bool capture = !uv_ready;

    for (int s = 0; s < 2; ++s)
      {
        const Wing& w = rig.wings[s];
        const float side = w.side;

        glm::vec3 P[NUM_PTS];
        P[P_S] = origin(w.arm.joints[0]);
        P[P_W] = origin(w.fingers[0].joints[0]);             // all fingers start at the wrist tip
        for (int f = 0; f < NUM_FINGERS; ++f)
          {
            const glm::mat4& B = w.fingers[f].joints[1]->get_world_matrix();
            P[P_K + f] = glm::vec3(B[3]);
            P[P_T + f] = at(B, glm::vec3(0.0f, 0.0f, w.tip_len[f]));
          }
        P[P_H] = at(legs.legs[s].chain.joints[0]->get_world_matrix(),
                    glm::vec3(side * HIND_ON_THIGH.x, HIND_ON_THIGH.y, HIND_ON_THIGH.z));   // rides the hip node
        P[P_C] = at(chest, glm::vec3(side * BODY_CHEST.x, BODY_CHEST.y, BODY_CHEST.z));
        P[P_N] = at(chest, glm::vec3(side * BODY_FRONT.x, BODY_FRONT.y, BODY_FRONT.z));

        // rest-pose planar projection in the chest frame; u counts outward on both wings
        if (capture)
          for (int k = 0; k < NUM_PTS; ++k)
            {
              glm::vec3 L = at(chest_inv, P[k]);
              rest_uv[s][k] = glm::vec2(side * L.x, L.z) / UV_TILE;
            }

        MP Q[NUM_PTS];
        for (int k = 0; k < NUM_PTS; ++k) Q[k] = MP{P[k], rest_uv[s][k]};

        int ti = 0;                                          // triangle counter (same every frame)
        auto tri = [&](const MP& A, const MP& B, const MP& C, const glm::vec4& col)
        {
          if (ti >= MAX_TRI) return;
          if (capture) flip_tri[s][ti] = glm::cross(B.p - A.p, C.p - A.p).y < 0.0f;   // decided once, at rest
          const MP& b = flip_tri[s][ti] ? C : B;
          const MP& c = flip_tri[s][ti] ? B : C;
          ++ti;

          glm::vec3 n = glm::cross(b.p - A.p, c.p - A.p);
          float len = glm::length(n);
          n = (len > 1e-6f) ? n / len : glm::vec3(0.0f, 1.0f, 0.0f);

          const MP* v[3] = {&A, &b, &c};
          for (int k = 0; k < 3; ++k)
            {
              positions.push_back(glm::vec4(v[k]->p, 1.0f));
              texcoords.push_back(v[k]->uv);
            }
          colors.insert(colors.end(), 3, col);
          normals.insert(normals.end(), 3, glm::vec4(n, 0.0f));
        };

        const MP& W = Q[P_W];

        // front panel: neck base -> shoulder -> wrist
        tri(Q[P_N], Q[P_S], W, SKIN_B);

        // panels between neighbouring fingers, with a scalloped trailing edge
        for (int f = 0; f + 1 < NUM_FINGERS; ++f)
          {
            const glm::vec4& col = (f % 2 == 0) ? SKIN_A : SKIN_B;
            const MP &K0 = Q[P_K + f], &K1 = Q[P_K + f + 1], &T0 = Q[P_T + f], &T1 = Q[P_T + f + 1];
            MP target = mix_mp(K0, K1, 0.5f);

            tri(W, K0, K1, col);
            for (int i = 0; i < SCALLOP_SEGS; ++i)
              {
                float t0 = (float)i / SCALLOP_SEGS, t1 = (float)(i + 1) / SCALLOP_SEGS;
                MP a0 = mix_mp(K0, K1, t0), a1 = mix_mp(K0, K1, t1);
                MP b0 = sag_point(T0, T1, target, SCALLOP, t0), b1 = sag_point(T0, T1, target, SCALLOP, t1);
                tri(a0, b0, b1, col);
                tri(a0, b1, a1, col);
              }
          }

        // rear panel: fan from the wrist over the last finger's tip, the thigh anchor, the chest flank and back to the shoulder
        const int L = NUM_FINGERS - 1;
        for (int j = 0; j < HIND_SEGS; ++j)
          {
            MP r0 = sag_point(Q[P_T + L], Q[P_H], W, HIND_SAG, (float)j / HIND_SEGS);
            MP r1 = sag_point(Q[P_T + L], Q[P_H], W, HIND_SAG, (float)(j + 1) / HIND_SEGS);
            tri(W, r0, r1, SKIN_B);
          }
        tri(W, Q[P_H], Q[P_C], SKIN_B);
        tri(W, Q[P_C], Q[P_S], SKIN_B);
      }
    uv_ready = true;

    count = (GLsizei)positions.size();
    std::size_t n = positions.size();
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0,                                    n * sizeof(glm::vec4), positions.data());
    glBufferSubData(GL_ARRAY_BUFFER, MAX_VERTS * sizeof(glm::vec4),        n * sizeof(glm::vec4), colors.data());
    glBufferSubData(GL_ARRAY_BUFFER, 2 * MAX_VERTS * sizeof(glm::vec4),    n * sizeof(glm::vec4), normals.data());
    glBufferSubData(GL_ARRAY_BUFFER, 3 * MAX_VERTS * sizeof(glm::vec4),    n * sizeof(glm::vec2), texcoords.data());
  }

  void Membrane::render()
  {
    glm::mat4 mvp = projection_matrix * view_matrix;      // vertices are already in world space
    glUniformMatrix4fv(uModelViewProjectMatrix, 1, GL_FALSE, glm::value_ptr(mvp));
    glUniformMatrix3fv(uNormalMatrix, 1, GL_FALSE, glm::value_ptr(glm::mat3(1.0f)));   // already world space
    glUniformMatrix4fv(uModelMatrix, 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex_membrane);
    glUniform1i(uUseTexture, 1);
    glUniform1f(uTranslucency, membrane_params::TRANSLUCENCY);

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, count);
    glUniform1f(uTranslucency, 0.0f);    
  }
}