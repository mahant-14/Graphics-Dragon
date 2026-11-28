// textures.cpp
#include "textures.hpp"
#include <vector>

namespace drg
{
  GLuint tex_test = 0;

  // size x size RGB checker; `square` pixels per square
  static GLuint make_checker(int size, int square)
  {
    std::vector<unsigned char> px(size * size * 3);
    for (int y = 0; y < size; ++y)
      for (int x = 0; x < size; ++x)
        {
          unsigned char v = (((x / square) + (y / square)) % 2 == 0) ? 255 : 150;
          int k = 3 * (y * size + x);
          px[k] = px[k + 1] = px[k + 2] = v;
        }

    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, size, size, 0, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    return tex;
  }

  void init_textures()
  {
    tex_test = make_checker(64, 32);   // 2x2 squares per tile
  }
}