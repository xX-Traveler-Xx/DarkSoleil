#include "AudioCapture.h"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <iostream>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>
#include <mutex>
#include <cstring>

#pragma comment(lib, "ole32.lib")

// Отладочная статистика (пакеты, пик): 0 - выключена, 1 - включена
#define DS_SHOW_STATS 0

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
    static std::mutex g_deviceMutex;   // восстановление зовут из разных потоков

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

    std::wstring DeviceName(IMMDevice* dev) {
        std::wstring name;
        IPropertyStore* props = nullptr;
        if (SUCCEEDED(dev->OpenPropertyStore(STGM_READ, &props)) && props) {
            PROPVARIANT var;
            PropVariantInit(&var);
            if (SUCCEEDED(props->GetValue(PKEY_Device_FriendlyName, &var)) && var.vt == VT_LPWSTR) name = var.pwszVal;
            PropVariantClear(&var);
            SafeRelease(props);
        }
        return name;
    }

    std::wstring DeviceId(IMMDevice* dev) {
        std::wstring id;
        LPWSTR raw = nullptr;
        if (dev && SUCCEEDED(dev->GetId(&raw)) && raw) {
            id = raw;
            CoTaskMemFree(raw);
        }
        return id;
    }

    // Первое активное устройство, в имени которого есть part (пустая строка: любое не от VB-Audio)
    IMMDevice* FindDevice(IMMDeviceEnumerator* enumerator, EDataFlow flow, const std::wstring& part) {
        IMMDeviceCollection* list = nullptr;
        if (FAILED(enumerator->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, &list))) return nullptr;
        UINT count = 0;
        list->GetCount(&count);
        IMMDevice* found = nullptr;
        for (UINT i = 0; i < count && !found; ++i) {
            IMMDevice* dev = nullptr;
            if (FAILED(list->Item(i, &dev))) continue;
            const std::wstring name = DeviceName(dev);
            const bool match = part.empty() ? name.find(L"VB-Audio") == std::wstring::npos
                                            : name.find(part) != std::wstring::npos;
            if (match) found = dev;
            else dev->Release();
        }
        SafeRelease(list);
        return found;
    }

    // Вызывается из потока захвата, где COM уже инициализирован
    bool SwitchToVirtualCable(IMMDeviceEnumerator* enumerator) {
        std::lock_guard<std::mutex> lock(g_deviceMutex);
        IMMDevice* cable = FindDevice(enumerator, eRender, L"CABLE Input");
        if (!cable) {
            std::cerr << "  [AUDIO] Устройство 'CABLE Input' не найдено.\n";
            return false;
        }

        IMMDevice* current = nullptr;
        enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &current);
        // Если после прошлого сбоя по умолчанию остался кабель, возвращать будем на другое устройство
        if (current && DeviceName(current).find(L"VB-Audio") != std::wstring::npos) {
            SafeRelease(current);
            current = FindDevice(enumerator, eRender, L"");
        }
        g_savedDefaultRenderId = DeviceId(current);
        SafeRelease(current);

        const bool ok = SetDefaultPlaybackDevice(DeviceId(cable));
        SafeRelease(cable);
        if (ok) std::cout << "  [AUDIO] Вывод звука Windows переключён на CABLE Input.\n";
        return ok;
    }

    void RestoreDefaultPlaybackDevice() {
        std::lock_guard<std::mutex> lock(g_deviceMutex);
        if (g_savedDefaultRenderId.empty()) return;
        HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        bool didInit = SUCCEEDED(hrCo);

        if (SetDefaultPlaybackDevice(g_savedDefaultRenderId)) {
            std::cout << "  [AUDIO] Вывод звука Windows возвращён на динамики.\n";
        }
        g_savedDefaultRenderId.clear();

        if (didInit) CoUninitialize();
    }

    // ---------- Ресемплер в 44100 Гц (windowed sinc, 32 отвода) ----------
    class Resampler {
    public:
        void Init(uint32_t inRate) {
            constexpr double PI = 3.14159265358979323846;
            m_step = double(inRate) / 44100.0;
            const double cutoff = 0.93 * (std::min)(1.0, 44100.0 / inRate);
            m_table.resize((PHASES + 1) * TAPS);
            for (int p = 0; p <= PHASES; ++p) {
                double sum = 0.0, row[TAPS];
                for (int t = 0; t < TAPS; ++t) {
                    const double x = t - (TAPS / 2 - 1) - double(p) / PHASES;
                    const double a = PI * cutoff * x;
                    const double sinc = (std::abs(a) < 1e-9) ? 1.0 : std::sin(a) / a;
                    const double w = 0.42 + 0.5 * std::cos(2 * PI * x / TAPS) + 0.08 * std::cos(4 * PI * x / TAPS);
                    row[t] = sinc * w;
                    sum += row[t];
                }
                for (int t = 0; t < TAPS; ++t) m_table[p * TAPS + t] = float(row[t] / sum);
            }
            m_input.assign(TAPS * 2, 0.0f);
            m_pos = 0.0;
        }

        // in: стерео float, out: стерео int16 44100 Гц
        void Process(const std::vector<float>& in, std::vector<int16_t>& out) {
            out.clear();
            m_input.insert(m_input.end(), in.begin(), in.end());
            const size_t frames = m_input.size() / 2;
            while (size_t(m_pos) + TAPS < frames) {
                const size_t base = size_t(m_pos);
                const double phase = (m_pos - base) * PHASES;
                const int p = int(phase);
                const float mix = float(phase - p);
                float left = 0.0f, right = 0.0f;
                for (int t = 0; t < TAPS; ++t) {
                    const float c = m_table[p * TAPS + t] * (1.0f - mix) + m_table[(p + 1) * TAPS + t] * mix;
                    left += m_input[(base + t) * 2] * c;
                    right += m_input[(base + t) * 2 + 1] * c;
                }
                out.push_back(int16_t(std::clamp(left * 32767.0f, -32768.0f, 32767.0f)));
                out.push_back(int16_t(std::clamp(right * 32767.0f, -32768.0f, 32767.0f)));
                m_pos += m_step;
            }
            const size_t used = (std::min)(size_t(m_pos), frames);
            m_input.erase(m_input.begin(), m_input.begin() + used * 2);
            m_pos -= double(used);
        }

    private:
        static constexpr int TAPS = 32;
        static constexpr int PHASES = 512;
        std::vector<float> m_table, m_input;
        double m_step = 1.0, m_pos = 0.0;
    };

    // Любой формат микшера (float32 или PCM 16/24/32) в стерео float
    void ToStereoFloat(const BYTE* data, UINT32 frames, const WAVEFORMATEX& f, bool isFloat, std::vector<float>& out) {
        out.assign(size_t(frames) * 2, 0.0f);
        if (!data) return;
        const int bytes = f.wBitsPerSample / 8;
        for (UINT32 i = 0; i < frames; ++i) {
            for (int ch = 0; ch < 2; ++ch) {
                const int src = (std::min)(ch, int(f.nChannels) - 1);   // берём первые два канала
                const BYTE* p = data + size_t(i) * f.nBlockAlign + size_t(src) * bytes;
                float v = 0.0f;
                if (isFloat) {
                    std::memcpy(&v, p, 4);
                }
                else {
                    uint32_t raw = 0;
                    std::memcpy(reinterpret_cast<BYTE*>(&raw) + (4 - bytes), p, bytes);
                    v = float(int32_t(raw)) / 2147483648.0f;
                }
                out[size_t(i) * 2 + ch] = v;
            }
        }
    }

    struct CableCapture {
        IAudioClient* client = nullptr;
        IAudioCaptureClient* capture = nullptr;
        WAVEFORMATEX* format = nullptr;
        bool isFloat = false;

        bool Check(HRESULT hr, const char* step) {
            if (SUCCEEDED(hr)) return true;
            std::cerr << "  [AUDIO] " << step << ": ошибка 0x" << std::hex << hr << std::dec << "\n";
            return false;
        }

        // Формат берём у самой Windows и не меняем: тогда нечему быть "неверным параметром"
        bool Open(IMMDevice* device) {
            Close();
            if (!Check(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                    reinterpret_cast<void**>(&client)), "Activate")) return false;
            if (!Check(client->GetMixFormat(&format), "GetMixFormat")) return false;

            DWORD tag = format->wFormatTag;
            if (tag == WAVE_FORMAT_EXTENSIBLE) {
                tag = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(format)->SubFormat.Data1;
            }
            isFloat = (tag == 3);   // 3 = IEEE float, 1 = PCM
            const int bits = format->wBitsPerSample;
            if (!(isFloat && bits == 32) && !(tag == 1 && (bits == 16 || bits == 24 || bits == 32))) {
                std::cerr << "  [AUDIO] Неизвестный формат кабеля.\n";
                return false;
            }

            if (!Check(client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 2000000, 0, format, nullptr), "Initialize")) return false;
            if (!Check(client->GetService(__uuidof(IAudioCaptureClient),
                    reinterpret_cast<void**>(&capture)), "GetService")) return false;
            return Check(client->Start(), "Start");
        }

        void Close() {
            if (client) client->Stop();
            SafeRelease(capture);
            SafeRelease(client);
            if (format) { CoTaskMemFree(format); format = nullptr; }
        }
    };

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
        if (m_available >= MAX_BUFFER_SAMPLES) {       // выбрасываем самое старое
            m_readPos = (m_readPos + 1) % MAX_BUFFER_SAMPLES;
            --m_available;
        }

        const float scaled = std::round(static_cast<float>(samples[i]) * gain);
        const int32_t clamped = std::clamp(static_cast<int32_t>(scaled), -32768, 32767);
        m_ringBuffer[m_writePos] = static_cast<int16_t>(clamped);
        m_writePos = (m_writePos + 1) % MAX_BUFFER_SAMPLES;
        ++m_available;
    }

    // Задержка не больше ~150 мс
    constexpr size_t MAX_BACKLOG = 44100 * 2 * 150 / 1000;
    if (m_available > MAX_BACKLOG) {
        const size_t drop = (m_available - MAX_BACKLOG) & ~size_t(1);
        m_readPos = (m_readPos + drop) % MAX_BUFFER_SAMPLES;
        m_available -= drop;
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
    // Только полная порция: BtCore кодирует целые кадры и читает буфер до конца
    if (m_available < maxSamples) {
        outSamples.clear();
        return 0;
    }
    const size_t toRead = maxSamples;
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
    const bool comInit = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* cableOut = nullptr;
    IMMDevice* cableIn = nullptr;
    IAudioEndpointVolume* volume = nullptr;
    DWORD hwSupport = 0;
    CableCapture cable;
    Resampler resampler;

    auto cleanup = [&]() {
        RestoreDefaultPlaybackDevice();
        cable.Close();
        SafeRelease(volume);
        SafeRelease(cableIn);
        SafeRelease(cableOut);
        SafeRelease(enumerator);
        if (comInit) CoUninitialize();
    };

    bool ok = SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator)));
    if (ok) {
        // Ровно "CABLE Output": у 16-канального имя "CABLE Out 16ch"
        cableOut = FindDevice(enumerator, eCapture, L"CABLE Output");
        cableIn = FindDevice(enumerator, eRender, L"CABLE Input");
        if (!cableOut) std::cerr << "  [AUDIO] Устройство 'CABLE Output' не найдено.\n";
        ok = cableOut && cable.Open(cableOut) && SwitchToVirtualCable(enumerator);
    }
    if (!ok) {
        cleanup();
        m_initDone.store(true);
        return;
    }

    resampler.Init(cable.format->nSamplesPerSec);
    std::cout << "  [AUDIO] Захват CABLE Output: " << cable.format->nSamplesPerSec << " Гц, "
        << cable.format->nChannels << " кан., " << cable.format->wBitsPerSample << " бит -> 44100 Гц Stereo\n";

    if (cableIn && SUCCEEDED(cableIn->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr,
            reinterpret_cast<void**>(&volume)))) {
        volume->QueryHardwareSupport(&hwSupport);
    }
    const bool applyVolume = volume && (hwSupport & ENDPOINT_HARDWARE_SUPPORT_VOLUME);
    std::cout << (applyVolume ? "  [VOL] Громкость CABLE Input применяет DarkSoleil.\n"
                              : "  [VOL] Громкость CABLE Input уже применяет сама Windows.\n");
    m_volumeScale.store(1.0f);
    m_initOk.store(true);
    m_initDone.store(true);

    std::vector<float> stereo;
    std::vector<int16_t> pcm;
    unsigned packets = 0;
    int peak = 0;
    ULONGLONG lastReport = GetTickCount64();

    while (m_running.load()) {
        Sleep(5);

        if (applyVolume) {
            float db = 0.0f, scalar = 1.0f;
            BOOL muted = FALSE;
            if (SUCCEEDED(volume->GetMasterVolumeLevel(&db)) &&
                SUCCEEDED(volume->GetMasterVolumeLevelScalar(&scalar))) {
                volume->GetMute(&muted);
                m_volumeScale.store((muted || scalar <= 0.0f) ? 0.0f : std::pow(10.0f, db / 20.0f));
            }
        }

        UINT32 next = 0;
        HRESULT hr = cable.capture ? S_OK : E_FAIL;
        while (SUCCEEDED(hr) && SUCCEEDED(hr = cable.capture->GetNextPacketSize(&next)) && next > 0) {
            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD flags = 0;
            hr = cable.capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr);
            if (FAILED(hr)) break;
            ToStereoFloat((flags & AUDCLNT_BUFFERFLAGS_SILENT) ? nullptr : data, frames,
                *cable.format, cable.isFloat, stereo);
            cable.capture->ReleaseBuffer(frames);

            resampler.Process(stereo, pcm);
#if DS_SHOW_STATS
            for (int16_t v : pcm) peak = (std::max)(peak, std::abs(int(v)));
#endif
            PushSamples(pcm.data(), pcm.size());
            ++packets;
        }

        // Формат кабеля сменили или устройство пропало: открываем заново
        if (FAILED(hr)) {
            std::cerr << "  [AUDIO] Захват прерван, переоткрываю CABLE Output...\n";
            Sleep(1000);
            if (cable.Open(cableOut)) resampler.Init(cable.format->nSamplesPerSec);
            else cable.Close();
        }

        const ULONGLONG now = GetTickCount64();
        if (now - lastReport >= 2000) {
#if DS_SHOW_STATS
            std::cout << "  [CAPTURE] пакетов: " << packets << " | пик: " << peak << " / 32767"
                << " | усиление: " << int(m_volumeScale.load() * 100.0f + 0.5f) << "%\n";
#endif
            packets = 0;
            peak = 0;
            lastReport = now;
        }
    }

    cleanup();
}
