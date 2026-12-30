#include "AudioCapture.h"
#include <endpointvolume.h>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>

// miniaudio (https://github.com/mackron/miniaudio), лицензия: public domain / MIT-0
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#pragma comment(lib, "ole32.lib")

namespace {

template <typename T>
void SafeRelease(T*& p) {
    if (p) { p->Release(); p = nullptr; }
}

// ================= Управление динамиками ПК =================
std::mutex g_volMutex;
IAudioEndpointVolume* g_volume = nullptr;
BOOL g_savedMute = FALSE;
bool g_muteOwned = false;       // Mute включили мы и обязаны вернуть
bool g_shutdown = false;        // идёт выход, повторно не глушить
std::atomic<int> g_initState{ 0 };   // 0 = ждём, 1 = захват запущен, -1 = ошибка

void MuteSpeakers() {
    std::lock_guard<std::mutex> lock(g_volMutex);
    if (!g_volume || g_shutdown) return;
    BOOL now = FALSE;
    if (FAILED(g_volume->GetMute(&now))) return;
    if (!g_muteOwned) {
        g_savedMute = now;
        g_muteOwned = true;
        std::cout << "  [VOL] Динамики ПК заглушены (при выходе верну как было).\n";
    }
    // Клавиши громкости в Windows сами снимают Mute, поэтому включаем обратно
    if (!now) g_volume->SetMute(TRUE, nullptr);
}

void RestoreSpeakers() {
    std::lock_guard<std::mutex> lock(g_volMutex);
    if (g_volume && g_muteOwned) {
        g_volume->SetMute(g_savedMute, nullptr);
        g_muteOwned = false;
        std::cout << "  [VOL] Состояние динамиков восстановлено.\n";
    }
}

// Регистрируется позже обработчика из main.cpp, поэтому вызывается РАНЬШЕ него
BOOL WINAPI RestoreOnConsoleEvent(DWORD) {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    {
        std::lock_guard<std::mutex> lock(g_volMutex);
        g_shutdown = true;
    }
    RestoreSpeakers();
    if (SUCCEEDED(hr)) CoUninitialize();
    return FALSE; // дальше работает обработчик main.cpp
}

using DataSink = std::function<void(const int16_t*, uint32_t)>;

void OnAudio(ma_device* dev, void*, const void* input, ma_uint32 frames) {
    if (input) (*static_cast<DataSink*>(dev->pUserData))(static_cast<const int16_t*>(input), frames);
}

// miniaudio отдаёт имена в UTF-8, консоль работает в 1251
std::string ToConsole(const char* utf8) {
    wchar_t wide[512] = {};
    char out[512] = {};
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wide, 511);
    WideCharToMultiByte(1251, 0, wide, -1, out, 511, nullptr, nullptr);
    return out;
}

} // namespace
AudioCapture::AudioCapture() {
    m_ringBuffer.resize(MAX_BUFFER_SAMPLES, 0);
}

AudioCapture::~AudioCapture() {
    Stop();
}

bool AudioCapture::Start() {
    if (m_running.load()) return true;
    if (m_captureThread.joinable()) m_captureThread.join();

    m_readPos = 0;
    m_writePos = 0;
    m_available = 0;
    {
        std::lock_guard<std::mutex> lock(g_volMutex);
        g_shutdown = false;
    }
    g_initState.store(0);
    m_running.store(true);
    SetConsoleCtrlHandler(RestoreOnConsoleEvent, TRUE);
    m_captureThread = std::thread(&AudioCapture::CaptureLoop, this);

    while (g_initState.load() == 0) Sleep(10);
    if (g_initState.load() < 0) {
        Stop();
        return false;
    }
    return true;
}

void AudioCapture::Stop() {
    m_running.store(false);
    if (m_captureThread.joinable()) {
        m_captureThread.join();
    }
    SetConsoleCtrlHandler(RestoreOnConsoleEvent, FALSE);
}

size_t AudioCapture::PopSamples(std::vector<int16_t>& outSamples, size_t maxSamples) {
    std::lock_guard<std::mutex> lock(m_bufferMutex);
    // Отдаём только полные порции, иначе неполный кусок выбрасывался бы вызывающим
    if (m_available < maxSamples) {
        outSamples.clear();
        return 0;
    }
    outSamples.resize(maxSamples);
    for (size_t i = 0; i < maxSamples; ++i) {
        outSamples[i] = m_ringBuffer[m_readPos];
        m_readPos = (m_readPos + 1) % MAX_BUFFER_SAMPLES;
    }
    m_available -= maxSamples;
    return maxSamples;
}

void AudioCapture::CaptureLoop() {
    const bool comInit = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));

    std::atomic<float> gain{ 1.0f };
    std::atomic<int> peak{ 0 };
    std::atomic<unsigned> packets{ 0 };
    std::atomic<ULONGLONG> lastSoundAt{ 0 };

    // Вызывается потоком miniaudio: уже 44100 Гц, 16 бит, стерео
    DataSink sink = [&](const int16_t* pcm, uint32_t frames) {
        const float g = gain.load();
        ++packets;
        std::lock_guard<std::mutex> lock(m_bufferMutex);
        for (size_t i = 0; i < size_t(frames) * 2; ++i) {
            // 1-2 единицы из 32767 это шум, а не звук
            if (std::abs(int(pcm[i])) > 32) lastSoundAt = GetTickCount64();
            const int16_t out = int16_t(pcm[i] * g);
            if (std::abs(int(out)) > peak.load()) peak = std::abs(int(out));

            m_ringBuffer[m_writePos] = out;
            m_writePos = (m_writePos + 1) % MAX_BUFFER_SAMPLES;
            if (m_available < MAX_BUFFER_SAMPLES) ++m_available;
            else m_readPos = (m_readPos + 1) % MAX_BUFFER_SAMPLES;
        }
        // Держим задержку не больше ~150 мс: старое выбрасываем
        constexpr size_t MAX_BACKLOG = 44100 * 2 * 150 / 1000;
        if (m_available > MAX_BACKLOG) {
            const size_t drop = (m_available - MAX_BACKLOG) & ~size_t(1);
            m_readPos = (m_readPos + drop) % MAX_BUFFER_SAMPLES;
            m_available -= drop;
        }
    };

    ma_context context;
    const ma_backend backend = ma_backend_wasapi;
    const bool contextOk = ma_context_init(&backend, 1, nullptr, &context) == MA_SUCCESS;

    // Все устройства вывода, устройство по умолчанию первым
    std::vector<ma_device_info> outputs;
    if (contextOk) {
        ma_device_info* list = nullptr;
        ma_uint32 count = 0;
        if (ma_context_get_devices(&context, &list, &count, nullptr, nullptr) == MA_SUCCESS) {
            for (ma_uint32 i = 0; i < count; ++i) {
                outputs.insert(list[i].isDefault ? outputs.begin() : outputs.end(), list[i]);
            }
        }
    }

    IMMDeviceEnumerator* enumerator = nullptr;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator));

    ma_device device;
    bool opened = false;
    size_t index = 0;
    DWORD hwSupport = 0;

    auto closeCurrent = [&]() {
        RestoreSpeakers();
        if (opened) { ma_device_uninit(&device); opened = false; }
        std::lock_guard<std::mutex> lock(g_volMutex);
        SafeRelease(g_volume);
    };

    auto openDevice = [&](size_t i) -> bool {
        ma_device_config config = ma_device_config_init(ma_device_type_loopback);
        config.capture.pDeviceID = &outputs[i].id;
        config.capture.format = ma_format_s16;
        config.capture.channels = 2;
        config.sampleRate = 0; //Времено вместо 44100 в 0 натисвном
        config.dataCallback = OnAudio;
        config.pUserData = &sink;

        ma_result result = ma_device_init(&context, &config, &device);
        if (result == MA_SUCCESS) {
            result = ma_device_start(&device);
            if (result != MA_SUCCESS) ma_device_uninit(&device);
        }
        if (result != MA_SUCCESS) {
            std::cout << "  [AUDIO] Не открылось: " << ToConsole(outputs[i].name)
                << " (" << ma_result_description(result) << ")\n";
            return false;
        }
        opened = true;

        IMMDevice* endpoint = nullptr;
        BOOL muted = FALSE;
        hwSupport = 0;
        if (enumerator && SUCCEEDED(enumerator->GetDevice(outputs[i].id.wasapi, &endpoint))) {
            std::lock_guard<std::mutex> lock(g_volMutex);
            endpoint->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&g_volume));
            if (g_volume) {
                g_volume->QueryHardwareSupport(&hwSupport);
                g_volume->GetMute(&muted);
            }
        }
        SafeRelease(endpoint);
        std::cout << "  [AUDIO] Слушаю устройство: " << ToConsole(outputs[i].name)
            << (muted ? " (заглушено в Windows!)" : "") << "\n";
        return true;
    };

    // Открываем следующее по кругу устройство, начиная с from
    auto openFrom = [&](size_t from) -> bool {
        for (size_t step = 0; step < outputs.size(); ++step) {
            const size_t i = (from + step) % outputs.size();
            if (openDevice(i)) { index = i; return true; }
        }
        return false;
    };

    g_initState.store(openFrom(0) ? 1 : -1);

    bool heardSound = false;
    bool muteVerified = false;
    bool muteDisabled = false;
    ULONGLONG mutedAt = 0;
    ULONGLONG openedAt = GetTickCount64();
    ULONGLONG lastReport = openedAt;

    while (m_running.load() && opened) {
        Sleep(10);
        const ULONGLONG now = GetTickCount64();
        if (lastSoundAt.load() != 0) heardSound = true;

        // Тишина 4 секунды и звука ещё не было: пробуем следующее устройство
        if (!heardSound && outputs.size() > 1 && now - openedAt > 4000) {
            closeCurrent();
            if (!openFrom(index + 1)) break;
            openedAt = GetTickCount64();
            continue;
        }

        // Громкость из ползунка Windows. Программная регулировка уже в сигнале.
        {
            std::lock_guard<std::mutex> lock(g_volMutex);
            float db = 0.0f, scalar = 1.0f, value = 1.0f;
            if (g_volume && (hwSupport & ENDPOINT_HARDWARE_SUPPORT_VOLUME) &&
                SUCCEEDED(g_volume->GetMasterVolumeLevel(&db)) &&
                SUCCEEDED(g_volume->GetMasterVolumeLevelScalar(&scalar))) {
                value = (scalar <= 0.0f) ? 0.0f : (std::min)(1.0f, std::pow(10.0f, db / 20.0f));
            }
            gain = value;
        }

        // Mute с проверкой: если захват после него молчит, возвращаем звук
        if (heardSound && !muteDisabled) {
            if (mutedAt == 0) mutedAt = now;
            if (!muteVerified && lastSoundAt.load() > mutedAt + 500) muteVerified = true;
            if (!muteVerified && now - mutedAt > 3000) {
                muteDisabled = true;
                RestoreSpeakers();
                std::cout << "  [VOL] После Mute захват замолчал. Звук вернул, больше не глушу.\n";
            }
            else {
                MuteSpeakers();
            }
        }

        if (now - lastReport >= 2000) {
            std::cout << "  [CAPTURE] пакетов: " << packets.exchange(0) << " | пик: " << peak.exchange(0)
                << " | громкость: " << int(gain.load() * 100.0f + 0.5f) << "% амплитуды\n";
            lastReport = now;
        }
    }

    closeCurrent();
    SafeRelease(enumerator);
    if (contextOk) ma_context_uninit(&context);
    if (comInit) CoUninitialize();
}
