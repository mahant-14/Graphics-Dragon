#include "membrane.hpp"
#include "glm/gtc/type_ptr.hpp"
#include <algorithm>

extern GLuint vPosition, vColor, vNormal, uModelViewProjectMatrix, uNormalMatrix, uModelMatrix, uUseTexture;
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
  }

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
    glBufferData(GL_ARRAY_BUFFER, 3 * pos_size, NULL, GL_DYNAMIC_DRAW);   // [positions | colors | normals]

    glEnableVertexAttribArray(vPosition);
    glVertexAttribPointer(vPosition, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(0));
    glEnableVertexAttribArray(vColor);
    glVertexAttribPointer(vColor, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(pos_size));
    glEnableVertexAttribArray(vNormal);
    glVertexAttribPointer(vNormal, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(2 * pos_size));
  }

  void Membrane::update(const Spine& spine, const WingRig& rig)
  {
    using namespace membrane_params;
    positions.clear();
    colors.clear();
    normals.clear();

    const glm::mat4& pelvis = spine.root->get_world_matrix();
    const glm::mat4& chest  = spine.chains[TORSO].joints.back()->get_world_matrix();

    for (int s = 0; s < 2; ++s)
      {
        const Wing& w = rig.wings[s];
        const float side = w.side;

        // a triangle that keeps its normal pointing up on both wings
        auto tri = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, const glm::vec4& col)
        {
          if (side < 0.0f) std::swap(b, c);
          glm::vec3 n = glm::cross(b - a, c - a);
          float len = glm::length(n);
          n = (len > 1e-6f) ? n / len : glm::vec3(0.0f, 1.0f, 0.0f);

          positions.push_back(glm::vec4(a, 1.0f));
          positions.push_back(glm::vec4(b, 1.0f));
          positions.push_back(glm::vec4(c, 1.0f));
          colors.insert(colors.end(), 3, col);
          normals.insert(normals.end(), 3, glm::vec4(n, 0.0f));
        };

        glm::vec3 S = origin(w.arm.joints[0]);
        glm::vec3 W = origin(w.fingers[0].joints[0]);        // all fingers start at the wrist tip
        glm::vec3 K[NUM_FINGERS], T[NUM_FINGERS];
        for (int f = 0; f < NUM_FINGERS; ++f)
          {
            const glm::mat4& B = w.fingers[f].joints[1]->get_world_matrix();
            K[f] = glm::vec3(B[3]);
            T[f] = at(B, glm::vec3(0.0f, 0.0f, w.tip_len[f]));
          }
        glm::vec3 H = at(pelvis, glm::vec3(side * BODY_HIND.x,  BODY_HIND.y,  BODY_HIND.z));
        glm::vec3 C = at(chest,  glm::vec3(side * BODY_CHEST.x, BODY_CHEST.y, BODY_CHEST.z));

        // panels between neighbouring fingers
        for (int f = 0; f + 1 < NUM_FINGERS; ++f)
          {
            const glm::vec4& col = (f % 2 == 0) ? SKIN_A : SKIN_B;
            tri(W,    K[f], K[f + 1],    col);
            tri(K[f], T[f], T[f + 1],    col);
            tri(K[f], T[f + 1], K[f + 1], col);
          }

        // last finger to the body
        int L = NUM_FINGERS - 1;
        tri(W, K[L], T[L], SKIN_B);
        tri(W, T[L], H,    SKIN_B);
        tri(W, H,    C,    SKIN_B);
        tri(W, C,    S,    SKIN_B);
      }

    count = (GLsizei)positions.size();
    std::size_t bytes = positions.size() * sizeof(glm::vec4);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, positions.data());
    glBufferSubData(GL_ARRAY_BUFFER, MAX_VERTS * sizeof(glm::vec4), bytes, colors.data());
    glBufferSubData(GL_ARRAY_BUFFER, 2 * MAX_VERTS * sizeof(glm::vec4), bytes, normals.data());
  }

  void Membrane::render()
  {
    glUniform1i(uUseTexture, 0);    // flat colour for now
    glm::mat4 mvp = projection_matrix * view_matrix;      // vertices are already in world space
    glUniformMatrix4fv(uModelViewProjectMatrix, 1, GL_FALSE, glm::value_ptr(mvp));
    glUniformMatrix3fv(uNormalMatrix, 1, GL_FALSE, glm::value_ptr(glm::mat3(1.0f)));   // already world space
    glUniformMatrix4fv(uModelMatrix, 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, count);
  }
}