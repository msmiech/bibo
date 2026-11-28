#ifndef BIBO_UTIL_FRAMEPACER_HPP_
#define BIBO_UTIL_FRAMEPACER_HPP_

namespace bibo {
/**
 * Keeps a demo (--demo with the fixed time step of --fps) in real time: frame n
 * begins at start + n * step, so a frame that took longer is made up by the
 * following ones instead of delaying all of them. Waiting for the next frame
 * sleeps for most of the time and spins for the rest, because a sleep alone
 * rounds up to the tick of the system timer (15.6 ms on Windows by default:
 * the demo ran at half speed with --fps 60). While the pacer exists, Windows
 * runs the timer of the process at 1 ms.
 */
class FramePacer {
 public:
  /**
   * @param step Time of a frame in seconds
   * @param max_lag How far in seconds the frames may fall behind the schedule
   * and are still made up (they then run without waiting until they are back
   * in time). After a longer stall (e.g. a minimized window or a frame that
   * took seconds) the schedule starts again from the late frame, so the demo
   * does not rush through the missed time.
   */
  explicit FramePacer(double step, double max_lag = 0.25);
  ~FramePacer();
  FramePacer(const FramePacer&) = delete;
  FramePacer& operator=(const FramePacer&) = delete;

  /**
   * Plans the frame that is ready to begin at the time now (in seconds, of a
   * steady clock) and the one after it. The first call starts the schedule.
   * @return Seconds to wait before the frame begins (0 if it is late)
   */
  double PlanFrame(double now);
  /**
   * Waits until the next frame on the schedule (PlanFrame with the time of
   * the steady clock, then PreciseSleep)
   */
  void WaitForFrame();

  /**
   * Sleeps for the given time without rounding up to the tick of the system
   * timer: the last milliseconds are spent yielding the thread
   */
  void PreciseSleep(double seconds) const;
  /** Seconds of the steady clock (any fixed start) */
  static double Now();

 private:
  double step_;
  double max_lag_;
  bool started_ = false;
  double next_frame_ = 0;  // When the next frame begins on the schedule
};
}  // namespace bibo

#endif  // BIBO_UTIL_FRAMEPACER_HPP_
