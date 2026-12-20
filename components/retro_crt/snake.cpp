// Adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
// Snake, CPU spielt. KI: kürzester Weg zum Futter per BFS, aber nur wenn der Kopf
// danach noch den eigenen Schwanz erreicht. Sonst dem Schwanz folgen (sicherster,
// längster Zug). Session high score.
#include <math.h>

#include <deque>

#include "modes.h"
#include "rng.h"

namespace esphome::retro_crt {

namespace {

constexpr int GW = 30;
constexpr int GH = 28;
constexpr int CELL = 8;
constexpr int OY = 16;  // Oberkante Spielfeld (darüber Punktestand)
constexpr int N = GW * GH;
constexpr float STEP_TIME = 1.0f / 14;

inline int cx(int c) { return c % GW; }
inline int cy(int c) { return c / GW; }
inline int cell(int x, int y) { return y * GW + x; }

const int DX[4] = {1, 0, -1, 0};
const int DY[4] = {0, 1, 0, -1};

class SnakeMode : public Mode {
 public:
  uint8_t decay() const override { return 150; }

  void begin() override { restart(); }

  void update(float dt) override {
    t_ += dt;
    if (t_ >= 60) { t_ -= 60; phaseT_ -= 60; }
    switch (phase_) {
      case Phase::Play:
        acc_ += dt;
        while (acc_ >= STEP_TIME && phase_ == Phase::Play) {
          acc_ -= STEP_TIME;
          step();
        }
        break;
      case Phase::Blink:
        if (t_ - phaseT_ > 1.5f) setPhase(Phase::Crumble);
        break;
      case Phase::Crumble:
        acc_ += dt;
        while (acc_ >= 0.03f && !body_.empty()) {
          acc_ -= 0.03f;
          body_.pop_back();
        }
        if (body_.empty()) setPhase(Phase::Score);
        break;
      case Phase::Score:
        if (t_ - phaseT_ > 3.5f) restart();
        break;
    }
  }

  void render(CrtBuffer& fb) override {
    char buf[24];
    snprintf(buf, sizeof(buf), "SCORE %d", score_);
    fb.text(4, 4, buf, 170);
    snprintf(buf, sizeof(buf), "HI %lu", (unsigned long)hi_);
    fb.text(236 - CrtBuffer::textWidth(buf), 4, buf, 170);
    fb.hline(0, 239, OY - 3, 60);

    if (phase_ == Phase::Score) {
      fb.textCentered(92, "GAME OVER", 255, 2, true);
      snprintf(buf, sizeof(buf), "SCORE %d", score_);
      fb.textCentered(120, buf, 220);
      if (newHi_ && fmodf(t_, 0.5f) < 0.3f) fb.textCentered(138, "NEW HIGH SCORE!", 255);
      return;
    }

    // Futter blinkt leicht
    const uint8_t fv = 160 + (uint8_t)(95 * (0.5f + 0.5f * sinf(t_ * 8)));
    fb.fillRect(cx(food_) * CELL + 2, OY + cy(food_) * CELL + 2, 4, 4, fv);
    fb.rect(cx(food_) * CELL + 1, OY + cy(food_) * CELL + 1, 6, 6, fv / 3);

    if (phase_ == Phase::Blink && fmodf(t_ - phaseT_, 0.3f) > 0.15f) return;
    const int len = (int)body_.size();
    for (int i = len - 1; i >= 0; --i) {
      const int c = body_[i];
      const uint8_t v = i == 0 ? 255 : (uint8_t)(220 - 110 * i / std::max(1, len));
      fb.fillRect(cx(c) * CELL + 1, OY + cy(c) * CELL + 1, 6, 6, v);
    }
  }

 private:
  enum class Phase : uint8_t { Play, Blink, Crumble, Score };

  void setPhase(Phase p) {
    phase_ = p;
    phaseT_ = t_;
    acc_ = 0;
  }

  void restart() {
    body_.clear();
    memset(occ_, 0, sizeof(occ_));
    const int y = GH / 2;
    for (int x = 8; x >= 5; --x) {
      body_.push_back(cell(x, y));
      occ_[cell(x, y)] = 1;
    }
    score_ = 0;
    newHi_ = false;
    sinceFood_ = 0;
    spawnFood();
    setPhase(Phase::Play);
  }

  void spawnFood() {
    if ((int)body_.size() >= N) return;
    int free = rng::range(0, N - (int)body_.size() - 1);
    for (int c = 0; c < N; ++c) {
      if (!occ_[c] && free-- == 0) { food_ = c; return; }
    }
  }

  bool neighbor(int c, int d, int& out) const {
    const int x = cx(c) + DX[d], y = cy(c) + DY[d];
    if (x < 0 || x >= GW || y < 0 || y >= GH) return false;
    out = cell(x, y);
    return true;
  }

  // BFS-Distanz von start nach goal; blocked[] = belegte Felder (goal selbst ist
  // erlaubt). -1 = unerreichbar.
  int bfs(int start, int goal, const uint8_t* blocked) {
    auto& dist = distance_;
    auto& queue = queue_;
    for (int i = 0; i < N; ++i) dist[i] = -1;
    int qh = 0, qt = 0;
    queue[qt++] = start;
    dist[start] = 0;
    while (qh < qt) {
      const int c = queue[qh++];
      if (c == goal) return dist[c];
      for (int d = 0; d < 4; ++d) {
        int n;
        if (!neighbor(c, d, n) || dist[n] != -1) continue;
        if (blocked[n] && n != goal) continue;
        dist[n] = dist[c] + 1;
        queue[qt++] = n;
      }
    }
    return -1;
  }

  // Ist nach Abfahren von `moves` (Richtungen) der Schwanz vom Kopf erreichbar?
  bool safeAfter(const std::deque<int>& body, const int* moves, int count) {
    std::deque<int> b = body;
    auto& occ = simulation_;
    memset(occ, 0, sizeof(occ));
    for (int c : b) occ[c] = 1;
    for (int i = 0; i < count; ++i) {
      int n;
      if (!neighbor(b.front(), moves[i], n)) return false;
      const bool eats = (n == food_);
      if (!eats) {
        occ[b.back()] = 0;
        b.pop_back();
      }
      if (occ[n]) return false;
      b.push_front(n);
      occ[n] = 1;
    }
    if (b.size() < 3) return true;
    // Schwanzfeld als Ziel (wird frei, wenn der Kopf nachrückt)
    return bfs(b.front(), b.back(), occ) > 0;
  }

  int chooseDir() {
    const int head = body_.front();
    // belegte Felder ohne Schwanz (der rückt weiter)
    auto& blk = blocked_;
    memcpy(blk, occ_, sizeof(blk));
    blk[body_.back()] = 0;

    // 1) kürzester Weg zum Futter, falls danach sicher
    auto& path = path_;
    int len = 0;
    if (buildPath(head, food_, blk, path, len) && safeAfter(body_, path, len)) return path[0];

    // 2) sicherer Zug mit größter Entfernung zum Schwanz (Schwanz folgen, Zeit gewinnen)
    int best = -1, bestScore = -1;
    for (int d = 0; d < 4; ++d) {
      int n;
      if (!neighbor(head, d, n) || blk[n]) continue;
      if (!safeAfter(body_, &d, 1)) continue;
      blk[n] = 1;
      const int dt = bfs(n, body_.back(), blk);
      blk[n] = 0;
      const int score = dt + (int)(rng::next() % 3);
      if (score > bestScore) {
        bestScore = score;
        best = d;
      }
    }
    if (best >= 0) return best;

    // 3) irgendein freies Feld
    for (int d = 0; d < 4; ++d) {
      int n;
      if (neighbor(head, d, n) && !blk[n]) return d;
    }
    return -1;
  }

  bool buildPath(int start, int goal, const uint8_t* blocked, int* path, int& len) {
    auto& prev = distance_;
    auto& queue = queue_;
    auto& dirFrom = directions_;
    for (int i = 0; i < N; ++i) prev[i] = -1;
    int qh = 0, qt = 0;
    queue[qt++] = start;
    prev[start] = start;
    while (qh < qt) {
      const int c = queue[qh++];
      if (c == goal) break;
      for (int d = 0; d < 4; ++d) {
        int n;
        if (!neighbor(c, d, n) || prev[n] != -1) continue;
        if (blocked[n] && n != goal) continue;
        prev[n] = c;
        dirFrom[n] = d;
        queue[qt++] = n;
      }
    }
    if (prev[goal] == -1) return false;
    len = 0;
    for (int c = goal; c != start; c = prev[c]) path[len++] = dirFrom[c];
    for (int i = 0; i < len / 2; ++i) std::swap(path[i], path[len - 1 - i]);
    return len > 0;
  }

  void step() {
    const int d = chooseDir();
    int n;
    if (d < 0 || !neighbor(body_.front(), d, n)) {
      gameOver();
      return;
    }
    const bool eats = (n == food_);
    if (!eats) {
      occ_[body_.back()] = 0;
      body_.pop_back();
    }
    if (occ_[n]) {
      gameOver();
      return;
    }
    body_.push_front(n);
    occ_[n] = 1;
    if (eats) {
      ++score_;
      sinceFood_ = 0;
      if ((int)body_.size() >= N) {
        gameOver();
        return;
      }
      spawnFood();
    } else if (++sinceFood_ > 3 * N) {
      gameOver();  // Endlosschleife abbrechen
    }
  }

  void gameOver() {
    if ((uint32_t)score_ > hi_) {
      hi_ = score_;
      newHi_ = true;
    }
    setPhase(Phase::Blink);
  }

  std::deque<int> body_;
  uint8_t occ_[N];
  uint8_t simulation_[N];
  uint8_t blocked_[N];
  int16_t distance_[N];
  int16_t queue_[N];
  int8_t directions_[N];
  int path_[N];
  int food_ = 0;
  int score_ = 0;
  uint32_t hi_ = 0;
  bool newHi_ = false;
  int sinceFood_ = 0;
  Phase phase_ = Phase::Play;
  float t_ = 0, phaseT_ = 0, acc_ = 0;
};

}  // namespace

Mode* createSnakeMode() { return make_mode<SnakeMode>(); }

}  // namespace esphome::retro_crt
