#ifndef _TEXTURES_HPP_
#define _TEXTURES_HPP_
#include "gl_framework.hpp"

namespace drg
{
  extern GLuint tex_test;       // procedural checkerboard, for checking UVs
  extern GLuint tex_scales;     // procedural scale pattern (spine, legs)
  extern GLuint tex_eye;        // procedural dragon eye (golden iris, slit pupil)
  extern GLuint tex_membrane;   // wing skin: vein network on a periodic tile
  void init_textures();
}
#endif