#pragma once

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <span>

#include <oboe/Oboe.h>
#include <oboe_utils/shared_audio_buffer_base.hpp>

namespace obut {
// ---------------------------------------------------------------------------
// Player
//   Oboe output callback.  Reads audio from a SharedAudioBufferBase
//   (SharedAudioBuffer or SharedProcessedBuffer), and writes samples
//   back to Oboe.
// ---------------------------------------------------------------------------
template <typename AudioSampleType>
class Player : public oboe::AudioStreamDataCallback {
 public:
  Player(int32_t channels, SharedAudioBufferBase<AudioSampleType>& buffer)
      : m_channels{channels}, m_buffer{buffer} {}

  oboe::DataCallbackResult onAudioReady(oboe::AudioStream* /*stream*/,
                                        void* audio_data,
                                        int32_t num_frames) override {
    using namespace std::chrono;
    AudioSampleType* out = static_cast<AudioSampleType*>(audio_data);
    const int32_t num_samples = num_frames * m_channels;

    // Read raw input from the shared ring-buffer
    if(m_buffer.size() >= num_samples){
        m_buffer.read(out, num_samples);
    } else {
      std::fill(out, out + num_samples, AudioSampleType{});
    }
    return oboe::DataCallbackResult::Continue;
  }

 private:
  int32_t m_channels;
  SharedAudioBufferBase<AudioSampleType>& m_buffer;
};
}