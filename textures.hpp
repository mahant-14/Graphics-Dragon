#ifndef _TEXTURES_HPP_
#define _TEXTURES_HPP_
#include "gl_framework.hpp"

namespace drg
{
  extern GLuint tex_test;       // procedural checkerboard, for checking UVs
  extern GLuint tex_scales;     // procedural scale pattern (spine, legs)
  void init_textures();
}
#endif