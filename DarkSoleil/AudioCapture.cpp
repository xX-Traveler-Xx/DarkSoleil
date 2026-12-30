#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#include "miniaudio.h"

#include "AudioCapture.h"
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <iostream>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

namespace {

    template <typename T>
    void SafeRelease(T*& ptr) {
        if (ptr) {
            ptr->Release();
            ptr = nullptr;
        }
    }

    struct CaptureSink {
        AudioCapture* owner = nullptr;
        ma_data_converter converter{};
        bool hasConverter = false;
        std::atomic<uint64_t> activeFrames{ 0 };
        std::atomic<uint64_t> totalCallbacks{ 0 };
        std::atomic<int16_t> lastPeak{ 0 };
    };

    void OnAudio(ma_device* pDevice, void* /*pOutput*/, const void* pInput, ma_uint32 frameCount) {
        auto* sink = static_cast<CaptureSink*>(pDevice->pUserData);
        if (!sink || !sink->owner) return;

        sink->totalCallbacks.fetch_add(1, std::memory_order_relaxed);
        if (!pInput || frameCount == 0) return;

        std::vector<int16_t> converted;
        const int16_t* samples = nullptr;
        size_t totalSamples = 0;

        if (sink->hasConverter) {
            ma_uint64 outFrames = 0;
            ma_data_converter_get_expected_output_frame_count(&sink->converter, frameCount, &outFrames);
            outFrames += 16;
            converted.resize(static_cast<size_t>(outFrames) * 2);
            ma_uint64 inCount = frameCount;
            ma_uint64 outCount = outFrames;
            if (ma_data_converter_process_pcm_frames(&sink->converter, pInput, &inCount, converted.data(), &outCount) == MA_SUCCESS) {
                samples = converted.data();
                totalSamples = static_cast<size_t>(outCount) * 2;
            }
        }
        else {
            samples = static_cast<const int16_t*>(pInput);
            totalSamples = static_cast<size_t>(frameCount) * 2;
        }

        if (!samples || totalSamples == 0) return;

        int16_t peak = 0;
        for (size_t i = 0; i < totalSamples; ++i) {
            const int v = std::abs(static_cast<int>(samples[i]));
            if (v > peak) peak = static_cast<int16_t>(v);
        }

        if (peak > 8) {
            sink->activeFrames.fetch_add(totalSamples / 2, std::memory_order_relaxed);
            int16_t prev = sink->lastPeak.load(std::memory_order_relaxed);
            while (peak > prev && !sink->lastPeak.compare_exchange_weak(prev, peak, std::memory_order_relaxed)) {}
        }

        sink->owner->PushSamples(samples, totalSamples);
    }

    bool TryGetMasterVolume(float& outScalar, bool& outMuted) {
        HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        bool didInit = SUCCEEDED(hrCo);

        IMMDeviceEnumerator* enumerator = nullptr;
        IMMDevice* device = nullptr;
        IAudioEndpointVolume* endpoint = nullptr;
        bool ok = false;

        if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
            __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator)))) {
            if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &device))) {
                if (SUCCEEDED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL,
                    nullptr, reinterpret_cast<void**>(&endpoint)))) {
                    BOOL muted = FALSE;
                    float level = 1.0f;
                    if (SUCCEEDED(endpoint->GetMute(&muted)) &&
                        SUCCEEDED(endpoint->GetMasterVolumeLevelScalar(&level))) {
                        outMuted = (muted != FALSE);
                        outScalar = level;
                        ok = true;
                    }
                }
            }
        }

        SafeRelease(endpoint);
        SafeRelease(device);
        SafeRelease(enumerator);
        if (didInit) CoUninitialize();
        return ok;
    }

    bool SetMasterMute(bool mute) {
        HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        bool didInit = SUCCEEDED(hrCo);

        IMMDeviceEnumerator* enumerator = nullptr;
        IMMDevice* device = nullptr;
        IAudioEndpointVolume* endpoint = nullptr;
        bool ok = false;

        if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
            __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator)))) {
            if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &device))) {
                if (SUCCEEDED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL,
                    nullptr, reinterpret_cast<void**>(&endpoint)))) {
                    ok = SUCCEEDED(endpoint->SetMute(mute ? TRUE : FALSE, nullptr));
                }
            }
        }

        SafeRelease(endpoint);
        SafeRelease(device);
        SafeRelease(enumerator);
        if (didInit) CoUninitialize();
        return ok;
    }

} // namespace

AudioCapture::AudioCapture() {
    m_ringBuffer.resize(MAX_BUFFER_SAMPLES, 0);
}

AudioCapture::~AudioCapture() {
    Stop();
}

void AudioCapture::PushSamples(const int16_t* samples, size_t count) {
    if (!samples || count == 0) return;

    float gain = m_volumeScale.load(std::memory_order_relaxed);
    gain = std::clamp(gain, 0.0f, 1.0f);

    std::lock_guard<std::mutex> lock(m_bufferMutex);
    for (size_t i = 0; i < count; ++i) {
        if (m_available >= MAX_BUFFER_SAMPLES) break;

        const float scaled = std::round(static_cast<float>(samples[i]) * gain);
        const int32_t clamped = std::clamp(static_cast<int32_t>(scaled), -32768, 32767);
        m_ringBuffer[m_writePos] = static_cast<int16_t>(clamped);
        m_writePos = (m_writePos + 1) % MAX_BUFFER_SAMPLES;
        ++m_available;
    }
}
bool AudioCapture::Start() {
    if (m_running.load()) return true;

    m_readPos = 0;
    m_writePos = 0;
    m_available = 0;
    m_initOk.store(false);
    m_initDone.store(false);
    m_running.store(true);

    m_captureThread = std::thread(&AudioCapture::CaptureLoop, this);

    for (int i = 0; i < 60 && !m_initDone.load(); ++i) {
        Sleep(25);
    }

    if (!m_initOk.load()) {
        std::cerr << "  [WARN] Захват звука не запустился, но соединение с наушниками сохранено.\n";
        return false;
    }
    return true;
}

void AudioCapture::Stop() {
    if (m_running.exchange(false)) {
        if (m_captureThread.joinable()) {
            m_captureThread.join();
        }
    }
}

size_t AudioCapture::PopSamples(std::vector<int16_t>& outSamples, size_t maxSamples) {
    std::lock_guard<std::mutex> lock(m_bufferMutex);
    const size_t toRead = (std::min)(maxSamples, m_available);
    outSamples.resize(toRead);

    for (size_t i = 0; i < toRead; ++i) {
        outSamples[i] = m_ringBuffer[m_readPos];
        m_readPos = (m_readPos + 1) % MAX_BUFFER_SAMPLES;
    }
    m_available -= toRead;
    return toRead;
}

void AudioCapture::MuteSpeakers() {
    if (m_speakersMutedByUs.load()) return;

    float level = 1.0f;
    bool alreadyMuted = false;
    if (!TryGetMasterVolume(level, alreadyMuted)) return;

    m_savedSystemMute.store(alreadyMuted);
    if (!alreadyMuted && SetMasterMute(true)) {
        m_speakersMutedByUs.store(true);
        std::cout << "  [VOL] Динамики ПК приглушены на время работы DarkSoleil.\n";
    }
}

void AudioCapture::RestoreSpeakers() {
    if (!m_speakersMutedByUs.exchange(false)) return;
    if (!m_savedSystemMute.load()) {
        SetMasterMute(false);
        std::cout << "  [VOL] Звук динамиков ПК восстановлен.\n";
    }
}

void AudioCapture::CaptureLoop() {
    const ma_backend backends[] = { ma_backend_wasapi };
    ma_context context{};
    if (ma_context_init(backends, 1, nullptr, &context) != MA_SUCCESS) {
        std::cerr << "  [AUDIO] Не удалось инициализировать WASAPI.\n";
        m_initDone.store(true);
        return;
    }

    ma_device_info* pPlaybackInfos = nullptr;
    ma_uint32 playbackCount = 0;
    if (ma_context_get_devices(&context, &pPlaybackInfos, &playbackCount, nullptr, nullptr) != MA_SUCCESS || playbackCount == 0) {
        std::cerr << "  [AUDIO] Устройства воспроизведения не найдены.\n";
        ma_context_uninit(&context);
        m_initDone.store(true);
        return;
    }

    struct OutputInfo {
        ma_device_id id;
        std::string name;
        bool isDefault;
    };
    std::vector<OutputInfo> outputs;
    size_t defaultIdx = 0;
    for (ma_uint32 i = 0; i < playbackCount; ++i) {
        OutputInfo info{ pPlaybackInfos[i].id, pPlaybackInfos[i].name, pPlaybackInfos[i].isDefault != MA_FALSE };
        if (info.isDefault) defaultIdx = outputs.size();
        outputs.push_back(std::move(info));
    }

    CaptureSink sink{};
    sink.owner = this;

    ma_device device{};
    bool deviceOpen = false;
    size_t currentIdx = defaultIdx;

    auto openDevice = [&](size_t i) -> bool {
        if (sink.hasConverter) {
            ma_data_converter_uninit(&sink.converter, nullptr);
            sink.hasConverter = false;
        }

        ma_device_config config = ma_device_config_init(ma_device_type_loopback);
        if (!outputs[i].isDefault) {
            config.playback.pDeviceID = &outputs[i].id;
        }

        config.capture.format = ma_format_unknown;
        config.capture.channels = 0;
        config.sampleRate = 0;
        config.dataCallback = OnAudio;
        config.pUserData = &sink;

        ma_result result = ma_device_init(&context, &config, &device);
        if (result != MA_SUCCESS) {
            std::cerr << "  [AUDIO] Не открылось: " << outputs[i].name << " (" << ma_result_description(result) << ")\n";
            return false;
        }

        ma_data_converter_config convCfg = ma_data_converter_config_init(
            device.capture.format, ma_format_s16,
            device.capture.channels, 2,
            device.sampleRate, 44100
        );
        if (ma_data_converter_init(&convCfg, nullptr, &sink.converter) == MA_SUCCESS) {
            sink.hasConverter = true;
        }

        if (ma_device_start(&device) != MA_SUCCESS) {
            ma_device_uninit(&device);
            return false;
        }
        std::cout << "  [AUDIO] Слушаю устройство: " << outputs[i].name
            << " (" << device.sampleRate << " Гц -> 44100 Гц)\n";
        return true;
        };

    for (size_t attempt = 0; attempt < outputs.size(); ++attempt) {
        const size_t idx = (defaultIdx + attempt) % outputs.size();
        if (openDevice(idx)) {
            currentIdx = idx;
            deviceOpen = true;
            break;
        }
    }

    if (!deviceOpen) {
        ma_context_uninit(&context);
        m_initDone.store(true);
        return;
    }

    m_initOk.store(true);
    m_initDone.store(true);

    bool everHeardAudio = false;
    auto lastSignalTime = std::chrono::steady_clock::now();
    auto lastLogTime = std::chrono::steady_clock::now();

    while (m_running.load()) {
        Sleep(100);

        float level = 1.0f;
        bool muted = false;
        if (TryGetMasterVolume(level, muted)) {
            m_volumeScale.store(level, std::memory_order_relaxed);
        }

        const auto now = std::chrono::steady_clock::now();
        const uint64_t frames = sink.activeFrames.exchange(0, std::memory_order_relaxed);
        const int16_t peak = sink.lastPeak.exchange(0, std::memory_order_relaxed);

        if (frames > 0) {
            lastSignalTime = now;
            if (!everHeardAudio) {
                everHeardAudio = true;
                std::cout << "  [AUDIO] Сигнал обнаружен (пик: " << peak << " / 32767)! Передаю в наушники.\n";
                MuteSpeakers();
            }
        }

        if (std::chrono::duration_cast<std::chrono::seconds>(now - lastLogTime).count() >= 3) {
            lastLogTime = now;
            std::cout << "  [CAPTURE] Устройство: " << outputs[currentIdx].name
                << " | Активных сэмплов: " << frames << " | Пик: " << peak << "\n";
        }

        if (outputs.size() > 1 && std::chrono::duration_cast<std::chrono::seconds>(now - lastSignalTime).count() >= 4) {
            ma_device_uninit(&device);
            everHeardAudio = false;
            lastSignalTime = now;
            for (size_t step = 1; step <= outputs.size(); ++step) {
                const size_t nextIdx = (currentIdx + step) % outputs.size();
                if (openDevice(nextIdx)) {
                    currentIdx = nextIdx;
                    break;
                }
            }
        }
    }

    RestoreSpeakers();
    ma_device_uninit(&device);
    ma_context_uninit(&context);
}
