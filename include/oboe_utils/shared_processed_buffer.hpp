#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <vector>

#include <oboe_utils/shared_audio_buffer_base.hpp>

namespace obut {

template <typename> class Processor;

// Two-ring buffer: input callback -> unprocessed -> processor -> processed
// -> output callback. The processor (any derived Processor) is attached at
// runtime and drives the middle step on its own thread.
template <typename SampleType>
class SharedProcessedBuffer : public SharedAudioBufferBase<SampleType> {
 public:
  explicit SharedProcessedBuffer(size_t capacity)
      : m_unprocessed(capacity), m_processed(capacity) {}

  // NOT thread-safe: attach before starting the input stream.
  void attach_processor(Processor<SampleType>& processor) {
    m_processor = &processor;
  }

  // NOT thread-safe: call while the input stream is stopped.
  void detach_processor() { m_processor = nullptr; }

  // Input callback (producer) -> unprocessed buffer.
  // Returns the number of samples actually written (excess is dropped).
  virtual size_t write(const SampleType* src, size_t count) {
    const auto written = m_unprocessed.push(src, count);
    if (m_processor) m_processor->start_process();
    return written;
  }

  // Output callback (consumer) <- processed buffer.
  // Silence-pads on underrun. Returns the number of real samples read.
  virtual size_t read(SampleType* dst, size_t count) {
    size_t n = m_processed.pop(dst, count);
    if (n < count) memset(dst + n, 0, (count - n) * sizeof(SampleType));
    return n;
  }

  // Number of processed samples ready for the output stream.
  virtual size_t size() const { return m_processed.size(); }

  virtual size_t capacity() const { return m_processed.capacity(); }

  // NOT thread-safe: only call while the streams and the processor are stopped.
  virtual void clear() {
    m_unprocessed.clear();
    m_processed.clear();
  }

 private:
  template <typename> friend class Processor;

  // Processor thread: consume from the unprocessed buffer.
  // No silence padding; the processor decides what to do with a short read.
  size_t processor_read(SampleType* dst, size_t count) {
    return m_unprocessed.pop(dst, count);
  }

  // Processor thread: produce into the processed buffer.
  // Returns the number of samples actually written (excess is dropped).
  size_t processor_write(const SampleType* src, size_t count) {
    return m_processed.push(src, count);
  }

  // Optional helpers so the processor can size its work.
  size_t processor_readable() const { return m_unprocessed.size(); }
  size_t processor_writable() const { return m_processed.free_space(); }

  using RingBufferT = SharedAudioBufferBase<SampleType>::RingBuffer;
  RingBufferT m_unprocessed;  // input callback -> processor
  RingBufferT m_processed;    // processor -> output callback

  Processor<SampleType>* m_processor = nullptr;
};
}  // namespace obut
