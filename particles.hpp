#ifndef _PARTICLES_HPP_
#define _PARTICLES_HPP_

#include <vector>
#include "gl_framework.hpp"
#include "glm/vec3.hpp"
#include "glm/mat4x4.hpp"
#include <glm/vec4.hpp>

namespace drg
{
  struct Particle
  {
    glm::vec3 pos, vel;
    float age, life;        // seconds
    float size0, seed;
  };

  //! Fire breath: CPU-simulated particles drawn as additive camera-facing billboards (one instanced draw).
  class FireBreath
  {
    GLuint program = 0, vao = 0, quad_vbo = 0, inst_vbo = 0;
    GLint u_viewproj = -1, u_right = -1, u_up = -1, u_gain = -1;
    std::vector<Particle> pool;
    std::vector<float> inst;                 // per-frame instance data: x y z radius life seed
    float carry = 0.0f;                      // fractional particles carried to the next frame
    glm::vec3 last_mouth;
    bool have_last = false;
    unsigned rng = 12345u;

    GLuint smoke_program = 0;
    GLint s_viewproj = -1, s_right = -1, s_up = -1, s_light = -1;
    std::vector<Particle> smoke;             // dying flame particles leave these behind

    void draw(const std::vector<Particle>& list, float grow);   // upload as instances and draw

    float rnd();                             // uniform in [0, 1)

  public:
    void init();                             // after the GL context exists
    void clear();                            // remove all particles and restart the random sequence
    //! dt seconds; intensity 0..1 scales the emission rate and speed (0 = no emission);
    //! mouth / dir = emitter position and unit direction in world space
    void update(float dt, float intensity, const glm::vec3& mouth, const glm::vec3& dir);
    void render(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& light);
  };
}

#endif