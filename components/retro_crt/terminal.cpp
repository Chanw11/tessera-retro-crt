// Adapted from ESP32 CRT Monitor by chrismaddahl. See LICENSE.
#include <math.h>

#include <string>
#include <vector>

#include "modes.h"
#include "rng.h"

namespace esphome::retro_crt {

namespace {

constexpr int COLS = 30;
constexpr int ROWS = 30;
constexpr const char* PROMPT = "relay> ";

enum class Kind : uint8_t { Type, Print, Progress, Spinner, Climax, Pause, Clear };

struct Step {
  Kind kind;
  std::string text;
  float dur;
  bool flag;
};

inline float frand(float lo, float hi) { return rng::uniform(lo, hi); }
inline int irand(int lo, int hi) { return rng::range(lo, hi); }

class TerminalMode : public Mode {
 public:
  uint8_t decay() const override { return 60; }

  void begin() override {
    memset(lines_, 0, sizeof(lines_));
    row_ = 0;
    steps_.clear();
    idx_ = 0;
    stepT_ = 0;
    typed_ = 0;
    nextChar_ = 0;
    scenarios_ = 0;
    t_ = 0;
    println("RETRO-TEK SERVICE TERMINAL");
    println("");
  }

  void update(float dt) override {
    t_ = fmodf(t_ + dt, 0.6f);
    if (idx_ >= steps_.size()) {
      steps_.clear();
      idx_ = 0;
      generate();
      startStep();
    }
    Step& s = steps_[idx_];
    stepT_ += dt;

    switch (s.kind) {
      case Kind::Type: {
        nextChar_ -= dt;
        while (nextChar_ <= 0 && typed_ < (int)s.text.length()) {
          ++typed_;
          setCurrent(std::string(PROMPT) + s.text.substr(0, typed_));
          // unregelmäßiges Tippen, gelegentlich eine Denkpause
          nextChar_ += (rng::next() % 12 == 0) ? frand(0.25f, 0.5f) : frand(0.03f, 0.11f);
        }
        if (typed_ >= (int)s.text.length() && nextChar_ <= -0.25f) finishStep(true);
        break;
      }
      case Kind::Print:
        if (stepT_ >= s.dur) finishStep(false);
        break;
      case Kind::Progress: {
        const float f = std::min(1.0f, stepT_ / s.dur);
        const int n = (int)(f * 10);
        char bar[40];
        snprintf(bar, sizeof(bar), "[%.*s%.*s] %3d%%", n, "##########", 10 - n, "----------", (int)(f * 100));
        setCurrent(!s.text.empty() ? s.text + " " + bar : std::string(bar));
        if (stepT_ >= s.dur) finishStep(true);
        break;
      }
      case Kind::Spinner: {
        static const char SPIN[] = "|/-\\";
        if (stepT_ < s.dur) {
          setCurrent(s.text + " " + SPIN[(int)(stepT_ * 10) % 4]);
        } else {
          setCurrent(s.text + " done");
          finishStep(true);
        }
        break;
      }
      case Kind::Climax:
      case Kind::Pause:
        if (stepT_ >= s.dur) finishStep(false);
        break;
      case Kind::Clear:
        memset(lines_, 0, sizeof(lines_));
        row_ = 0;
        println("RETRO-TEK SERVICE TERMINAL");
        println("");
        finishStep(false);
        break;
    }
  }

  void render(CrtBuffer& fb) override {
    for (int r = 0; r < ROWS; ++r) {
      if (lines_[r][0]) fb.text(0, r * 8, lines_[r], 200);
    }
    // Blockcursor am Zeilenende
    if (fmodf(t_, 0.6f) < 0.35f) {
      const int col = std::min<int>((int)strlen(lines_[row_]), COLS - 1);
      fb.fillRect(col * 8, row_ * 8, 7, 8, 200);
    }
    // Höhepunkt
    if (idx_ < steps_.size() && steps_[idx_].kind == Kind::Climax) {
      const bool granted = steps_[idx_].flag;
      const bool on = fmodf(stepT_, 0.6f) < 0.42f;
      fb.clearRect(14, 76, 212, 88);
      fb.rect(14, 76, 212, 88, 255);
      fb.rect(17, 79, 206, 82, 120);
      if (on) {
        fb.textCentered(90, "ACCESS", 255, 3, true);
        fb.textCentered(124, granted ? "GRANTED" : "DENIED", 255, 3, true);
      }
    }
  }

 private:

  // ---- Bildschirmpuffer ----
  void newline() {
    if (row_ < ROWS - 1) {
      ++row_;
    } else {
      memmove(lines_[0], lines_[1], sizeof(lines_[0]) * (ROWS - 1));
      memset(lines_[ROWS - 1], 0, sizeof(lines_[0]));
    }
  }
  void setCurrent(const std::string& s) { snprintf(lines_[row_], COLS + 1, "%.*s", COLS, s.c_str()); }
  void println(const std::string& s) {
    // Zeilen länger als 30 Zeichen umbrechen
    size_t pos = 0;
    do {
      setCurrent(s.substr(pos, COLS));
      newline();
      pos += COLS;
    } while (pos < s.length());
  }

  // ---- Ablauf ----
  void startStep() {
    stepT_ = 0;
    typed_ = 0;
    nextChar_ = frand(0.2f, 0.6f);
    if (idx_ >= steps_.size()) return;
    Step& s = steps_[idx_];
    if (s.kind == Kind::Print) {
      println(s.text);
    } else if (s.kind == Kind::Type) {
      setCurrent(PROMPT);
    }
  }
  void finishStep(bool nl) {
    if (nl) newline();
    ++idx_;
    startStep();
  }

  void type(const std::string& cmd) { steps_.push_back({Kind::Type, cmd, 0, false}); }
  void out(const std::string& s, float d = 0.06f) { steps_.push_back({Kind::Print, s, d, false}); }
  void progress(const std::string& label, float d) { steps_.push_back({Kind::Progress, label, d, false}); }
  void spinner(const std::string& label, float d) { steps_.push_back({Kind::Spinner, label, d, false}); }
  void pause(float d) { steps_.push_back({Kind::Pause, "", d, false}); }

  void generate() {
    ++scenarios_;
    if (scenarios_ % 4 == 0) {
      const bool granted = rng::chance(80);
      type("relay verify");
      spinner("Verifying test card", 1.2f);
      steps_.push_back({Kind::Climax, "", 3.0f, granted});
      out(granted ? "Session approved." : "Test card rejected.", 0.6f);
      steps_.push_back({Kind::Clear, "", 0, false});
    } else if (scenarios_ % 4 == 1) {
      type("trace --loopback");
      for (int i = 0; i < 5; ++i) {
        char line[31];
        snprintf(line, sizeof(line), "FRAME %02d  [%02X %02X]  SYNC",
                 i, irand(0, 255), irand(0, 255));
        out(line, frand(0.18f, 0.42f));
      }
      out("Loopback complete.", 0.6f);
    } else if (scenarios_ % 4 == 2) {
      type("load demo-signal.bin");
      progress("Loading", frand(1.8f, 3.4f));
      out("Sample buffer ready.", 0.6f);
    } else {
      type("inspect phosphor");
      spinner("Calibrating", frand(0.8f, 1.8f));
      out("BEAM 01  LOCKED", 0.2f);
      out("BEAM 02  LOCKED", 0.2f);
      out("SIGNAL WITHIN RANGE", 0.6f);
    }
    pause(frand(0.3f, 1.2f));
  }

  char lines_[ROWS][COLS + 1];
  int row_ = 0;
  std::vector<Step> steps_;
  size_t idx_ = 0;
  float stepT_ = 0;
  int typed_ = 0;
  float nextChar_ = 0;
  int scenarios_ = 0;
  float t_ = 0;
};

}  // namespace

Mode* createTerminalMode() { return make_mode<TerminalMode>(); }

}  // namespace esphome::retro_crt
