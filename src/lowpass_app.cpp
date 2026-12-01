/**
 * @file lowpass_app.cpp
 * @brief A passthrough app with a one-pole low-pass filter applied on a
 *        processor thread (SharedProcessedBuffer).
 *
 * Mirrors example_app.cpp (passthrough toggle on key press, Ctrl-C to quit),
 * but the audio path is:
 *
 *   mic -> SharedProcessedBuffer (unprocessed) -> Lowpass (thread)
 *       -> SharedProcessedBuffer (processed) -> speakers
 */
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <numbers>
#include <signal.h>
#include <span>

#include <oboe_utils/oboe_utils.hpp>
#include <oboe_utils/processor.hpp>
#include <oboe_utils/shared_processed_buffer.hpp>

static volatile std::atomic<bool> keepRunning = true;
static bool passthrough_on = true;

void intHandler(int /*dummy*/) { keepRunning = false; }

// ---------------------------------------------------------------------------
// Lowpass
//   One-pole IIR low-pass filter:  y[n] = y[n-1] + a * (x[n] - y[n-1])
//   a = 1 - exp(-2*pi*fc/fs), chosen for the -3 dB point at fc.
//   Mono, as in the rest of oboe_utils.
// ---------------------------------------------------------------------------
class Lowpass : public obut::Processor<float> {
 public:
  Lowpass(const size_t process_size, const double sample_rate,
          const double cutoff_hz, const size_t max_block = 1024)
      : obut::Processor<float>(process_size, max_block),
        m_alpha(static_cast<float>(1.0 - std::exp(-2.0 * std::numbers::pi *
                                                  cutoff_hz / sample_rate))) {}

  void do_process(std::span<float> data) override {
    for (float& x : data) {
      m_y += m_alpha * (x - m_y);
      x = m_y;
    }
  }

 private:
  const float m_alpha;
  float m_y{0.0f};  // filter state (delay element)
};

int main() {
  signal(SIGINT, intHandler);

  constexpr int32_t sample_rate = 44100;
  constexpr int32_t buffer_size = 128;
  constexpr double cutoff_hz = 4000.0;  // audible high shelf rolled off

  // App owns the buffer and the processor.
  obut::SharedProcessedBuffer<float> shared_buffer((size_t)sample_rate *
                                                   buffer_size * 4);
  Lowpass lowpass(buffer_size, sample_rate, cutoff_hz);

  obut::IOStreamHandler<oboe::AudioFormat::Float> io_streams(
      sample_rate, buffer_size, shared_buffer);

  lowpass.start(shared_buffer);
  io_streams.start_streams();

  char letter;
  while (keepRunning) {
    std::cout << "Type a letter and type enter to toggle audio" << std::endl;
    std::cin >> letter;
    if (passthrough_on) {
      io_streams.stop_streams();
    } else {
      io_streams.start_streams();
    }
    passthrough_on = !passthrough_on;
  }

  io_streams.stop_streams();
  lowpass.stop();
  return 0;
}
