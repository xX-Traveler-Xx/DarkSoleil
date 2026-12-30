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
#include <functiondiscoverykeys_devpkey.h>
#include <iostream>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

// Скрытый системный COM-интерфейс Windows для переключения устройства воспроизведения по умолчанию
interface DECLSPEC_UUID("f8679f50-850a-41cf-9c72-430f290290c8")
IPolicyConfig : public IUnknown{
public:
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat(PCWSTR, WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat(PCWSTR, INT, WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE ResetDeviceFormat(PCWSTR) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat(PCWSTR, WAVEFORMATEX*, WAVEFORMATEX*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod(PCWSTR, INT, PINT64, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod(PCWSTR, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetShareMode(PCWSTR, struct DeviceShareMode*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetShareMode(PCWSTR, struct DeviceShareMode*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue(PCWSTR, BOOL, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPropertyValue(PCWSTR, BOOL, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR wszDeviceId, ERole role) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEndpointVisibility(PCWSTR, INT) = 0;
};

class DECLSPEC_UUID("870af99c-171d-4f9e-af0d-e63df40c2bc9") CPolicyConfigClient;

namespace {

    static std::wstring g_savedDefaultRenderId;

    template <typename T>
    void SafeRelease(T*& ptr) {
        if (ptr) {
            ptr->Release();
            ptr = nullptr;
        }
    }

    bool SetDefaultPlaybackDevice(const std::wstring& deviceId) {
        if (deviceId.empty()) return false;
        IPolicyConfig* pPolicyConfig = nullptr;
        HRESULT hr = CoCreateInstance(__uuidof(CPolicyConfigClient), nullptr, CLSCTX_ALL,
            __uuidof(IPolicyConfig), reinterpret_cast<void**>(&pPolicyConfig));
        if (FAILED(hr) || !pPolicyConfig) return false;

        pPolicyConfig->SetDefaultEndpoint(deviceId.c_str(), eConsole);
        pPolicyConfig->SetDefaultEndpoint(deviceId.c_str(), eMultimedia);
        pPolicyConfig->SetDefaultEndpoint(deviceId.c_str(), eCommunications);
        pPolicyConfig->Release();
        return true;
    }

    void SwitchToVirtualCable() {
        HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        bool didInit = SUCCEEDED(hrCo);

        IMMDeviceEnumerator* enumerator = nullptr;
        IMMDevice* defaultDev = nullptr;
        IMMDeviceCollection* collection = nullptr;

        if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
            __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator)))) {

            // Запоминаем текущее устройство вывода по умолчанию (например, Realtek)
            if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &defaultDev)) && defaultDev) {
                LPWSTR idStr = nullptr;
                if (SUCCEEDED(defaultDev->GetId(&idStr)) && idStr) {
                    g_savedDefaultRenderId = idStr;
                    CoTaskMemFree(idStr);
                }
                SafeRelease(defaultDev);
            }

            // Ищем CABLE Input среди устройств воспроизведения и переключаем вывод на него
            if (SUCCEEDED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &collection)) && collection) {
                UINT count = 0;
                collection->GetCount(&count);
                for (UINT i = 0; i < count; ++i) {
                    IMMDevice* dev = nullptr;
                    if (SUCCEEDED(collection->Item(i, &dev)) && dev) {
                        IPropertyStore* props = nullptr;
                        if (SUCCEEDED(dev->OpenPropertyStore(STGM_READ, &props)) && props) {
                            PROPVARIANT varName;
                            PropVariantInit(&varName);
                            if (SUCCEEDED(props->GetValue(PKEY_Device_FriendlyName, &varName)) && varName.vt == VT_LPWSTR) {
                                std::wstring name = varName.pwszVal;
                                if (name.find(L"CABLE Input") != std::wstring::npos) {
                                    LPWSTR cableId = nullptr;
                                    if (SUCCEEDED(dev->GetId(&cableId)) && cableId) {
                                        if (g_savedDefaultRenderId != cableId && SetDefaultPlaybackDevice(cableId)) {
                                            std::cout << "  [AUDIO] Вывод звука Windows переключён на CABLE Input.\n";
                                        }
                                        CoTaskMemFree(cableId);
                                    }
                                    PropVariantClear(&varName);
                                    SafeRelease(props);
                                    SafeRelease(dev);
                                    break;
                                }
                            }
                            PropVariantClear(&varName);
                            SafeRelease(props);
                        }
                        SafeRelease(dev);
                    }
                }
                SafeRelease(collection);
            }
            SafeRelease(enumerator);
        }

        if (didInit) CoUninitialize();
    }

    void RestoreDefaultPlaybackDevice() {
        if (g_savedDefaultRenderId.empty()) return;
        HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        bool didInit = SUCCEEDED(hrCo);

        if (SetDefaultPlaybackDevice(g_savedDefaultRenderId)) {
            std::cout << "  [AUDIO] Вывод звука Windows возвращён на динамики.\n";
        }
        g_savedDefaultRenderId.clear();

        if (didInit) CoUninitialize();
    }

    struct CaptureSink {
        AudioCapture* owner = nullptr;
        std::atomic<uint64_t> activeFrames{ 0 };
        std::atomic<int16_t> lastPeak{ 0 };
    };

    void OnAudio(ma_device* pDevice, void* /*pOutput*/, const void* pInput, ma_uint32 frameCount) {
        auto* sink = static_cast<CaptureSink*>(pDevice->pUserData);
        if (!sink || !sink->owner || !pInput || frameCount == 0) return;

        const auto* samples = static_cast<const int16_t*>(pInput);
        const size_t totalSamples = static_cast<size_t>(frameCount) * 2;

        int16_t peak = 0;
        for (size_t i = 0; i < totalSamples; ++i) {
            const int v = std::abs(static_cast<int>(samples[i]));
            if (v > peak) peak = static_cast<int16_t>(v);
        }

        if (peak > 8) {
            sink->activeFrames.fetch_add(frameCount, std::memory_order_relaxed);
            int16_t prev = sink->lastPeak.load(std::memory_order_relaxed);
            while (peak > prev && !sink->lastPeak.compare_exchange_weak(prev, peak, std::memory_order_relaxed)) {}
        }

        sink->owner->PushSamples(samples, totalSamples);
    }

    bool TryGetMasterVolume(float& outScalar) {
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
                    float level = 1.0f;
                    if (SUCCEEDED(endpoint->GetMasterVolumeLevelScalar(&level))) {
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
        std::cerr << "  [WARN] Захват звука не запустился, но соединение с наушниками удержано!\n";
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
    RestoreDefaultPlaybackDevice();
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

void AudioCapture::MuteSpeakers() {}
void AudioCapture::RestoreSpeakers() {
    RestoreDefaultPlaybackDevice();
}
void AudioCapture::CaptureLoop() {
    // Автоматически переключаем звук Windows на CABLE Input
    SwitchToVirtualCable();

    ma_context context{};
    if (ma_context_init(nullptr, 0, nullptr, &context) != MA_SUCCESS) {
        std::cerr << "  [AUDIO] Не удалось инициализировать аудиоконтекст.\n";
        RestoreDefaultPlaybackDevice();
        m_initDone.store(true);
        return;
    }

    ma_device_info* pCaptureInfos = nullptr;
    ma_uint32 captureCount = 0;
    if (ma_context_get_devices(&context, nullptr, nullptr, &pCaptureInfos, &captureCount) != MA_SUCCESS || captureCount == 0) {
        std::cerr << "  [AUDIO] Устройства захвата не найдены.\n";
        ma_context_uninit(&context);
        RestoreDefaultPlaybackDevice();
        m_initDone.store(true);
        return;
    }

    int cableIdx = -1;
    for (ma_uint32 i = 0; i < captureCount; ++i) {
        std::string devName = pCaptureInfos[i].name;
        if (devName.find("CABLE Output") != std::string::npos || devName.find("VB-Audio") != std::string::npos) {
            cableIdx = static_cast<int>(i);
            break;
        }
    }

    if (cableIdx < 0) {
        std::cerr << "  [AUDIO] Виртуальный кабель 'CABLE Output' не найден! Перезагрузите ПК после установки VB-Cable.\n";
        ma_context_uninit(&context);
        RestoreDefaultPlaybackDevice();
        m_initDone.store(true);
        return;
    }

    CaptureSink sink{};
    sink.owner = this;

    ma_device_config config = ma_device_config_init(ma_device_type_capture);
    config.capture.pDeviceID = &pCaptureInfos[cableIdx].id;
    config.capture.format = ma_format_s16;
    config.capture.channels = 2;
    config.sampleRate = 44100;
    config.dataCallback = OnAudio;
    config.pUserData = &sink;

    ma_device device{};
    ma_result result = ma_device_init(&context, &config, &device);
    if (result != MA_SUCCESS) {
        std::cerr << "  [AUDIO] Ошибка открытия CABLE Output: " << ma_result_description(result) << "\n";
        ma_context_uninit(&context);
        RestoreDefaultPlaybackDevice();
        m_initDone.store(true);
        return;
    }

    if (ma_device_start(&device) != MA_SUCCESS) {
        ma_device_uninit(&device);
        ma_context_uninit(&context);
        RestoreDefaultPlaybackDevice();
        m_initDone.store(true);
        return;
    }

    std::cout << "  [AUDIO] Захват через виртуальный кабель запущен (44100 Гц Stereo)!\n";
    m_initOk.store(true);
    m_initDone.store(true);

    auto lastLogTime = std::chrono::steady_clock::now();

    while (m_running.load()) {
        Sleep(100);

        float level = 1.0f;
        if (TryGetMasterVolume(level)) {
            m_volumeScale.store(level, std::memory_order_relaxed);
        }

        const auto now = std::chrono::steady_clock::now();
        const uint64_t frames = sink.activeFrames.exchange(0, std::memory_order_relaxed);
        const int16_t peak = sink.lastPeak.exchange(0, std::memory_order_relaxed);

        if (std::chrono::duration_cast<std::chrono::seconds>(now - lastLogTime).count() >= 3) {
            lastLogTime = now;
            std::cout << "  [CAPTURE] CABLE Output | Активных сэмплов: " << frames << " | Пик: " << peak << "\n";
        }
    }

    ma_device_uninit(&device);
    ma_context_uninit(&context);
    RestoreDefaultPlaybackDevice();
}
