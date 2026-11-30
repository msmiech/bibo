#ifndef BIBO_UTIL_FRAMEPOOL_HPP_
#define BIBO_UTIL_FRAMEPOOL_HPP_
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

namespace bibo {
namespace util {
/**
 * A few threads that wait for short work of the current frame (e.g. skinning
 * the bear and moving its fur), so that a loop over independent elements runs
 * on several cores. The threads stay alive between the calls: starting threads
 * for every loop would cost more than the loop. It is not the pool of the world
 * streaming (world::WorkerPool), whose long jobs would delay the frame.
 *
 * The work is split into contiguous ranges of indices, each element is still
 * computed by the same code as in a plain loop, so the results do not depend on
 * the number of threads.
 */
class FramePool {
 public:
  /**
   * @param worker_count Threads besides the calling one (0: everything runs on
   * the calling thread)
   */
  explicit FramePool(unsigned int worker_count);
  /**
   * Waits for the threads to finish (no call may be running)
   */
  ~FramePool();
  FramePool(const FramePool&) = delete;
  FramePool& operator=(const FramePool&) = delete;

  /**
   * The pool of the game: one thread less than the processor has, at most 3
   * (the world streaming and the driver use the others). Created at the first
   * call.
   */
  static FramePool& Shared();

  /**
   * Threads that do the work of a call, including the calling one
   */
  unsigned int GetThreadCount() const {
    return static_cast<unsigned int>(workers_.size()) + 1;
  }

  /**
   * Calls body(begin, end) for contiguous ranges that together cover [0, count)
   * exactly once, on the threads of the pool and on the calling thread, and
   * returns when all of them are done. The calls must be independent of each
   * other (each one writes only its own elements) and must not throw.
   *
   * The ranges have at least min_range indices (small loops run on fewer
   * threads, or on the calling one alone, where waking the others would cost
   * more than they save). There are a few ranges per thread, so that a thread
   * that wakes late does not hold up the others. The split only depends on
   * count, min_range and the number of threads. A call while the pool is busy
   * (from another thread, or from inside a body) runs on the calling thread
   * alone.
   */
  template <typename Body>
  void ParallelFor(std::size_t count, std::size_t min_range, const Body& body) {
    Run(count, min_range, &CallBody<Body>, &body);
  }

 private:
  using RangeFunction = void (*)(const void* body, std::size_t begin,
                                 std::size_t end) noexcept;

  template <typename Body>
  static void CallBody(const void* body, std::size_t begin,
                       std::size_t end) noexcept {
    (*static_cast<const Body*>(body))(begin, end);
  }

  void Run(std::size_t count, std::size_t min_range, RangeFunction function,
           const void* body);
  /**
   * Runs ranges of the job of this generation until none is left
   */
  void DoRanges(std::uint64_t generation);
  void Work();
  /**
   * Waits a moment without sleeping until done() is true
   */
  template <typename Done>
  static void Spin(const Done& done);

  std::mutex mutex_;
  std::condition_variable wake_, done_;
  std::vector<std::thread> workers_;
  // The current job (all of it guarded by mutex_)
  RangeFunction function_ = nullptr;
  const void* body_ = nullptr;
  std::size_t count_ = 0;
  std::size_t range_count_ = 0;
  std::size_t next_range_ = 0;
  std::size_t pending_ = 0;       // ranges that did not finish yet
  std::uint64_t generation_ = 0;  // counts the jobs
  bool busy_ = false;
  // Copies of generation_ and pending_ for the threads that wait without the
  // mutex (they still take it before they use the job)
  std::atomic<std::uint64_t> published_{0};
  std::atomic<std::size_t> remaining_{0};
  bool stopping_ = false;
};
}  // namespace util
}  // namespace bibo

#endif  // BIBO_UTIL_FRAMEPOOL_HPP_
