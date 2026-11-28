#include "FramePool.hpp"

#include <algorithm>
#include <chrono>

namespace bibo::util {

namespace {
// The work of a frame comes in bursts (the skin, then the fur, then the
// animals): the threads wait this long for the next job before they sleep
// (waking a sleeping thread takes longer than some of the jobs)
const auto kSpinTime = std::chrono::microseconds(200);
// A thread that slept may need a while until it runs: with several ranges per
// thread the others go on with the rest meanwhile instead of waiting for it
const std::size_t kRangesPerThread = 4;
}  // namespace

FramePool::FramePool(unsigned int worker_count) {
  workers_.reserve(worker_count);
  for (unsigned int i = 0; i < worker_count; ++i) {
    workers_.emplace_back([this] { Work(); });
  }
}

FramePool::~FramePool() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    stopping_ = true;
  }
  wake_.notify_all();
  for (std::thread& worker : workers_) {
    worker.join();
  }
}

FramePool& FramePool::Shared() {
  static FramePool pool(
      std::clamp(std::thread::hardware_concurrency(), 1u, 4u) - 1u);
  return pool;
}

void FramePool::Run(std::size_t count, std::size_t min_range,
                    RangeFunction function, const void* body) {
  if (count == 0) {
    return;
  }
  const std::size_t range_count =
      std::min(GetThreadCount() * kRangesPerThread,
               count / std::max<std::size_t>(min_range, 1));
  std::uint64_t generation = 0;
  bool alone = false, was_busy = false;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    alone = busy_ || range_count <= 1 || workers_.empty();
    was_busy = busy_;
    busy_ = true;
    if (!alone) {
      function_ = function;
      body_ = body;
      count_ = count;
      range_count_ = range_count;
      next_range_ = 0;
      pending_ = range_count;
      generation = ++generation_;
      published_.store(generation, std::memory_order_release);
      remaining_.store(range_count, std::memory_order_release);
    }
  }
  if (alone) {
    // Everything on this thread. The pool stays busy meanwhile, so that a call
    // from inside the body does not wait for itself.
    function(body, 0, count);
    if (!was_busy) {
      std::lock_guard<std::mutex> lock(mutex_);
      busy_ = false;
    }
    return;
  }
  wake_.notify_all();
  DoRanges(generation);  // this thread does its share too
  Spin([this] { return remaining_.load(std::memory_order_acquire) == 0; });
  std::unique_lock<std::mutex> lock(mutex_);
  done_.wait(lock, [this] { return pending_ == 0; });
  busy_ = false;
}

void FramePool::DoRanges(std::uint64_t generation) {
  std::unique_lock<std::mutex> lock(mutex_);
  // A thread that wakes late may find the next job already, or none
  while (generation_ == generation && next_range_ < range_count_) {
    const std::size_t range = next_range_++;
    const RangeFunction function = function_;
    const void* body = body_;
    const std::size_t begin = count_ * range / range_count_;
    const std::size_t end = count_ * (range + 1) / range_count_;
    lock.unlock();
    function(body, begin, end);
    lock.lock();
    remaining_.store(--pending_, std::memory_order_release);
    if (pending_ == 0) {
      done_.notify_one();
    }
  }
}

template <typename Done>
void FramePool::Spin(const Done& done) {
  const auto start = std::chrono::steady_clock::now();
  while (!done() && std::chrono::steady_clock::now() - start < kSpinTime) {
    std::this_thread::yield();
  }
}

void FramePool::Work() {
  std::uint64_t seen = 0;
  while (true) {
    Spin([this, seen] {
      return published_.load(std::memory_order_acquire) != seen;
    });
    {
      std::unique_lock<std::mutex> lock(mutex_);
      wake_.wait(lock,
                 [this, seen] { return stopping_ || generation_ != seen; });
      if (stopping_) {
        return;
      }
      seen = generation_;
    }
    DoRanges(seen);
  }
}

}  // namespace bibo::util
