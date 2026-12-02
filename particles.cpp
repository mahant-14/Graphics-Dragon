#include "particles.hpp"
#include "shader_util.hpp"
#include "glm/glm.hpp"
#include "glm/gtc/type_ptr.hpp"
#include <algorithm>
#include <cmath>

namespace drg
{
  namespace fire_params
  {
    const int   MAX_PARTICLES = 6000;
    const float EMIT_RATE   = 500.0f;     // particles per second
    const float SPEED       = 100.0f;     // units/s at the mouth, relative to the head
    const float SPREAD_DEG  = 4.0f;       // cone half-angle
    const float LIFE        = 1.1f;       // seconds
    const float SIZE0       = 0.9f;       // radius at birth (units)
    const float GROW        = 3.0f;       // radius = SIZE0 * (1 + GROW * age fraction)
    const float DRAG        = 1.1f;       // 1/s
    const float BUOYANCY    = 22.0f;      // units/s^2, upward
    const float MAX_INHERIT = 250.0f;     // clamp on the velocity inherited from the moving head
    const float GAIN        = 0.30f;      // brightness of one particle
  }

  float FireBreath::rnd()
  {
    rng = rng * 1664525u + 1013904223u;
    return (float)(rng >> 8) * (1.0f / 16777216.0f);
  }

  void FireBreath::init()
  {
    std::vector<GLuint> shaders;
    shaders.push_back(LoadShaderGL(GL_VERTEX_SHADER, "fire_vs.glsl"));
    shaders.push_back(LoadShaderGL(GL_FRAGMENT_SHADER, "fire_fs.glsl"));
    program = CreateProgramGL(shaders);
    u_viewproj = glGetUniformLocation(program, "uViewProj");
    u_right    = glGetUniformLocation(program, "uCamRight");
    u_up       = glGetUniformLocation(program, "uCamUp");
    u_gain     = glGetUniformLocation(program, "uGain");

    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    const float quad[8] = { -1.0f, -1.0f,  1.0f, -1.0f,  -1.0f, 1.0f,  1.0f, 1.0f };   // triangle strip
    glGenBuffers(1, &quad_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, quad_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(0));

    glGenBuffers(1, &inst_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, inst_vbo);
    glBufferData(GL_ARRAY_BUFFER, fire_params::MAX_PARTICLES * 6 * sizeof(float), NULL, GL_STREAM_DRAW);
    glEnableVertexAttribArray(1);                                   // x y z radius
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), BUFFER_OFFSET(0));
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);                                   // life seed
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), BUFFER_OFFSET(4 * sizeof(float)));
    glVertexAttribDivisor(2, 1);

    pool.reserve(fire_params::MAX_PARTICLES);
  }

  void FireBreath::clear()
  {
    pool.clear();
    carry = 0.0f;
    have_last = false;
    rng = 12345u;
  }

  void FireBreath::update(float dt, float intensity, const glm::vec3& mouth, const glm::vec3& dir)
  {
    using namespace fire_params;

    // the head's own velocity, estimated from the mouth displacement
    const glm::vec3 prev = have_last ? last_mouth : mouth;
    glm::vec3 inherit(0.0f);
    if (have_last && dt > 1e-5f) inherit = (mouth - prev) / dt;
    float sp = glm::length(inherit);
    if (sp > MAX_INHERIT) inherit *= MAX_INHERIT / sp;
    last_mouth = mouth;
    have_last = true;

    // advance and retire (swap-and-pop)
    for (size_t i = 0; i < pool.size(); )
      {
        Particle& p = pool[i];
        p.age += dt;
        if (p.age >= p.life) { p = pool.back(); pool.pop_back(); continue; }
        p.vel *= expf(-DRAG * dt);                    // exact solution of dv/dt = -k v
        p.vel.y += BUOYANCY * dt;
        p.pos += p.vel * dt;
        ++i;
      }

    if (intensity < 0.01f) { carry = 0.0f; return; }

    carry += EMIT_RATE * intensity * dt;
    const int n = (int)carry;
    carry -= (float)n;
    const float speed = SPEED * glm::mix(0.6f, 1.0f, intensity);

    // two axes perpendicular to the jet
    glm::vec3 a = glm::cross(dir, std::fabs(dir.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0));
    a = glm::normalize(a);
    glm::vec3 b = glm::cross(a, dir);

    for (int k = 0; k < n && (int)pool.size() < MAX_PARTICLES; ++k)
      {
        float frac = ((float)k + rnd()) / (float)n;               // when in this frame it was born (0..1)
        float ang = glm::radians(SPREAD_DEG) * sqrtf(rnd());
        float phi = 6.2831853f * rnd();
        glm::vec3 d = glm::normalize(dir + tanf(ang) * (cosf(phi) * a + sinf(phi) * b));

        Particle p;
        p.vel = d * (speed * (0.8f + 0.4f * rnd())) + inherit;
        float since = (1.0f - frac) * dt;                         // time since birth, inside this frame
        p.pos = glm::mix(prev, mouth, frac) + p.vel * since;
        p.age = since;
        p.life = LIFE * (0.7f + 0.6f * rnd());
        p.size0 = SIZE0 * (0.7f + 0.6f * rnd());
        p.seed = rnd();
        pool.push_back(p);
      }
  }

  void FireBreath::render(const glm::mat4& view, const glm::mat4& proj)
  {
    using namespace fire_params;
    if (pool.empty()) return;

    inst.clear();
    for (const Particle& p : pool)
      {
        float t = p.age / p.life;
        inst.push_back(p.pos.x);
        inst.push_back(p.pos.y);
        inst.push_back(p.pos.z);
        inst.push_back(p.size0 * (1.0f + GROW * t));
        inst.push_back(t);
        inst.push_back(p.seed);
      }

    // the camera's right and up axes in world space are the rows of the view matrix's 3x3 (GLM is column-major)
    glm::vec3 right(view[0][0], view[1][0], view[2][0]);
    glm::vec3 up   (view[0][1], view[1][1], view[2][1]);
    glm::mat4 vp = proj * view;

    GLint previous = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
    glUseProgram(program);
    glUniformMatrix4fv(u_viewproj, 1, GL_FALSE, glm::value_ptr(vp));
    glUniform3fv(u_right, 1, glm::value_ptr(right));
    glUniform3fv(u_up, 1, glm::value_ptr(up));
    glUniform1f(u_gain, GAIN);

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);               // additive
    glDepthMask(GL_FALSE);                     // test against the scene, do not hide each other

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, inst_vbo);
    glBufferData(GL_ARRAY_BUFFER, inst.size() * sizeof(float), inst.data(), GL_STREAM_DRAW);   // orphan + refill
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)pool.size());

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glUseProgram(previous);
  }
}