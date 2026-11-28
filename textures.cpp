#include "textures.hpp"
#include <vector>
#include <cmath>
#include <algorithm>

namespace drg
{
  GLuint tex_test = 0, tex_scales = 0;

  static GLuint upload(const std::vector<unsigned char>& px, int size, int channels)
    {
    GLenum fmt = (channels == 4) ? GL_RGBA : GL_RGB;
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, fmt, size, size, 0, fmt, GL_UNSIGNED_BYTE, px.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    return tex;
    }
    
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
    return upload(px, size, 3);
  }

  static unsigned hash2(int a, int b)
  {
    unsigned h = (unsigned)a * 374761393u + (unsigned)b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
  }

  static float smooth(float e0, float e1, float x)
  {
    float t = std::min(1.0f, std::max(0.0f, (x - e0) / (e1 - e0)));
    return t * t * (3.0f - 2.0f * t);
  }

  // N x N scales per tile (N must be even so the row offset survives wrapping)
  static GLuint make_scales(int size, int N)
  {
    std::vector<unsigned char> px(size * size * 4);
    for (int y = 0; y < size; ++y)
      for (int x = 0; x < size; ++x)
        {
          float fx = (x + 0.5f) / size * N, fy = (y + 0.5f) / size * N;   // cell units
          int a0 = (int)floorf(fx), b0 = (int)floorf(fy);

          float f1 = 1e9f, f2 = 1e9f;
          int ia = 0, ib = 0;
          for (int b = b0 - 1; b <= b0 + 1; ++b)
            for (int a = a0 - 1; a <= a0 + 1; ++a)
              {
                float off = (((b % 2) + 2) % 2) ? 0.5f : 0.0f;
                float cx = a + 0.5f + off, cy = b + 0.5f;
                float d = sqrtf((fx - cx) * (fx - cx) + (fy - cy) * (fy - cy));
                if (d < f1)      { f2 = f1; f1 = d; ia = a; ib = b; }
                else if (d < f2) { f2 = d; }
              }

          int wa = ((ia % N) + N) % N, wb = ((ib % N) + N) % N;       // wrapped id, only for the tint
          float tint   = 0.88f + 0.12f * (float)(hash2(wa, wb) & 255) / 255.0f;
          float crease = smooth(0.0f, 0.18f, f2 - f1);                // 0 on the cell boundary
          float dome   = 1.0f - 0.30f * smooth(0.0f, 0.55f, f1);      // darker toward the edge

          float v = std::min(1.0f, tint * dome * (0.30f + 0.70f * crease));
          unsigned char g = (unsigned char)(v * 255.0f);
          
          // height: grooves at the cell boundary, a dome in the middle
          float h = smooth(0.0f, 0.28f, f2 - f1) * (1.0f - 0.45f * smooth(0.0f, 0.6f, f1));

          int k = 4 * (y * size + x);
          px[k] = px[k + 1] = px[k + 2] = g;
          px[k + 3] = (unsigned char)(std::min(1.0f, std::max(0.0f, h)) * 255.0f);
        }
    return upload(px, size, 4);
  }

  void init_textures()
  {
    tex_test   = make_checker(64, 32);
    tex_scales = make_scales(256, 4);
  }
}