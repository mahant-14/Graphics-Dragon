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
  }

  void Mesh::append(const Mesh& other)
  {
    positions.insert(positions.end(), other.positions.begin(), other.positions.end());
    colors.insert(colors.end(), other.colors.begin(), other.colors.end());
    normals.insert(normals.end(), other.normals.begin(), other.normals.end());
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
                       const glm::vec4& na, const glm::vec4& nb, const glm::vec4& nc)
  {
    m.positions.push_back(a); m.colors.push_back(color); m.normals.push_back(na);
    m.positions.push_back(b); m.colors.push_back(color); m.normals.push_back(nb);
    m.positions.push_back(c); m.colors.push_back(color); m.normals.push_back(nc);
  }

  void generate_frustum(float r0, float r1, float length, int segments,
                        const glm::vec4& color, Mesh& out)
  {
    out.clear();
    if (segments < 3) segments = 3;

    std::vector<glm::vec4> ring0(segments), ring1(segments), side_n(segments);
    float dr = r1 - r0;
    float inv = 1.0f / sqrtf(length * length + dr * dr);
    for (int i = 0; i < segments; ++i)
      {
        float theta = 2.0f * PI * (float)i / (float)segments;
        float c = cosf(theta), s = sinf(theta);
        ring0[i] = glm::vec4(r0 * c, r0 * s, 0.0f,   1.0f);
        ring1[i] = glm::vec4(r1 * c, r1 * s, length, 1.0f);
        side_n[i] = glm::vec4(length * c * inv, length * s * inv, -dr * inv, 0.0f);
      }

    glm::vec4 c0(0.0f, 0.0f, 0.0f,   1.0f);
    glm::vec4 c1(0.0f, 0.0f, length, 1.0f);
    glm::vec4 back(0.0f, 0.0f, -1.0f, 0.0f), front(0.0f, 0.0f, 1.0f, 0.0f);

    glm::vec4 shade(glm::vec3(color) * 0.8f, color.a);

    for (int i = 0; i < segments; ++i)
      {
        int j = (i + 1) % segments;
        const glm::vec4& wall = (i % 2 == 0) ? color : shade;

        // wall: smooth normals, shared by neighbouring slices
        push_tri(out, ring0[i], ring0[j], ring1[j], wall, side_n[i], side_n[j], side_n[j]);
        push_tri(out, ring0[i], ring1[j], ring1[i], wall, side_n[i], side_n[j], side_n[i]);

        // caps: flat
        push_tri(out, c0, ring0[j], ring0[i], color, back, back, back);
        push_tri(out, c1, ring1[i], ring1[j], color, front, front, front);
      }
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

          push_tri(out, a, b, c, col, up, up, up);
          push_tri(out, a, c, d, col, up, up, up);
        }
  }  
}