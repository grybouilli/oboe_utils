#pragma once

#include <algorithm>
#include <atomic>
#include <cstring>
#include <vector>

namespace obut {
template <typename SampleType>
class SharedAudioBufferBase {
 public:
  virtual size_t write(const SampleType* src, size_t count) = 0;
  virtual size_t read(SampleType* src, size_t count) = 0;
  virtual size_t size() const = 0;
  virtual size_t capacity() const = 0;
  virtual void clear() = 0;

 protected:
  // Lock-free single-producer / single-consumer ring buffer.
  class RingBuffer {
   public:
    explicit RingBuffer(size_t capacity)
        : m_buffer(capacity, SampleType{}), m_capacity(capacity) {}

    size_t push(const SampleType* src, size_t count) {
      size_t w = m_write_pos.load(std::memory_order_relaxed);
      size_t r = m_read_pos.load(std::memory_order_acquire);
      size_t available = m_capacity - 1 - ((w - r + m_capacity) % m_capacity);
      size_t chunk = std::min(count, available);
      if (chunk == 0) return 0;

      size_t first = std::min(chunk, m_capacity - w);
      size_t second = chunk - first;
      memcpy(&m_buffer[w], src, first * sizeof(SampleType));
      if (second)
        memcpy(&m_buffer[0], src + first, second * sizeof(SampleType));

      m_write_pos.store((w + chunk) % m_capacity, std::memory_order_release);
      return chunk;
    }

    size_t pop(SampleType* dst, size_t count) {
      size_t r = m_read_pos.load(std::memory_order_relaxed);
      size_t w = m_write_pos.load(std::memory_order_acquire);
      size_t available = (w - r + m_capacity) % m_capacity;
      size_t chunk = std::min(count, available);
      if (chunk == 0) return 0;

      size_t first = std::min(chunk, m_capacity - r);
      size_t second = chunk - first;
      memcpy(dst, &m_buffer[r], first * sizeof(SampleType));
      if (second)
        memcpy(dst + first, &m_buffer[0], second * sizeof(SampleType));

      m_read_pos.store((r + chunk) % m_capacity, std::memory_order_release);
      return chunk;
    }

    size_t size() const {
      size_t r = m_read_pos.load(std::memory_order_acquire);
      size_t w = m_write_pos.load(std::memory_order_acquire);
      return (w - r + m_capacity) % m_capacity;
    }

    size_t free_space() const { return m_capacity - 1 - size(); }
    size_t capacity() const { return m_capacity; }

    void clear() {
      m_read_pos.store(0, std::memory_order_relaxed);
      m_write_pos.store(0, std::memory_order_relaxed);
    }

   private:
    std::vector<SampleType> m_buffer;
    size_t m_capacity;
    std::atomic<size_t> m_write_pos{0};
    std::atomic<size_t> m_read_pos{0};
  };
};
}  // namespace obut
