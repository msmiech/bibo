#include "FramePacer.hpp"

#include <algorithm>
#include <chrono>
#include <thread>

#ifdef _WIN32
// clang-format off
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <timeapi.h>
// clang-format on
#endif

namespace bibo {

using std::max;
using std::chrono::duration;
using std::chrono::steady_clock;

namespace {
// The end of a wait is spent yielding instead of sleeping: a sleep may end up
// to a tick of the timer later than asked (1 ms on Windows while the pacer
// exists, a few microseconds on Linux)
#ifdef _WIN32
const double kSpinTime = 0.002;
#else
const double kSpinTime = 0.0005;
#endif
}  // namespace

FramePacer::FramePacer(double step, double max_lag)
    : step_(step), max_lag_(max_lag) {
#ifdef _WIN32
  timeBeginPeriod(1);
#endif
}

FramePacer::~FramePacer() {
#ifdef _WIN32
  timeEndPeriod(1);
#endif
}

double FramePacer::PlanFrame(double now) {
  if (!started_ || now - next_frame_ > max_lag_) {
    next_frame_ = now;
    started_ = true;
  }
  double wait = max(0.0, next_frame_ - now);
  next_frame_ += step_;
  return wait;
}

void FramePacer::WaitForFrame() { PreciseSleep(PlanFrame(Now())); }

void FramePacer::PreciseSleep(double seconds) const {
  const double start = Now();
  double sleep_time = seconds - kSpinTime;
  if (sleep_time > 0) {
    std::this_thread::sleep_for(duration<double>(sleep_time));
  }
  // The elapsed time is compared the way a caller measures it (Now() - its
  // start): Now() < start + seconds rounds differently and could stop a few
  // femtoseconds short of the time
  while (Now() - start < seconds) {
    std::this_thread::yield();
  }
}

double FramePacer::Now() {
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}
}  // namespace bibo
