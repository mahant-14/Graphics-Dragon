#include "textures.hpp"
#include <vector>
#include <cmath>
#include <algorithm>
#include <glm/glm.hpp>

namespace drg
{
  GLuint tex_test = 0, tex_scales = 0, tex_eye = 0, tex_membrane = 0;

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

  // front of the eye (+Z) is at (u, v) = (0.25, 0.5) in the sphere's UV layout
  static GLuint make_eye(int size)
  {
    const float PI = 3.14159265f;
    std::vector<unsigned char> px(size * size * 3);
    for (int y = 0; y < size; ++y)
      for (int x = 0; x < size; ++x)
        {
          float u = (x + 0.5f) / size, v = (y + 0.5f) / size;
          float theta = 2.0f * PI * u, phi = PI * (1.0f - v);
          float nx = sinf(phi) * cosf(theta), ny = cosf(phi), nz = sinf(phi) * sinf(theta);
          float rho = sqrtf(nx * nx + ny * ny);        // sine of the angle from the front point

          glm::vec3 rim(0.30f, 0.20f, 0.04f);
          glm::vec3 col = rim;
          if (nz > 0.0f)
            {
              float t = smooth(0.12f, 0.62f, rho);
              float streak = 1.0f + 0.10f * sinf(28.0f * atan2f(ny, nx));
              glm::vec3 iris = (glm::vec3(0.75f, 0.25f, 0.02f) * (1.0f - t)
                              + glm::vec3(1.00f, 0.85f, 0.15f) * t) * streak;
              float in_iris = 1.0f - smooth(0.62f, 0.70f, rho);
              col = rim * (1.0f - in_iris) + iris * in_iris;

              float e = (nx / 0.13f) * (nx / 0.13f) + (ny / 0.50f) * (ny / 0.50f);
              col *= smooth(0.8f, 1.0f, e);            // 0 inside the slit, 1 outside
            }
          int k = 3 * (y * size + x);
          for (int c = 0; c < 3; ++c)
            px[k + c] = (unsigned char)(std::min(1.0f, std::max(0.0f, col[c])) * 255.0f);
        }
    return upload(px, size, 3);
  }

  // feature point of cell (a, b): jittered, hashed from the wrapped id so the tile is periodic
  static void membrane_cell(int a, int b, int N, float& cx, float& cy, unsigned& h)
  {
    int wa = ((a % N) + N) % N, wb = ((b % N) + N) % N;
    h = hash2(wa, wb);
    cx = a + 0.5f + 0.6f * ((h & 255) / 255.0f - 0.5f);
    cy = b + 0.5f + 0.6f * (((h >> 8) & 255) / 255.0f - 0.5f);
  }

  static GLuint make_membrane(int size, int N)
  {
    const float TWO_PI = 6.2831853f;
    std::vector<unsigned char> px(size * size * 4);      // rgb = skin, a = vein ridge height
    for (int y = 0; y < size; ++y)
      for (int x = 0; x < size; ++x)
        {
          float u = (x + 0.5f) / size, v = (y + 0.5f) / size;
          float fx = u * N, fy = v * N;
          int a0 = (int)floorf(fx), b0 = (int)floorf(fy);

          float f1 = 1e9f, f2 = 1e9f;
          unsigned hid = 0;
          for (int b = b0 - 1; b <= b0 + 1; ++b)
            for (int a = a0 - 1; a <= a0 + 1; ++a)
              {
                float cx, cy; unsigned h;
                membrane_cell(a, b, N, cx, cy, h);
                float d = sqrtf((fx - cx) * (fx - cx) + (fy - cy) * (fy - cy));
                if (d < f1)      { f2 = f1; f1 = d; hid = h; }
                else if (d < f2) { f2 = d; }
              }

          float vein  = 1.0f - smooth(0.0f, 0.14f, f2 - f1);        // 1 on a cell border
          float patch = 0.88f + 0.12f * (float)((hid >> 16) & 255) / 255.0f;
          float mott  = 0.93f + 0.07f * sinf(TWO_PI * 2.0f * u + 1.3f) * sinf(TWO_PI * 2.0f * v + 0.4f);

          glm::vec3 col = glm::vec3(patch * mott);
          col = col * (1.0f - vein) + glm::vec3(0.50f, 0.28f, 0.36f) * vein;

          int k = 4 * (y * size + x);
          for (int c = 0; c < 3; ++c)
            px[k + c] = (unsigned char)(std::min(1.0f, std::max(0.0f, col[c])) * 255.0f);
          px[k + 3] = (unsigned char)(0.35f * vein * 255.0f);
        }
    return upload(px, size, 4);
  }

  void init_textures()
  {
    tex_test   = make_checker(64, 32);
    tex_scales = make_scales(256, 4);
    tex_eye = make_eye(128);
    tex_membrane = make_membrane(256, 6);
  }
}