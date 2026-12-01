#pragma once

#include <algorithm>
#include <atomic>
#include <cstring>
#include <span>
#include <thread>
#include <vector>

#include <oboe_utils/shared_processed_buffer.hpp>

namespace obut {

template <typename Sample>
class Processor {
 public:
  explicit Processor(const size_t process_size, const size_t max_block = 1024)
      : m_process_size{process_size}, m_scratch(max_block) {}
  virtual ~Processor() { stop(); }

  void start(SharedProcessedBuffer<Sample>& b) {
    m_buf = &b;
    b.attach_processor(*this);
    m_running = true;
    m_thread = std::jthread([this] { run(); });
  }

  void stop() {
    if (!m_running.exchange(false)) return;
    m_pending.store(true);
    m_pending.notify_one();
    m_thread.join();
    if (m_buf) m_buf->detach_processor();
  }

  // Called from SharedProcessedBuffer::write on the input thread.
  // Lock-free, no allocation. Triggers arriving while busy coalesce.
  void start_process() {
    m_pending.store(true, std::memory_order_release);
    m_pending.notify_one();
  }

 private:
  virtual void do_process(std::span<Sample> data) = 0;

  void run() {
    while (m_running.load()) {
      m_pending.wait(false);
      m_pending.store(
          false, std::memory_order_relaxed);  // clear BEFORE draining

      // Drain everything available, one scratch-sized block at a time.
      for (;;) {
        size_t n = std::min({m_buf->processor_readable(),
                             m_buf->processor_writable()});
        if (n < m_process_size) break;
        n = m_buf->processor_read(m_scratch.data(), m_process_size);  // real count
        do_process({m_scratch.data(), n});
        m_buf->processor_write(m_scratch.data(), n);
      }
    }
  }

  SharedProcessedBuffer<Sample>* m_buf = nullptr;
  const size_t m_process_size;
  std::vector<Sample> m_scratch;  // allocated once
  std::atomic<bool> m_pending{false};
  std::atomic<bool> m_running{false};
  std::jthread m_thread;
};

}  // namespace obut