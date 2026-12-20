#include "platform/AudioDevice.h"

#ifdef __SWITCH__
#include <switch.h>
#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <malloc.h>

#include "core/Log.h"

namespace encore {

AudioDevice::~AudioDevice() { close(); }

bool AudioDevice::open(int sampleRate) {
  close();
  static const AudioRendererConfig config = {
      .output_rate = AudioRendererOutputRate_48kHz,
      .num_voices = 2,  // a stereo voice takes one voice channel per audio channel
      .num_effects = 0,
      .num_sinks = 1,
      .num_mix_objs = 1,
      .num_mix_buffers = 2,
  };
  Result rc = audrenInitialize(&config);
  if (R_FAILED(rc)) {
    log::error("audrenInitialize failed: " + std::to_string(rc));
    return false;
  }
  audrenInited_ = true;
  rc = audrvCreate(&driver_, &config, 2);
  if (R_FAILED(rc)) {
    log::error("audrvCreate failed: " + std::to_string(rc));
    audrenExit();
    audrenInited_ = false;
    return false;
  }
  driverInited_ = true;
  mempool_ = static_cast<u8*>(memalign(0x1000, 2 * kBufferBytes));
  if (!mempool_) {
    log::error("audio mempool allocation failed");
    close();
    return false;
  }
  mempoolId_ = audrvMemPoolAdd(&driver_, mempool_, 2 * kBufferBytes);
  if (mempoolId_ < 0) {
    log::error("audrvMemPoolAdd failed");
    close();
    return false;
  }
  audrvMemPoolAttach(&driver_, mempoolId_);
  static const u8 sink_channels[] = {0, 1};
  audrvDeviceSinkAdd(&driver_, AUDREN_DEFAULT_DEVICE_NAME, 2, sink_channels);
  rc = audrvUpdate(&driver_);
  if (R_FAILED(rc)) {
    log::error("audrvUpdate failed: " + std::to_string(rc));
    close();
    return false;
  }
  rc = audrenStartAudioRenderer();
  if (R_FAILED(rc)) {
    log::error("audrenStartAudioRenderer failed: " + std::to_string(rc));
    close();
    return false;
  }
  if (!audrvVoiceInit(&driver_, 0, 2, PcmFormat_Int16, sampleRate)) {
    log::error("audrvVoiceInit failed");
    close();
    return false;
  }
  audrvVoiceSetDestinationMix(&driver_, 0, AUDREN_FINAL_MIX_ID);
  audrvVoiceSetMixFactor(&driver_, 0, 1.0f, 0, 0);
  audrvVoiceSetMixFactor(&driver_, 0, 1.0f, 0, 1);
  audrvVoiceStart(&driver_, 0);
  for (int i = 0; i < 2; ++i) {
    u8* buf = mempool_ + i * kBufferBytes;
    std::fill(buf, buf + kBufferBytes, u8{0});
    armDCacheFlush(buf, kBufferBytes);
    wavebufs_[i] = {};
    wavebufs_[i].data_raw = buf;
    wavebufs_[i].size = kBufferBytes;
    wavebufs_[i].start_sample_offset = 0;
    wavebufs_[i].end_sample_offset = kBufferFrames;
    if (!audrvVoiceAddWaveBuf(&driver_, 0, &wavebufs_[i])) log::error("audrvVoiceAddWaveBuf failed");
  }
  audrvUpdate(&driver_);
  stop_ = false;
  thread_ = std::thread(&AudioDevice::audioThread, this);
  return true;
}

void AudioDevice::audioThread() {
  while (!stop_) {
    audrvUpdate(&driver_);
    for (int i = 0; i < 2; ++i) {
      if (wavebufs_[i].state == AudioDriverWaveBufState_Done) {
        s16* buf = reinterpret_cast<s16*>(mempool_ + i * kBufferBytes);
        {
          std::lock_guard lock(mutex_);
          if (source_)
            source_(scratch_, kBufferFrames);
          else
            std::fill(std::begin(scratch_), std::end(scratch_), 0.0f);
        }
        for (int j = 0; j < kBufferFrames * 2; ++j)
          buf[j] = static_cast<s16>(std::clamp(scratch_[j], -1.0f, 1.0f) * 32767.0f);
        armDCacheFlush(buf, kBufferBytes);
        audrvVoiceAddWaveBuf(&driver_, 0, &wavebufs_[i]);
        audrvUpdate(&driver_);
      }
    }
    svcSleepThread(10'000'000LL);
  }
}

void AudioDevice::close() {
  if (thread_.joinable()) {
    stop_ = true;
    thread_.join();
  }
  if (driverInited_) {
    audrvVoiceStop(&driver_, 0);
    if (mempoolId_ >= 0) {
      audrvMemPoolDetach(&driver_, mempoolId_);
      audrvMemPoolRemove(&driver_, mempoolId_);
      mempoolId_ = -1;
    }
    audrvClose(&driver_);
    driverInited_ = false;
  }
  if (audrenInited_) {
    audrenExit();
    audrenInited_ = false;
  }
  if (mempool_) {
    free(mempool_);
    mempool_ = nullptr;
  }
}

void AudioDevice::setSource(Source source) {
  std::lock_guard lock(mutex_);
  source_ = std::move(source);
}

}  // namespace encore

#else

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

#include "core/Log.h"

namespace encore {

AudioDevice::~AudioDevice() { close(); }

bool AudioDevice::open(int sampleRate) {
  SDL_AudioSpec spec{};
  spec.format = SDL_AUDIO_F32;
  spec.channels = 2;
  spec.freq = sampleRate;
  // The card is asked to take 512 samples at a time, about 11 ms: every sound the game makes is
  // heard one helping after it is asked for, so less would be heard sooner, but Linux's sound
  // servers crackle at half of it. An environment variable of the same name still wins.
  SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
  stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &AudioDevice::callback, this);
  if (!stream_) {
    log::error(std::string("SDL_OpenAudioDeviceStream: ") + SDL_GetError());
    return false;
  }
  SDL_ResumeAudioStreamDevice(stream_);
  return true;
}

void AudioDevice::close() {
  if (stream_) {
    SDL_DestroyAudioStream(stream_);
    stream_ = nullptr;
  }
}

void AudioDevice::setSource(Source source) {
  std::lock_guard lock(mutex_);
  source_ = std::move(source);
}

void SDLCALL AudioDevice::callback(void* userdata, SDL_AudioStream* stream, int additionalAmount, int) {
  auto* self = static_cast<AudioDevice*>(userdata);
  const int frames = additionalAmount / static_cast<int>(sizeof(float) * 2);
  if (frames <= 0) return;
  self->scratch_.resize(static_cast<std::size_t>(frames) * 2);
  {
    std::lock_guard lock(self->mutex_);
    if (self->source_)
      self->source_(self->scratch_.data(), frames);
    else
      std::fill(self->scratch_.begin(), self->scratch_.end(), 0.0f);
  }
  SDL_PutAudioStreamData(stream, self->scratch_.data(), frames * static_cast<int>(sizeof(float) * 2));
}

}  // namespace encore
#endif
