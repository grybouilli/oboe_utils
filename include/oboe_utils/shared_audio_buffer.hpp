#pragma once

#include <atomic>
#include <vector>

#include <oboe_utils/shared_audio_buffer_base.hpp>

namespace obut {
template <typename SampleType>
class SharedAudioBuffer : public SharedAudioBufferBase<SampleType> {
 public:
  explicit SharedAudioBuffer(size_t capacity) : m_buffer(capacity) {}

  virtual size_t write(const SampleType* src, size_t count) {
    return m_buffer.push(src, count);
  }

  // Output callback (consumer) <- processed buffer.
  // Silence-pads on underrun. Returns the number of real samples read.
  virtual size_t read(SampleType* dst, size_t count) {
    size_t n = m_buffer.pop(dst, count);
    if (n < count) memset(dst + n, 0, (count - n) * sizeof(SampleType));
    return n;
  }

  // Number of processed samples ready for the output stream.
  virtual size_t size() const { return m_buffer.size(); }

  virtual size_t capacity() const { return m_buffer.capacity(); }

  // NOT thread-safe: only call while the streams and the processor are stopped.
  virtual void clear() {
    m_buffer.clear();
  }

 private:
  using RingBufferT = SharedAudioBufferBase<SampleType>::RingBuffer;
  RingBufferT m_buffer;
};
}  // namespace obut