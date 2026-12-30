#include "AudioCapture.h"
#include <audioclientactivationparams.h>
#include <endpointvolume.h>
#include <iostream>
#include <algorithm>
#include <cmath>

#pragma comment(lib, "mmdevapi.lib")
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

// ================= Активация Process Loopback =================
class ActivateHandler : public IActivateAudioInterfaceCompletionHandler, public IAgileObject {
public:
    HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IActivateAudioInterfaceCompletionHandler))
            *ppv = static_cast<IActivateAudioInterfaceCompletionHandler*>(this);
        else if (riid == __uuidof(IAgileObject))
            *ppv = static_cast<IAgileObject*>(this);
        else { *ppv = nullptr; return E_NOINTERFACE; }
        AddRef();
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&m_refs); }
    STDMETHODIMP_(ULONG) Release() override {
        ULONG r = InterlockedDecrement(&m_refs);
        if (r == 0) delete this;
        return r;
    }
    STDMETHODIMP ActivateCompleted(IActivateAudioInterfaceAsyncOperation*) override {
        SetEvent(done);
        return S_OK;
    }
private:
    virtual ~ActivateHandler() { if (done) CloseHandle(done); }
    LONG m_refs = 1;
};

WAVEFORMATEX TargetFormat() {
    WAVEFORMATEX f = {};
    f.wFormatTag = WAVE_FORMAT_PCM;
    f.nChannels = 2;
    f.nSamplesPerSec = 44100;
    f.wBitsPerSample = 16;
    f.nBlockAlign = 4;
    f.nAvgBytesPerSec = 44100 * 4;
    return f;
}

struct Stream {
    IAudioClient* client = nullptr;
    IAudioCaptureClient* capture = nullptr;
    HANDLE event = nullptr;

    void Close() {
        if (client) client->Stop();
        SafeRelease(capture);
        SafeRelease(client);
        if (event) { CloseHandle(event); event = nullptr; }
    }

    // Забирает ссылку на уже активированный IAudioClient и запускает поток
    bool Start(IAudioClient* c) {
        client = c;
        WAVEFORMATEX fmt = TargetFormat();
        HRESULT hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED,
            AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK |
            AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
            2000000, 0, &fmt, nullptr); // буфер 200 мс
        if (SUCCEEDED(hr)) {
            event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
            hr = client->SetEventHandle(event);
        }
        if (SUCCEEDED(hr)) hr = client->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(&capture));
        if (SUCCEEDED(hr)) hr = client->Start();
        if (FAILED(hr)) {
            std::cerr << "  [AUDIO] Ошибка запуска захвата (0x" << std::hex << hr << std::dec << ").\n";
            Close();
            return false;
        }
        return true;
    }
};

bool OpenProcessLoopback(Stream& s) {
    AUDIOCLIENT_ACTIVATION_PARAMS params = {};
    params.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
    params.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_EXCLUDE_TARGET_PROCESS_TREE;
    params.ProcessLoopbackParams.TargetProcessId = GetCurrentProcessId();

    PROPVARIANT pv = {};
    pv.vt = VT_BLOB;
    pv.blob.cbSize = sizeof(params);
    pv.blob.pBlobData = reinterpret_cast<BYTE*>(&params);

    ActivateHandler* handler = new ActivateHandler();
    IActivateAudioInterfaceAsyncOperation* op = nullptr;
    IAudioClient* client = nullptr;

    HRESULT hr = ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK,
        __uuidof(IAudioClient), &pv, handler, &op);
    if (SUCCEEDED(hr) && WaitForSingleObject(handler->done, 3000) == WAIT_OBJECT_0) {
        HRESULT result = E_FAIL;
        IUnknown* unk = nullptr;
        if (SUCCEEDED(op->GetActivateResult(&result, &unk)) && SUCCEEDED(result) && unk) {
            unk->QueryInterface(__uuidof(IAudioClient), reinterpret_cast<void**>(&client));
        }
        SafeRelease(unk);
    }
    SafeRelease(op);
    handler->Release();

    if (!client) {
        std::cerr << "  [AUDIO] Process Loopback не активировался.\n";
        return false;
    }
    return s.Start(client);
}

bool OpenClassicLoopback(Stream& s, IMMDevice* device) {
    if (!device) return false;
    IAudioClient* client = nullptr;
    if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client)))) {
        return false;
    }
    return s.Start(client);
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

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioMeterInformation* meter = nullptr;
    DWORD hwSupport = 0;

    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
            __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator))) &&
        SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device))) {
        std::lock_guard<std::mutex> lock(g_volMutex);
        device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&g_volume));
        device->Activate(__uuidof(IAudioMeterInformation), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&meter));
        if (g_volume) g_volume->QueryHardwareSupport(&hwSupport);
    }

    Stream stream;
    bool classic = false;
    if (!OpenProcessLoopback(stream)) {
        classic = OpenClassicLoopback(stream, device);
    }

    if (!stream.capture) {
        g_initState.store(-1);
    }
    else {
        std::cout << "  [AUDIO] Захват запущен: " << (classic ? "классический WASAPI Loopback" : "Process Loopback")
            << " (44100 Гц, 16 бит, стерео)\n";
        g_initState.store(1);
    }

    bool heardSound = false;
    int silentButPlayingMs = 0;
    bool muteWarned = false;
    float gain = 1.0f;
    unsigned packets = 0, silentPackets = 0;
    int peak = 0;
    ULONGLONG lastTick = GetTickCount64();
    ULONGLONG lastReport = lastTick;

    while (m_running.load() && stream.capture) {
        WaitForSingleObject(stream.event, 10);

        // Громкость из ползунка Windows. В классическом режиме с программной
        // регулировкой она уже применена к захваченному сигналу.
        {
            std::lock_guard<std::mutex> lock(g_volMutex);
            float db = 0.0f, scalar = 1.0f;
            if (g_volume && (!classic || (hwSupport & ENDPOINT_HARDWARE_SUPPORT_VOLUME)) &&
                SUCCEEDED(g_volume->GetMasterVolumeLevel(&db)) &&
                SUCCEEDED(g_volume->GetMasterVolumeLevelScalar(&scalar))) {
                gain = (scalar <= 0.0f) ? 0.0f : (std::min)(1.0f, std::pow(10.0f, db / 20.0f));
            }
            else {
                gain = 1.0f;
            }
        }

        UINT32 next = 0;
        HRESULT hr = S_OK;
        while (SUCCEEDED(hr = stream.capture->GetNextPacketSize(&next)) && next > 0) {
            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD flags = 0;
            if (FAILED(hr = stream.capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr))) break;

            const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) || !data;
            const int16_t* pcm = reinterpret_cast<const int16_t*>(data);
            ++packets;
            if (silent) ++silentPackets;
            {
                std::lock_guard<std::mutex> lock(m_bufferMutex);
                for (size_t i = 0; i < size_t(frames) * 2; ++i) {
                    const int raw = silent ? 0 : pcm[i];
                    if (raw != 0) heardSound = true;
                    const int16_t out = int16_t(raw * gain);
                    peak = (std::max)(peak, std::abs(int(out)));

                    m_ringBuffer[m_writePos] = out;
                    m_writePos = (m_writePos + 1) % MAX_BUFFER_SAMPLES;
                    if (m_available < MAX_BUFFER_SAMPLES) ++m_available;
                    else m_readPos = (m_readPos + 1) % MAX_BUFFER_SAMPLES;
                }
                // Держим задержку не больше ~150 мс: старое выбрасываем
                constexpr size_t MAX_BACKLOG = 44100 * 2 * 150 / 1000;
                if (m_available > MAX_BACKLOG) {
                    size_t drop = (m_available - MAX_BACKLOG) & ~size_t(1);
                    m_readPos = (m_readPos + drop) % MAX_BUFFER_SAMPLES;
                    m_available -= drop;
                }
            }
            stream.capture->ReleaseBuffer(frames);
        }

        const ULONGLONG now = GetTickCount64();
        const int elapsed = int(now - lastTick);
        lastTick = now;

        // Fallback: динамики что-то играют, а Process Loopback отдаёт тишину
        if (!classic && !heardSound) {
            float level = 0.0f;
            if (meter && SUCCEEDED(meter->GetPeakValue(&level)) && level > 0.01f) silentButPlayingMs += elapsed;
            if (silentButPlayingMs > 2000) {
                std::cout << "  [AUDIO] Process Loopback молчит, перехожу на классический Loopback.\n";
                stream.Close();
                classic = OpenClassicLoopback(stream, device);
                if (!classic) std::cerr << "  [AUDIO] Классический Loopback тоже не открылся.\n";
                continue;
            }
        }

        // Глушим динамики только когда захват доказал, что получает звук
        if (heardSound) {
            if (!classic || (hwSupport & ENDPOINT_HARDWARE_SUPPORT_MUTE)) {
                MuteSpeakers();
            }
            else if (!muteWarned) {
                muteWarned = true;
                std::cout << "  [VOL] Mute на этом устройстве программный и заглушил бы захват. Динамики не трогаю.\n";
            }
        }

        if (FAILED(hr)) {
            std::cerr << "  [AUDIO] Поток захвата оборвался (0x" << std::hex << hr << std::dec << "). Перезапустите программу.\n";
            break;
        }

        if (now - lastReport >= 2000) {
            std::cout << "  [CAPTURE] пакетов: " << packets << " (тихих: " << silentPackets
                << ") | пик: " << peak << " | громкость: " << int(gain * 100.0f + 0.5f) << "% амплитуды\n";
            packets = silentPackets = 0;
            peak = 0;
            lastReport = now;
        }
    }

    RestoreSpeakers();
    stream.Close();
    {
        std::lock_guard<std::mutex> lock(g_volMutex);
        SafeRelease(g_volume);
    }
    SafeRelease(meter);
    SafeRelease(device);
    SafeRelease(enumerator);
    if (comInit) CoUninitialize();
}
