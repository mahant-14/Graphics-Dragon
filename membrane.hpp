#ifndef _MEMBRANE_HPP_
#define _MEMBRANE_HPP_

#include <vector>
#include "gl_framework.hpp"
#include "glm/vec4.hpp"
#include "spine.hpp"
#include "wing.hpp"

namespace drg
{
  //! Wing skin: triangles whose corners are points rigidly attached to bones.
  //! World-space vertices are rebuilt every frame from the nodes' world matrices.
  class Membrane
  {
    GLuint vao = 0, vbo = 0;
    GLsizei count = 0;
    std::vector<glm::vec4> positions, colors, normals;

  public:
    void init();                                          // after the attribute locations exist
    void update(const Spine& spine, const WingRig& rig);  // after update_world()
    void render();
  };
}

#endif