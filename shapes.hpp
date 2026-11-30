#ifndef _SHAPES_HPP_
#define _SHAPES_HPP_

#include <vector>
#include <cstddef>
#include "glm/vec2.hpp"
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
    std::vector<glm::vec2> texcoords;   // same indexing as positions; not changed by append(M)

    void clear();
    std::size_t size() const { return positions.size(); }

    //! Append another mesh as it is
    void append(const Mesh& other);
    //! Append another mesh after transforming its positions by M
    void append(const Mesh& other, const glm::mat4& M);
  };

  //! UVs in texture tiles: u runs u_rep times around the ring (use an integer so the seam matches;
  //! negative reverses direction), v runs v0 -> v1 along the axis. Defaults: one repeat in total.
  void generate_frustum(float r0, float r1, float length, int segments,
                        const glm::vec4& color, Mesh& out,
                        float u_rep = 1.0f, float v0 = 0.0f, float v1 = 1.0f);

  //! How far v must advance over this frustum so texels stay square at its mean radius
  float frustum_v_span(float r0, float r1, float length, float u_rep);

  //! Flat checkerboard in the XZ plane at y = 0, centred on the origin, normals +Y.
  //! size = side length, tiles = tiles per side
  void generate_grid(float size, int tiles,
                     const glm::vec4& color_a, const glm::vec4& color_b, Mesh& out);

  //! Sphere centred on the origin, pole axis +Y. u = theta / 2pi around Y, v = 1 - phi / pi from the
  //! top. The +Z point is at (u, v) = (0.25, 0.5). Normals point outward; triangles are CCW from outside.
  void generate_sphere(float radius, int stacks, int slices,
                      const glm::vec4& color, Mesh& out);

  //! Ball that hides the wedge opening at a bend: centred on the origin, pole axis +Z (the bone axis).
  //! UVs continue a cylinder's lattice: u = u_rep * theta / 2pi, v = v_centre + dv_dz * z.
  void generate_joint_ball(float radius, int stacks, int slices,
                          const glm::vec4& color, Mesh& out,
                          float u_rep, float v_centre, float dv_dz);
}

#endif