// SPDX-FileCopyrightText: 2019-2023 Connor McLaughlin <stenzek@gmail.com>
// SPDX-License-Identifier: GPL-3.0
// XAudio2 output for Xbox/UWP. Based on the GPL DuckStation XAudio2 backend (removed upstream in 2024),
// adapted to the newer AudioStream interface for Game Vault.

#include "audio_stream.h"

#include "common/assert.h"
#include "common/error.h"
#include "common/log.h"
#include "common/windows_headers.h"

#include <algorithm>
#include <array>
#include <memory>
#include <wrl/client.h>
#include <xaudio2.h>

Log_SetChannel(XAudio2AudioStream);

namespace {
class XAudio2AudioStream final : public AudioStream, private IXAudio2VoiceCallback
{
public:
  XAudio2AudioStream(u32 sample_rate, const AudioStreamParameters& parameters);
  ~XAudio2AudioStream();

  void SetPaused(bool paused) override;

  bool OpenDevice(Error* error);
  void CloseDevice();
  void EnqueueBuffer();

private:
  static constexpr u32 NUM_BUFFERS = 2;
  static constexpr u32 INTERNAL_BUFFER_SIZE = 512;

  ALWAYS_INLINE bool IsOpen() const { return static_cast<bool>(m_xaudio); }

  // Inherited via IXAudio2VoiceCallback
  void __stdcall OnVoiceProcessingPassStart(UINT32 BytesRequired) override {}
  void __stdcall OnVoiceProcessingPassEnd(void) override {}
  void __stdcall OnStreamEnd(void) override {}
  void __stdcall OnBufferStart(void* pBufferContext) override {}
  void __stdcall OnBufferEnd(void* pBufferContext) override;
  void __stdcall OnLoopEnd(void* pBufferContext) override {}
  void __stdcall OnVoiceError(void* pBufferContext, HRESULT Error) override {}

  Microsoft::WRL::ComPtr<IXAudio2> m_xaudio;
  IXAudio2MasteringVoice* m_mastering_voice = nullptr;
  IXAudio2SourceVoice* m_source_voice = nullptr;

  std::array<std::unique_ptr<SampleType[]>, NUM_BUFFERS> m_enqueue_buffers;
  u32 m_enqueue_buffer_size = 0;
  u32 m_current_buffer = 0;
  bool m_com_initialized_by_us = false;
};
} // namespace

XAudio2AudioStream::XAudio2AudioStream(u32 sample_rate, const AudioStreamParameters& parameters)
  : AudioStream(sample_rate, parameters)
{
}

XAudio2AudioStream::~XAudio2AudioStream()
{
  if (IsOpen())
    CloseDevice();

  if (m_com_initialized_by_us)
    CoUninitialize();
}

std::unique_ptr<AudioStream> AudioStream::CreateXAudio2Stream(u32 sample_rate, const AudioStreamParameters& parameters,
                                                              Error* error)
{
  std::unique_ptr<XAudio2AudioStream> stream = std::make_unique<XAudio2AudioStream>(sample_rate, parameters);
  if (!stream->OpenDevice(error))
    stream.reset();

  return stream;
}

bool XAudio2AudioStream::OpenDevice(Error* error)
{
  DebugAssert(!IsOpen());

  HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  m_com_initialized_by_us = SUCCEEDED(hr);
  if (FAILED(hr) && hr != RPC_E_CHANGED_MODE && hr != S_FALSE)
  {
    Error::SetHResult(error, "CoInitializeEx() failed: ", hr);
    return false;
  }

  // UWP links xaudio2.lib directly; the system XAudio2 2.9 is always present on Xbox.
  hr = XAudio2Create(m_xaudio.ReleaseAndGetAddressOf(), 0, XAUDIO2_DEFAULT_PROCESSOR);
  if (FAILED(hr))
  {
    Error::SetHResult(error, "XAudio2Create() failed: ", hr);
    return false;
  }

  hr = m_xaudio->CreateMasteringVoice(&m_mastering_voice, NUM_CHANNELS, m_sample_rate, 0, nullptr);
  if (FAILED(hr))
  {
    Error::SetHResult(error, "CreateMasteringVoice() failed: ", hr);
    return false;
  }

  WAVEFORMATEX wf = {};
  wf.cbSize = sizeof(wf);
  wf.nAvgBytesPerSec = m_sample_rate * NUM_CHANNELS * sizeof(SampleType);
  wf.nBlockAlign = static_cast<WORD>(sizeof(SampleType) * NUM_CHANNELS);
  wf.nChannels = static_cast<WORD>(NUM_CHANNELS);
  wf.nSamplesPerSec = m_sample_rate;
  wf.wBitsPerSample = sizeof(SampleType) * 8;
  wf.wFormatTag = WAVE_FORMAT_PCM;
  hr = m_xaudio->CreateSourceVoice(&m_source_voice, &wf, 0, 1.0f, this);
  if (FAILED(hr))
  {
    Error::SetHResult(error, "CreateSourceVoice() failed: ", hr);
    return false;
  }

  const u32 latency_ms =
    (m_parameters.output_latency_ms == 0) ? m_parameters.buffer_ms : m_parameters.output_latency_ms;
  m_enqueue_buffer_size = std::max<u32>(INTERNAL_BUFFER_SIZE, GetBufferSizeForMS(m_sample_rate, latency_ms));
  DEV_LOG("Allocating {} buffers of {} frames", NUM_BUFFERS, m_enqueue_buffer_size);
  for (u32 i = 0; i < NUM_BUFFERS; i++)
    m_enqueue_buffers[i] = std::make_unique<SampleType[]>(m_enqueue_buffer_size * NUM_CHANNELS);

  BaseInitialize();
  m_paused = false;

  hr = m_source_voice->Start(0, 0);
  if (FAILED(hr))
  {
    Error::SetHResult(error, "Start() failed: ", hr);
    return false;
  }

  for (u32 i = 0; i < NUM_BUFFERS; i++)
    EnqueueBuffer();

  return true;
}

void XAudio2AudioStream::SetPaused(bool paused)
{
  if (m_paused == paused)
    return;

  const HRESULT hr = paused ? m_source_voice->Stop(0, 0) : m_source_voice->Start(0, 0);
  if (FAILED(hr))
    ERROR_LOG("{}() failed: {:08X}", paused ? "Stop" : "Start", static_cast<unsigned>(hr));

  m_paused = paused;
}

void XAudio2AudioStream::CloseDevice()
{
  if (m_source_voice)
  {
    m_source_voice->Stop(0, 0);
    m_source_voice->DestroyVoice();
    m_source_voice = nullptr;
  }
  if (m_mastering_voice)
  {
    m_mastering_voice->DestroyVoice();
    m_mastering_voice = nullptr;
  }

  m_xaudio.Reset();
  m_enqueue_buffers = {};
  m_current_buffer = 0;
  m_paused = true;
}

void XAudio2AudioStream::EnqueueBuffer()
{
  SampleType* samples = m_enqueue_buffers[m_current_buffer].get();
  ReadFrames(samples, m_enqueue_buffer_size);

  XAUDIO2_BUFFER buf = {};
  buf.AudioBytes = static_cast<UINT32>(sizeof(SampleType) * NUM_CHANNELS * m_enqueue_buffer_size);
  buf.pAudioData = reinterpret_cast<const BYTE*>(samples);

  const HRESULT hr = m_source_voice->SubmitSourceBuffer(&buf, nullptr);
  if (FAILED(hr))
    ERROR_LOG("SubmitSourceBuffer() failed: {:08X}", static_cast<unsigned>(hr));

  m_current_buffer = (m_current_buffer + 1) % NUM_BUFFERS;
}

void __stdcall XAudio2AudioStream::OnBufferEnd(void* pBufferContext)
{
  EnqueueBuffer();
}
