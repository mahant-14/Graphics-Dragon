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
  }

  void Mesh::append(const Mesh& other)
  {
    positions.insert(positions.end(), other.positions.begin(), other.positions.end());
    colors.insert(colors.end(), other.colors.begin(), other.colors.end());
  }

  void Mesh::append(const Mesh& other, const glm::mat4& M)
  {
    std::size_t start = positions.size();
    append(other);
    for (std::size_t i = start; i < positions.size(); ++i)
      positions[i] = M * positions[i];
  }

  // -- helpers --

  static void push_tri(Mesh& m,
                       const glm::vec4& a, const glm::vec4& b, const glm::vec4& c,
                       const glm::vec4& color)
  {
    m.positions.push_back(a); m.colors.push_back(color);
    m.positions.push_back(b); m.colors.push_back(color);
    m.positions.push_back(c); m.colors.push_back(color);
  }

  // -- frustum --

  // All triangles are counter-clockwise when seen from outside.
  void generate_frustum(float r0, float r1, float length, int segments,
                        const glm::vec4& color, Mesh& out)
  {
    out.clear();
    if (segments < 3) segments = 3;

    std::vector<glm::vec4> ring0(segments), ring1(segments);
    for (int i = 0; i < segments; ++i)
      {
        float theta = 2.0f * PI * (float)i / (float)segments;
        float c = cosf(theta), s = sinf(theta);
        ring0[i] = glm::vec4(r0 * c, r0 * s, 0.0f,   1.0f);
        ring1[i] = glm::vec4(r1 * c, r1 * s, length, 1.0f);
      }

    glm::vec4 c0(0.0f, 0.0f, 0.0f,   1.0f);
    glm::vec4 c1(0.0f, 0.0f, length, 1.0f);

    // alternate slices are slightly darker so the form is readable until lighting exists
    glm::vec4 shade(glm::vec3(color) * 0.8f, color.a);

    for (int i = 0; i < segments; ++i)
      {
        int j = (i + 1) % segments;
        const glm::vec4& wall = (i % 2 == 0) ? color : shade;

        // wall
        push_tri(out, ring0[i], ring0[j], ring1[j], wall);
        push_tri(out, ring0[i], ring1[j], ring1[i], wall);

        // start cap (faces -Z) and end cap (faces +Z)
        push_tri(out, c0, ring0[j], ring0[i], color);
        push_tri(out, c1, ring1[i], ring1[j], color);
      }
  }
}