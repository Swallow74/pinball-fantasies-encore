#pragma once
#ifdef __SWITCH__
#include <switch.h>
#include <atomic>
#include <thread>
#else
#include <SDL3/SDL.h>
#endif
#include <functional>
#include <mutex>
#include <vector>

namespace encore {

/// Pulls stereo float audio from whichever source is current into an SDL3 audio stream, or
/// the Switch's audio renderer.
class AudioDevice {
 public:
  using Source = std::function<void(float* out, int frames)>;

  AudioDevice() = default;
  ~AudioDevice();
  AudioDevice(const AudioDevice&) = delete;
  AudioDevice& operator=(const AudioDevice&) = delete;

  bool open(int sampleRate);
  void close();
  /// Replaces the source; safe to call while audio is playing. An empty source is silence.
  void setSource(Source source);

 private:
  std::mutex mutex_;
  Source source_;
#ifdef __SWITCH__
  static constexpr int kBufferFrames = 1024;
  // audren voices play 16-bit PCM: the float mix is converted into these buffers.
  static constexpr int kBufferBytes = kBufferFrames * 2 * static_cast<int>(sizeof(s16));
  AudioDriver driver_{};
  float scratch_[kBufferFrames * 2]{};
  AudioDriverWaveBuf wavebufs_[2]{};
  u8* mempool_ = nullptr;
  int mempoolId_ = -1;
  std::thread thread_;
  std::atomic<bool> stop_{false};
  bool audrenInited_ = false;
  bool driverInited_ = false;
  void audioThread();
#else
  static void SDLCALL callback(void* userdata, SDL_AudioStream* stream, int additionalAmount, int totalAmount);
  SDL_AudioStream* stream_ = nullptr;
  std::vector<float> scratch_;
#endif
};

}  // namespace encore
