#include "membrane.hpp"
#include "textures.hpp"
#include "glm/gtc/type_ptr.hpp"
#include <algorithm>

extern GLuint vPosition, vColor, vNormal, texCoord, uModelViewProjectMatrix, uNormalMatrix, uModelMatrix, uUseTexture;
extern glm::mat4 view_matrix, projection_matrix;

namespace drg
{
  namespace membrane_params
  {
    const int MAX_VERTS = 2 * 13 * 3;              // 2 wings x 13 triangles
    const glm::vec4 SKIN_A(0.75f, 0.45f, 0.80f, 1.0f);
    const glm::vec4 SKIN_B(0.62f, 0.35f, 0.70f, 1.0f);
    const glm::vec3 BODY_HIND (4.2f, -1.0f, 2.0f); // pelvis frame, x mirrored per side
    const glm::vec3 BODY_CHEST(3.8f, -1.0f, 6.0f); // chest frame, x mirrored per side

    const float UV_TILE = 16.0f;                   // world units per texture repeat, measured in the rest pose

    // the bone-attached corner points
    const int P_S = 0, P_W = 1, P_K = 2, P_T = 2 + NUM_FINGERS, P_H = 2 + 2 * NUM_FINGERS, P_C = P_H + 1;
  }
  static_assert(membrane_params::P_C + 1 == Membrane::NUM_PTS, "point table out of sync");

  namespace
  {
    glm::vec3 origin(const HNode* n) { return glm::vec3(n->get_world_matrix()[3]); }
    glm::vec3 at(const glm::mat4& M, const glm::vec3& p) { return glm::vec3(M * glm::vec4(p, 1.0f)); }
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

  void Membrane::update(const Spine& spine, const WingRig& rig)
  {
    using namespace membrane_params;
    positions.clear();
    colors.clear();
    normals.clear();
    texcoords.clear();

    const glm::mat4& pelvis = spine.root->get_world_matrix();
    const glm::mat4& chest  = spine.chains[TORSO].joints.back()->get_world_matrix();
    const glm::mat4 chest_inv = glm::inverse(chest);       // rigid, so this is cheap and exact
    const bool capture_uv = !uv_ready;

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
        P[P_H] = at(pelvis, glm::vec3(side * BODY_HIND.x,  BODY_HIND.y,  BODY_HIND.z));
        P[P_C] = at(chest,  glm::vec3(side * BODY_CHEST.x, BODY_CHEST.y, BODY_CHEST.z));

        // rest-pose planar projection in the chest frame; u counts outward on both wings
        if (capture_uv)
          for (int k = 0; k < NUM_PTS; ++k)
            {
              glm::vec3 L = at(chest_inv, P[k]);
              rest_uv[s][k] = glm::vec2(side * L.x, L.z) / UV_TILE;
            }

        // a triangle that keeps its normal pointing up on both wings; UVs follow their vertices
        auto tri = [&](int ia, int ib, int ic, const glm::vec4& col)
        {
          if (side < 0.0f) std::swap(ib, ic);
          glm::vec3 n = glm::cross(P[ib] - P[ia], P[ic] - P[ia]);
          float len = glm::length(n);
          n = (len > 1e-6f) ? n / len : glm::vec3(0.0f, 1.0f, 0.0f);

          const int ids[3] = {ia, ib, ic};
          for (int k = 0; k < 3; ++k)
            {
              positions.push_back(glm::vec4(P[ids[k]], 1.0f));
              texcoords.push_back(rest_uv[s][ids[k]]);
            }
          colors.insert(colors.end(), 3, col);
          normals.insert(normals.end(), 3, glm::vec4(n, 0.0f));
        };

        // panels between neighbouring fingers
        for (int f = 0; f + 1 < NUM_FINGERS; ++f)
          {
            const glm::vec4& col = (f % 2 == 0) ? SKIN_A : SKIN_B;
            tri(P_W,     P_K + f, P_K + f + 1, col);
            tri(P_K + f, P_T + f, P_T + f + 1, col);
            tri(P_K + f, P_T + f + 1, P_K + f + 1, col);
          }

        // last finger to the body
        int L = NUM_FINGERS - 1;
        tri(P_W, P_K + L, P_T + L, SKIN_B);
        tri(P_W, P_T + L, P_H,     SKIN_B);
        tri(P_W, P_H,     P_C,     SKIN_B);
        tri(P_W, P_C,     P_S,     SKIN_B);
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

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, count);
  }
}