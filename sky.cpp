#include "sky.hpp"
#include "shader_util.hpp"
#include "glm/glm.hpp"
#include "glm/gtc/type_ptr.hpp"

namespace drg
{
  namespace
  {
    const glm::vec3 SUN_DIR(-0.35f, 0.18f, 0.92f);     // toward the sun, about 10 degrees above the horizon (only for the sky)
  }

  void Sky::init()
  {
    std::vector<GLuint> shaders;
    shaders.push_back(LoadShaderGL(GL_VERTEX_SHADER, "sky_vs.glsl"));
    shaders.push_back(LoadShaderGL(GL_FRAGMENT_SHADER, "sky_fs.glsl"));
    program = CreateProgramGL(shaders);

    u_inv     = glGetUniformLocation(program, "uInvViewProj");
    u_eye     = glGetUniformLocation(program, "uEye");
    u_horizon = glGetUniformLocation(program, "uHorizon");
    u_zenith  = glGetUniformLocation(program, "uZenith");
    u_glow    = glGetUniformLocation(program, "uGlow");
    u_sun     = glGetUniformLocation(program, "uSunDir");
    u_amt     = glGetUniformLocation(program, "uGlowAmt");

    glGenVertexArrays(1, &vao);                         // core profile needs a VAO even with no attributes
  }

  void Sky::render(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& eye,
                   const glm::vec3& horizon, const glm::vec3& zenith, const glm::vec3& glow, float glow_amt)
  {
    GLint previous = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous);

    glDisable(GL_DEPTH_TEST);                           // also keeps the sky out of the depth buffer
    glUseProgram(program);
    glm::mat4 inv = glm::inverse(proj * view);
    glUniformMatrix4fv(u_inv, 1, GL_FALSE, glm::value_ptr(inv));
    glUniform3fv(u_eye, 1, glm::value_ptr(eye));
    glUniform3fv(u_horizon, 1, glm::value_ptr(horizon));
    glUniform3fv(u_zenith, 1, glm::value_ptr(zenith));
    glUniform3fv(u_glow, 1, glm::value_ptr(glow));
    glUniform3fv(u_sun, 1, glm::value_ptr(SUN_DIR));
    glUniform1f(u_amt, glow_amt);

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glEnable(GL_DEPTH_TEST);
    glUseProgram(previous);
  }
}