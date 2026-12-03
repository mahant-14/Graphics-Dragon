#ifndef _MEMBRANE_HPP_
#define _MEMBRANE_HPP_

#include <vector>
#include "gl_framework.hpp"
#include "glm/vec2.hpp"
#include "glm/vec4.hpp"
#include "spine.hpp"
#include "wing.hpp"
#include "leg.hpp"

namespace drg
{
  //! Wing skin: triangles whose corners are points rigidly attached to bones.
  //! World-space vertices are rebuilt every frame from the nodes' world matrices.
  //! UVs are fixed per corner point (captured in the rest pose), so the texture stretches with the skin.
  class Membrane
  {
    GLuint vao = 0, vbo = 0;
    GLsizei count = 0;
    std::vector<glm::vec4> positions, colors, normals;
    std::vector<glm::vec2> texcoords;
    glm::vec2 rest_uv[2][13];     // [wing][point]; order S, W, K0-3, T0-3, H, C, N
    bool flip_tri[2][64];         // per triangle: swap winding so the rest-pose normal points up (64 = MAX_TRI)
    bool uv_ready = false;

  public:
    static const int NUM_PTS = 13;
    static const int MAX_TRI = 64;                        // per wing

    void init();
    void update(const Spine& spine, const WingRig& rig, const LegRig& legs,
                const glm::vec4& skin_a, const glm::vec4& skin_b);
    void render();
  };
}

#endif