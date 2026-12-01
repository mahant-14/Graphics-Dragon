#ifndef _BODY_HPP_
#define _BODY_HPP_

#include "shapes.hpp"

namespace drg
{
  //! Smooth skin of the body in the REST pose, in the pelvis frame (+Z toward the head).
  //! Built from a signed distance field and extracted with naive surface nets.
  //! cell = grid spacing in world units (smaller = finer and slower to build).
  Mesh build_body_mesh(float cell = 0.3f);
}

#endif