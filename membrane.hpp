#ifndef _MEMBRANE_HPP_
#define _MEMBRANE_HPP_

#include <vector>
#include "gl_framework.hpp"
#include "glm/vec2.hpp"
#include "glm/vec4.hpp"
#include "spine.hpp"
#include "wing.hpp"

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
    glm::vec2 rest_uv[2][12];     // [wing][point]; point order S, W, K0-3, T0-3, H, C
    bool uv_ready = false;

  public:
    static const int NUM_PTS = 12;

    void init();                                          // after the attribute locations exist
    void update(const Spine& spine, const WingRig& rig);  // after update_world(); first call must be at rest
    void render();
  };
}

#endif