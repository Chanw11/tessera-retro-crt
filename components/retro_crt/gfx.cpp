// Adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
#include "gfx.h"

#include <algorithm>
#include <cstring>
#include <math.h>

#include "font8x8.h"

namespace esphome::retro_crt {

namespace {

// Glyphen: 0..127 = ASCII, 128..223 = U+00A0..U+00FF
inline int glyphIndex(uint32_t cp) {
  if (cp < 128) return (int)cp;
  if (cp >= 0xA0 && cp <= 0xFF) return (int)(cp - 0xA0 + 128);
  return '?';
}
inline const uint8_t* glyphBits(int idx) {
  return idx < 128 ? font8x8_basic[idx] : font8x8_ext_latin[idx - 128];
}

}  // namespace

uint32_t utf8Next(const char*& s) {
  const uint8_t c = (uint8_t)*s;
  if (!c) return 0;
  ++s;
  if (c < 0x80) return c;
  int extra = 0;
  uint32_t cp = 0;
  if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
  else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
  else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
  else return '?';
  while (extra-- > 0) {
    const uint8_t n = (uint8_t)*s;
    if ((n & 0xC0) != 0x80) return '?';
    cp = (cp << 6) | (n & 0x3F);
    ++s;
  }
  return cp;
}

void CrtBuffer::clear(uint8_t v) { memset(data, v, W * H); }

void CrtBuffer::hline(int x0, int x1, int y, uint8_t v) {
  if ((unsigned)y >= (unsigned)H) return;
  if (x0 > x1) std::swap(x0, x1);
  x0 = std::max(x0, 0);
  x1 = std::min(x1, W - 1);
  uint8_t* p = data + y * W;
  for (int x = x0; x <= x1; ++x)
    if (overwrite || v > p[x]) p[x] = v;
}

void CrtBuffer::vline(int x, int y0, int y1, uint8_t v) {
  if ((unsigned)x >= (unsigned)W) return;
  if (y0 > y1) std::swap(y0, y1);
  y0 = std::max(y0, 0);
  y1 = std::min(y1, H - 1);
  for (int y = y0; y <= y1; ++y) {
    uint8_t& p = data[y * W + x];
    if (overwrite || v > p) p = v;
  }
}

void CrtBuffer::line(int x0, int y0, int x1, int y1, uint8_t v) {
  const int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  const int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    plot(x0, y0, v);
    if (x0 == x1 && y0 == y1) break;
    const int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void CrtBuffer::lineSmooth(float x0, float y0, float x1, float y1, uint8_t v) {
  const bool steep = fabsf(y1 - y0) > fabsf(x1 - x0);
  if (steep) { std::swap(x0, y0); std::swap(x1, y1); }
  if (x0 > x1) { std::swap(x0, x1); std::swap(y0, y1); }
  const float dx = x1 - x0;
  const float grad = dx < 0.001f ? 1.0f : (y1 - y0) / dx;
  auto px = [&](int a, int b, float c) {
    const uint8_t val = (uint8_t)(v * c);
    if (steep) plot(b, a, val); else plot(a, b, val);
  };
  const int xs = (int)floorf(x0 + 0.5f);
  const int xe = (int)floorf(x1 + 0.5f);
  float y = y0 + grad * (xs - x0);
  for (int x = xs; x <= xe; ++x) {
    const int yi = (int)floorf(y);
    const float f = y - yi;
    px(x, yi, 1.0f - f);
    px(x, yi + 1, f);
    y += grad;
  }
}

void CrtBuffer::dashedH(int x0, int x1, int y, uint8_t v, int on, int off) {
  if (x0 > x1) std::swap(x0, x1);
  for (int x = x0; x <= x1; x += on + off) hline(x, std::min(x + on - 1, x1), y, v);
}

void CrtBuffer::dashedV(int x, int y0, int y1, uint8_t v, int on, int off) {
  if (y0 > y1) std::swap(y0, y1);
  for (int y = y0; y <= y1; y += on + off) vline(x, y, std::min(y + on - 1, y1), v);
}

void CrtBuffer::rect(int x, int y, int w, int h, uint8_t v) {
  if (w <= 0 || h <= 0) return;
  hline(x, x + w - 1, y, v);
  hline(x, x + w - 1, y + h - 1, v);
  vline(x, y, y + h - 1, v);
  vline(x + w - 1, y, y + h - 1, v);
}

void CrtBuffer::fillRect(int x, int y, int w, int h, uint8_t v) {
  if (w <= 0 || h <= 0) return;
  for (int yy = y; yy < y + h; ++yy) hline(x, x + w - 1, yy, v);
}

void CrtBuffer::clearRect(int x, int y, int w, int h, uint8_t v) {
  const int x0 = std::max(x, 0), x1 = std::min(x + w, W);
  const int y0 = std::max(y, 0), y1 = std::min(y + h, H);
  if (x0 >= x1) return;
  for (int yy = y0; yy < y1; ++yy) memset(data + yy * W + x0, v, x1 - x0);
}

void CrtBuffer::circle(int cx, int cy, int r, uint8_t v) {
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    plot(cx + x, cy + y, v); plot(cx - x, cy + y, v);
    plot(cx + x, cy - y, v); plot(cx - x, cy - y, v);
    plot(cx + y, cy + x, v); plot(cx - y, cy + x, v);
    plot(cx + y, cy - x, v); plot(cx - y, cy - x, v);
    ++y;
    if (err < 0) {
      err += 2 * y + 1;
    } else {
      --x;
      err += 2 * (y - x) + 1;
    }
  }
}

void CrtBuffer::fillCircle(int cx, int cy, int r, uint8_t v) {
  for (int dy = -r; dy <= r; ++dy) {
    const int dx = (int)sqrtf((float)(r * r - dy * dy));
    hline(cx - dx, cx + dx, cy + dy, v);
  }
}

void CrtBuffer::glyph(int x, int y, uint32_t cp, uint8_t v, int scale, bool glow, bool mirror) {
  if (scale < 1) scale = 1;
  const int idx = glyphIndex(cp);
  const uint8_t* rows = glyphBits(idx);
  for (int gy = 0; gy < 8; ++gy) {
    const uint8_t bits = rows[gy];
    if (!bits) continue;
    for (int gx = 0; gx < 8; ++gx) {
      if (!(bits & (1 << gx))) continue;
      const int px = mirror ? 7 - gx : gx;
      if (glow && !overwrite) {
        const int left = x + px * scale;
        const int top = y + gy * scale;
        const uint8_t halo = v / 4;
        hline(left, left + scale - 1, top - 1, halo);
        hline(left, left + scale - 1, top + scale, halo);
        vline(left - 1, top, top + scale - 1, halo);
        vline(left + scale, top, top + scale - 1, halo);
      }
      if (scale == 1) {
        plot(x + px, y + gy, v);
      } else {
        fillRect(x + px * scale, y + gy * scale, scale, scale, v);
      }
    }
  }
}

void CrtBuffer::text(int x, int y, const char* s, uint8_t v, int scale, bool glow) {
  if (scale < 1) scale = 1;
  while (*s) {
    const uint32_t cp = utf8Next(s);
    glyph(x, y, cp, v, scale, glow, false);
    x += 8 * scale;
  }
}

int CrtBuffer::textLength(const char* s) {
  int n = 0;
  while (*s) {
    utf8Next(s);
    ++n;
  }
  return n;
}

int CrtBuffer::textWidth(const char* s, int scale) { return textLength(s) * 8 * scale; }

void CrtBuffer::textCentered(int y, const char* s, uint8_t v, int scale, bool glow) {
  text((W - textWidth(s, scale)) / 2, y, s, v, scale, glow);
}

void CrtBuffer::seg7(int x, int y, int w, int h, int t, int digit, uint8_t on, uint8_t off) {
  // Segmente a..g als Bitmaske
  static const uint8_t MAP[11] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F, 0x40};
  const uint8_t m = (digit >= 0 && digit <= 10) ? MAP[digit] : 0;
  const int hh = h / 2;
  // waagerechtes Segment mit abgeschrägten Enden
  auto hseg = [&](int sx, int sy, uint8_t val) {
    for (int i = 0; i < t; ++i) {
      const int inset = abs(i - t / 2) + 1;
      hline(sx + inset, sx + w - 1 - inset, sy - t / 2 + i, val);
    }
  };
  auto vseg = [&](int sx, int sy, int len, uint8_t val) {
    for (int i = 0; i < t; ++i) {
      const int inset = abs(i - t / 2) + 1;
      vline(sx - t / 2 + i, sy + inset, sy + len - 1 - inset, val);
    }
  };
  const int xl = x + t / 2, xr = x + w - 1 - t / 2;
  const int yt = y + t / 2, ym = y + hh, yb = y + h - 1 - t / 2;
  hseg(x, yt, (m & 0x01) ? on : off);       // a
  vseg(xr, yt, ym - yt + 1, (m & 0x02) ? on : off);  // b
  vseg(xr, ym, yb - ym + 1, (m & 0x04) ? on : off);  // c
  hseg(x, yb, (m & 0x08) ? on : off);       // d
  vseg(xl, ym, yb - ym + 1, (m & 0x10) ? on : off);  // e
  vseg(xl, yt, ym - yt + 1, (m & 0x20) ? on : off);  // f
  hseg(x, ym, (m & 0x40) ? on : off);       // g
}

}  // namespace esphome::retro_crt
