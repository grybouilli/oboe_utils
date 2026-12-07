#pragma once

#include <oboe_utils/oboe_utils.hpp>

namespace obut {
template <typename SampleType>
class SharedAudioFile : public SharedAudioBufferBase<SampleType> {
 public:
  SharedAudioFile() : read_pos {0} {}
  virtual size_t write(const SampleType* src, size_t count) {
    std::copy(src, src + count, std::back_inserter(_data));
    return count;
  }
  virtual size_t read(SampleType* src, size_t count) {
    auto last_sample = std::min(_data.size(), read_pos + count);
    std::copy(_data.data() + read_pos, _data.data() + last_sample, src);
    read_pos += last_sample - read_pos; 
    return last_sample - read_pos;
  }

  virtual size_t size() const { return _data.size(); }

  virtual size_t capacity() const { return std::vector<SampleType>::max_size(); }

  virtual void clear() {
    _data.clear();
    read_pos = 0;
  }

  std::atomic<size_t> read_pos;
 private:
  std::vector<SampleType> _data;
};
}  // namespace obut