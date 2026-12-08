// Adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
// Zeichenfunktionen auf dem logischen 240x240-Intensitätspuffer (8 Bit = Leuchtstärke).
// Gemischt wird standardmäßig per Maximum: Überlappendes Leuchten wird nicht dunkler.
#pragma once
#include <cstdint>

namespace esphome::retro_crt {

class CrtBuffer {
 public:
  static constexpr int W = 240;
  static constexpr int H = 240;

  uint8_t* data = nullptr;
  // false: Zeichnen per Maximum (Leuchtspuren). true: Überschreiben – nötig im
  // Palettenmodus, wo die Werte Farbindizes sind.
  bool overwrite = false;

  inline bool inside(int x, int y) const { return (unsigned)x < (unsigned)W && (unsigned)y < (unsigned)H; }
  inline uint8_t get(int x, int y) const { return inside(x, y) ? data[y * W + x] : 0; }
  // Überschreiben
  inline void set(int x, int y, uint8_t v) {
    if (inside(x, y)) data[y * W + x] = v;
  }
  // Maximum (Standard zum Zeichnen von Leuchtspuren)
  inline void plot(int x, int y, uint8_t v) {
    if (!inside(x, y)) return;
    uint8_t& p = data[y * W + x];
    if (overwrite || v > p) p = v;
  }
  // Addieren mit Sättigung
  inline void add(int x, int y, int v) {
    if (!inside(x, y)) return;
    uint8_t& p = data[y * W + x];
    const int s = p + v;
    p = s > 255 ? 255 : (s < 0 ? 0 : s);
  }

  void clear(uint8_t v = 0);
  void hline(int x0, int x1, int y, uint8_t v);
  void vline(int x, int y0, int y1, uint8_t v);
  void line(int x0, int y0, int x1, int y1, uint8_t v);
  // Kantengeglättete Linie mit Subpixel-Endpunkten (Xiaolin Wu)
  void lineSmooth(float x0, float y0, float x1, float y1, uint8_t v);
  // Gestrichelte Linie: `on` Pixel an, `off` Pixel aus
  void dashedH(int x0, int x1, int y, uint8_t v, int on, int off);
  void dashedV(int x, int y0, int y1, uint8_t v, int on, int off);
  void rect(int x, int y, int w, int h, uint8_t v);
  void fillRect(int x, int y, int w, int h, uint8_t v);
  // Bereich auf festen Wert setzen (ohne Maximum-Mischung), z. B. für Overlay-Hintergründe
  void clearRect(int x, int y, int w, int h, uint8_t v = 0);
  void circle(int cx, int cy, int r, uint8_t v);
  void fillCircle(int cx, int cy, int r, uint8_t v);

  // Text im 8x8-Font (UTF-8, ASCII plus Latin-1 inkl. Umlaute). scale vergrößert
  // ganzzahlig. glow zeichnet einen vorgerenderten weichen Halo um die Zeichen.
  void text(int x, int y, const char* s, uint8_t v, int scale = 1, bool glow = false);
  void textCentered(int y, const char* s, uint8_t v, int scale = 1, bool glow = false);
  // Ein einzelnes Zeichen (Codepoint), optional horizontal gespiegelt.
  void glyph(int x, int y, uint32_t cp, uint8_t v, int scale = 1, bool glow = false, bool mirror = false);
  static int textWidth(const char* s, int scale = 1);
  static int textLength(const char* s);  // Anzahl Zeichen (nicht Bytes)

  // 7-Segment-Ziffer (0–9, 10 = Minus, sonst leer). Inaktive Segmente leuchten mit `off`
  // (VFD-Look). w/h = Zeichengröße, t = Segmentdicke.
  void seg7(int x, int y, int w, int h, int t, int digit, uint8_t on, uint8_t off);
};

// Liest den nächsten UTF-8-Codepoint und rückt s weiter.
uint32_t utf8Next(const char*& s);

}  // namespace esphome::retro_crt
