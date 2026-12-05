#ifndef _SKY_HPP_
#define _SKY_HPP_

#include "gl_framework.hpp"
#include "glm/vec3.hpp"
#include "glm/mat4x4.hpp"

namespace drg
{
  //! Full-screen sky: vertical gradient plus a sun glow, drawn first with the depth test off.
  const glm::vec3 SKY_SUN_DIR(-0.35f, 0.18f, 0.92f);   // toward the sun; shared by the sky pass and the fog in fshader
  class Sky
  {
    GLuint program = 0, vao = 0;
    GLint u_inv = -1, u_eye = -1, u_horizon = -1, u_zenith = -1, u_glow = -1, u_sun = -1, u_amt = -1;

  public:
    void init();   // after the GL context exists
    void render(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& eye,
                const glm::vec3& horizon, const glm::vec3& zenith, const glm::vec3& glow, float glow_amt);
  };
}

#endif