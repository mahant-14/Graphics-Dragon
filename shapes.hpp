#ifndef _SHAPES_HPP_
#define _SHAPES_HPP_

#include <vector>
#include <cstddef>
#include "glm/vec4.hpp"
#include "glm/mat4x4.hpp"

namespace drg
{
  //! Triangle soup: three consecutive entries form one triangle.
  // Normals and texture coordinates get added here when lighting / texturing arrive.
  struct Mesh
  {
    std::vector<glm::vec4> positions;
    std::vector<glm::vec4> colors;
    std::vector<glm::vec4> normals;     // w = 0; unit length; same indexing as positions

    void clear();
    std::size_t size() const { return positions.size(); }

    //! Append another mesh as it is
    void append(const Mesh& other);
    //! Append another mesh after transforming its positions by M
    void append(const Mesh& other, const glm::mat4& M);
  };

  //! Tapered cylinder along +Z: radius r0 at z = 0, radius r1 at z = length
  void generate_frustum(float r0, float r1, float length, int segments,
                        const glm::vec4& color, Mesh& out);

  //! Flat checkerboard in the XZ plane at y = 0, centred on the origin, normals +Y.
  //! size = side length, tiles = tiles per side
  void generate_grid(float size, int tiles,
                     const glm::vec4& color_a, const glm::vec4& color_b, Mesh& out);
}

#endif