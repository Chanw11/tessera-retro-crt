// Adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
// Pong, CPU gegen CPU. Die KI berechnet den Auftreffpunkt inkl. Bande, zielt mit
// zufälligem Fehler und hat begrenzte Geschwindigkeit, dadurch fallen Punkte.
#include <math.h>

#include "modes.h"
#include "rng.h"

namespace esphome::retro_crt {

namespace {

constexpr float FIELD_TOP = 2;
constexpr float FIELD_BOTTOM = 237;
constexpr float PADDLE_H = 28;
constexpr float PADDLE_W = 4;
constexpr float BALL = 4;
constexpr float LEFT_X = 10;                 // Vorderkante linker Schläger
constexpr float RIGHT_X = 230 - PADDLE_W;    // linke Kante rechter Schläger
constexpr float PADDLE_SPEED = 165;
constexpr float BALL_START = 115;
constexpr float BALL_MAX = 280;
constexpr int WIN_SCORE = 11;

inline float frand(float lo, float hi) { return rng::uniform(lo, hi); }

struct Paddle {
  float y = 120;        // Mitte
  float target = 120;
  float aimError = 0;
  bool tracking = false;
  int score = 0;
};

class PongMode : public Mode {
 public:
  uint8_t decay() const override { return 165; }

  void begin() override {
    p_[0] = Paddle();
    p_[1] = Paddle();
    gameOver_ = 0;
    serve(rng::next() & 1);
  }

  void update(float dt) override {
    if (gameOver_ > 0) {
      gameOver_ -= dt;
      if (gameOver_ <= 0) begin();
      return;
    }

    // Paddles
    for (int i = 0; i < 2; ++i) {
      Paddle& p = p_[i];
      const bool incoming = (i == 0) ? vx_ < 0 : vx_ > 0;
      if (incoming && serveDelay_ <= 0) {
        if (!p.tracking) {
          p.tracking = true;
          // Zielfehler: meist klein, gelegentlich zu groß -> Punkt fällt
          const float spread = (rng::next() % 100 < 22) ? 22.0f : 11.0f;
          p.aimError = frand(-spread, spread);
        }
        p.target = predictY(i == 0 ? LEFT_X + PADDLE_W : RIGHT_X) + p.aimError;
      } else {
        p.tracking = false;
        p.target = 120;  // zurück zur Mitte
      }
      const float d = p.target - p.y;
      const float step = PADDLE_SPEED * dt * (incoming ? 1.0f : 0.4f);
      p.y += std::clamp(d, -step, step);
      p.y = std::clamp(p.y, FIELD_TOP + PADDLE_H / 2, FIELD_BOTTOM - PADDLE_H / 2);
    }

    if (serveDelay_ > 0) {
      serveDelay_ -= dt;
      return;
    }

    // Ball in Teilschritten bewegen (kein Durchtunneln bei hoher Geschwindigkeit)
    const int sub = std::max(1, (int)std::ceil(dt * speed_ / BALL));
    for (int s = 0; s < sub; ++s) {
      bx_ += vx_ * dt / sub;
      by_ += vy_ * dt / sub;
      if (by_ < FIELD_TOP) { by_ = 2 * FIELD_TOP - by_; vy_ = fabsf(vy_); }
      if (by_ + BALL > FIELD_BOTTOM) { by_ = 2 * (FIELD_BOTTOM - BALL) - by_; vy_ = -fabsf(vy_); }

      if (vx_ < 0 && bx_ <= LEFT_X + PADDLE_W && bx_ >= LEFT_X - 2) hit(0);
      if (vx_ > 0 && bx_ + BALL >= RIGHT_X && bx_ + BALL <= RIGHT_X + PADDLE_W + 2) hit(1);

      if (bx_ < -BALL) { point(1); return; }
      if (bx_ > 240) { point(0); return; }
    }
  }

  void render(CrtBuffer& fb) override {
    fb.hline(0, 239, 0, 105);
    fb.hline(0, 239, 239, 105);
    fb.dashedV(120, 0, 239, 118, 4, 5);
    // Punktestand als 7-Segment
    drawScore(fb, 94, p_[0].score);
    drawScore(fb, 130, p_[1].score);

    for (int i = 0; i < 2; ++i) {
      const int x = (int)(i == 0 ? LEFT_X : RIGHT_X);
      fb.fillRect(x, (int)(p_[i].y - PADDLE_H / 2), (int)PADDLE_W, (int)PADDLE_H,
                  235);
    }
    if (gameOver_ <= 0 && (serveDelay_ <= 0 || fmodf(serveDelay_, 0.3f) < 0.15f)) {
      fb.fillRect((int)bx_, (int)by_, (int)BALL, (int)BALL, 255);
    }
    if (gameOver_ > 0) {
      fb.clearRect(40, 96, 160, 50);
      fb.textCentered(102, "GAME OVER", 255, 2, true);
      fb.textCentered(126, p_[0].score > p_[1].score ? "LEFT WINS" : "RIGHT WINS", 200);
    }
  }

 private:
  void serve(int towards) {
    bx_ = 118;
    by_ = frand(70, 170);
    speed_ = BALL_START;
    const float a = frand(-0.5f, 0.5f);
    vx_ = speed_ * cosf(a) * (towards == 0 ? -1 : 1);
    vy_ = speed_ * sinf(a);
    serveDelay_ = 1.0f;
    p_[0].tracking = p_[1].tracking = false;
  }

  void hit(int side) {
    Paddle& p = p_[side];
    const float rel = (by_ + BALL / 2 - p.y) / (PADDLE_H / 2 + BALL / 2);
    if (fabsf(rel) > 1.0f) return;  // vorbei
    speed_ = std::min(speed_ * 1.06f, BALL_MAX);
    const float angle = rel * 1.0f;  // bis ca. 57°
    vx_ = speed_ * cosf(angle) * (side == 0 ? 1 : -1);
    vy_ = speed_ * sinf(angle);
    bx_ = side == 0 ? LEFT_X + PADDLE_W : RIGHT_X - BALL;
    p_[0].tracking = p_[1].tracking = false;
  }

  void point(int scorer) {
    if (++p_[scorer].score >= WIN_SCORE) {
      gameOver_ = 4.0f;
      return;
    }
    serve(1 - scorer);
  }

  // Wo kreuzt der Ball die x-Linie targetX? Bandenreflexionen werden gefaltet.
  float predictY(float targetX) const {
    if (fabsf(vx_) < 1) return 120;
    const float t = (targetX - (bx_ + BALL / 2)) / vx_;
    if (t < 0) return by_;
    const float top = FIELD_TOP, span = FIELD_BOTTOM - BALL - FIELD_TOP;
    float y = by_ + vy_ * t - top;
    y = fmodf(y, 2 * span);
    if (y < 0) y += 2 * span;
    if (y > span) y = 2 * span - y;
    return y + top + BALL / 2;
  }

  void drawScore(CrtBuffer& fb, int x, int score) {
    const int w = 14, h = 24, t = 3;
    if (score >= 10) {
      fb.seg7(x - 9, 6, w, h, t, score / 10, 255, 0);
      fb.seg7(x + 9, 6, w, h, t, score % 10, 255, 0);
    } else {
      fb.seg7(x, 6, w, h, t, score, 255, 0);
    }
  }

  Paddle p_[2];
  float bx_ = 0, by_ = 0, vx_ = 0, vy_ = 0, speed_ = BALL_START;
  float serveDelay_ = 0;
  float gameOver_ = 0;
};

}  // namespace

Mode* createPongMode() { return make_mode<PongMode>(); }

}  // namespace esphome::retro_crt
