#include "shapes.hpp"
#include "glm/glm.hpp"
#include <cmath>

namespace drg
{
  static const float PI = 3.14159265358979323846f;

  // -- Mesh --

  void Mesh::clear()
  {
    positions.clear();
    colors.clear();
    normals.clear();
    texcoords.clear();
  }

  void Mesh::append(const Mesh& other)
  {
    positions.insert(positions.end(), other.positions.begin(), other.positions.end());
    colors.insert(colors.end(), other.colors.begin(), other.colors.end());
    normals.insert(normals.end(), other.normals.begin(), other.normals.end());
    texcoords.insert(texcoords.end(), other.texcoords.begin(), other.texcoords.end());
  }

  void Mesh::append(const Mesh& other, const glm::mat4& M)
  {
    // normals transform by the inverse-transpose of the upper-left 3x3
    glm::mat3 nm = glm::transpose(glm::inverse(glm::mat3(M)));
    std::size_t start = positions.size();
    append(other);
    for (std::size_t i = start; i < positions.size(); ++i)
      {
        positions[i] = M * positions[i];
        normals[i] = glm::vec4(glm::normalize(nm * glm::vec3(normals[i])), 0.0f);
      }
  }

  static void push_tri(Mesh& m,
                      const glm::vec4& a, const glm::vec4& b, const glm::vec4& c,
                      const glm::vec4& color,
                      const glm::vec4& na, const glm::vec4& nb, const glm::vec4& nc,
                      const glm::vec2& ta, const glm::vec2& tb, const glm::vec2& tc)
  {
    m.positions.push_back(a); m.colors.push_back(color); m.normals.push_back(na); m.texcoords.push_back(ta);
    m.positions.push_back(b); m.colors.push_back(color); m.normals.push_back(nb); m.texcoords.push_back(tb);
    m.positions.push_back(c); m.colors.push_back(color); m.normals.push_back(nc); m.texcoords.push_back(tc);
  }

  void generate_frustum(float r0, float r1, float length, int segments,
                      const glm::vec4& color, Mesh& out,
                      float u_rep, float v0, float v1)
  {
    out.clear();
    if (segments < 3) segments = 3;

    std::vector<glm::vec4> ring0(segments), ring1(segments), side_n(segments);
    std::vector<glm::vec2> disc(segments);
    float dr = r1 - r0;
    float inv = 1.0f / sqrtf(length * length + dr * dr);

    // rings, smooth side normals and cap UVs (this is the loop that went missing)
    for (int i = 0; i < segments; ++i)
      {
        float theta = 2.0f * PI * (float)i / (float)segments;
        float c = cosf(theta), s = sinf(theta);
        ring0[i]  = glm::vec4(r0 * c, r0 * s, 0.0f,   1.0f);
        ring1[i]  = glm::vec4(r1 * c, r1 * s, length, 1.0f);
        side_n[i] = glm::vec4(length * c * inv, length * s * inv, -dr * inv, 0.0f);
        disc[i]   = glm::vec2(0.5f + 0.5f * c, 0.5f + 0.5f * s);
      }

    glm::vec4 c0(0.0f, 0.0f, 0.0f,   1.0f);
    glm::vec4 c1(0.0f, 0.0f, length, 1.0f);
    glm::vec4 back(0.0f, 0.0f, -1.0f, 0.0f), front(0.0f, 0.0f, 1.0f, 0.0f);

    for (int i = 0; i < segments; ++i)
      {
        int j = (i + 1) % segments;
        const glm::vec4& wall = color;

        // u uses i+1, not j: the last slice must end at u_rep, not wrap back to 0
        float u0 = u_rep * (float)i       / (float)segments;
        float u1 = u_rep * (float)(i + 1) / (float)segments;
        glm::vec2 t00(u0, v0), t10(u1, v0), t11(u1, v1), t01(u0, v1);

        push_tri(out, ring0[i], ring0[j], ring1[j], wall, side_n[i], side_n[j], side_n[j], t00, t10, t11);
        push_tri(out, ring0[i], ring1[j], ring1[i], wall, side_n[i], side_n[j], side_n[i], t00, t11, t01);

        // caps: flat, mapped as a disc
        glm::vec2 mid(0.5f, 0.5f);
        push_tri(out, c0, ring0[j], ring0[i], color, back, back, back, mid, disc[j], disc[i]);
        push_tri(out, c1, ring1[i], ring1[j], color, front, front, front, mid, disc[i], disc[j]);
      }
  }
  
  float frustum_v_span(float r0, float r1, float length, float u_rep)
  {
    return fabsf(u_rep) * length / (PI * (r0 + r1));
  }

  // -- grid --

  // Counter-clockwise seen from +Y.
  void generate_grid(float size, int tiles,
                     const glm::vec4& color_a, const glm::vec4& color_b, Mesh& out)
  {
    out.clear();
    if (tiles < 1) tiles = 1;

    float step = size / (float)tiles;
    float half = size * 0.5f;
    glm::vec4 up(0.0f, 1.0f, 0.0f, 0.0f);

    for (int i = 0; i < tiles; ++i)
      for (int j = 0; j < tiles; ++j)
        {
          float x0 = -half + i * step, x1 = x0 + step;
          float z0 = -half + j * step, z1 = z0 + step;
          const glm::vec4& col = ((i + j) % 2 == 0) ? color_a : color_b;

          glm::vec4 a(x0, 0.0f, z0, 1.0f), b(x0, 0.0f, z1, 1.0f);
          glm::vec4 c(x1, 0.0f, z1, 1.0f), d(x1, 0.0f, z0, 1.0f);

          glm::vec2 ta(i, j), tb(i, j + 1), tc(i + 1, j + 1), td(i + 1, j);
          push_tri(out, a, b, c, col, up, up, up, ta, tb, tc);
          push_tri(out, a, c, d, col, up, up, up, ta, tc, td);
        }
  }

  void generate_sphere(float radius, int stacks, int slices,
                      const glm::vec4& color, Mesh& out)
  {
    out.clear();
    if (stacks < 2) stacks = 2;
    if (slices < 3) slices = 3;

    auto vert = [&](float phi, float theta, glm::vec4& p, glm::vec4& n, glm::vec2& t)
    {
      float sp = sinf(phi);
      n = glm::vec4(sp * cosf(theta), cosf(phi), sp * sinf(theta), 0.0f);
      p = glm::vec4(radius * n.x, radius * n.y, radius * n.z, 1.0f);
      t = glm::vec2(theta / (2.0f * PI), 1.0f - phi / PI);
    };

    for (int i = 0; i < stacks; ++i)
      {
        float phi0 = PI * (float)i       / (float)stacks;
        float phi1 = PI * (float)(i + 1) / (float)stacks;
        for (int j = 0; j < slices; ++j)
          {
            float th0 = 2.0f * PI * (float)j       / (float)slices;
            float th1 = 2.0f * PI * (float)(j + 1) / (float)slices;

            glm::vec4 p00, p01, p10, p11, n00, n01, n10, n11;
            glm::vec2 t00, t01, t10, t11;
            vert(phi0, th0, p00, n00, t00);
            vert(phi0, th1, p01, n01, t01);
            vert(phi1, th0, p10, n10, t10);
            vert(phi1, th1, p11, n11, t11);

            if (i != stacks - 1) push_tri(out, p00, p11, p10, color, n00, n11, n10, t00, t11, t10);
            if (i != 0)          push_tri(out, p00, p01, p11, color, n00, n01, n11, t00, t01, t11);
          }
      }
  }

  void generate_joint_ball(float radius, int stacks, int slices,
                          const glm::vec4& color, Mesh& out,
                          float u_rep, float v_centre, float dv_dz)
  {
    out.clear();
    if (stacks < 2) stacks = 2;
    if (slices < 3) slices = 3;

    auto vert = [&](float phi, float theta, glm::vec4& p, glm::vec4& n, glm::vec2& t)
    {
      float sp = sinf(phi), cp = cosf(phi);
      n = glm::vec4(sp * cosf(theta), sp * sinf(theta), cp, 0.0f);
      p = glm::vec4(radius * n.x, radius * n.y, radius * n.z, 1.0f);
      t = glm::vec2(u_rep * theta / (2.0f * PI), v_centre + dv_dz * p.z);
    };

    for (int i = 0; i < stacks; ++i)
      {
        float phi0 = PI * (float)i       / (float)stacks;
        float phi1 = PI * (float)(i + 1) / (float)stacks;
        for (int j = 0; j < slices; ++j)
          {
            float th0 = 2.0f * PI * (float)j       / (float)slices;
            float th1 = 2.0f * PI * (float)(j + 1) / (float)slices;

            glm::vec4 p00, p01, p10, p11, n00, n01, n10, n11;
            glm::vec2 t00, t01, t10, t11;
            vert(phi0, th0, p00, n00, t00);  vert(phi0, th1, p01, n01, t01);
            vert(phi1, th0, p10, n10, t10);  vert(phi1, th1, p11, n11, t11);

            // pole is +Z here (not +Y as in generate_sphere), so the winding is the other way round
            if (i != stacks - 1) push_tri(out, p00, p10, p11, color, n00, n10, n11, t00, t10, t11);
            if (i != 0)          push_tri(out, p00, p11, p01, color, n00, n11, n01, t00, t11, t01);
          }
      }
  }  
}