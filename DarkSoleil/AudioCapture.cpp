#include "AudioCapture.h"
#pragma comment(lib, "mmdevapi.lib")
#include <audioclientactivationparams.h>
#include <wrl/implements.h>
#include <iostream>
#include <algorithm>
#include <cmath>

using namespace Microsoft::WRL;

// Обработчик асинхронной активации системного Loopback-потока (Windows 10/11)
class LoopbackCompletionHandler : public RuntimeClass<RuntimeClassFlags<ClassicCom>, FtmBase, IActivateAudioInterfaceCompletionHandler> {
public:
    HANDLE eventHandle = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HRESULT activateResult = E_FAIL;
    IAudioClient* audioClient = nullptr;

    ~LoopbackCompletionHandler() {
        if (eventHandle) CloseHandle(eventHandle);
    }

    STDMETHOD(ActivateCompleted)(IActivateAudioInterfaceAsyncOperation* operation) override {
        IUnknown* punk = nullptr;
        HRESULT hrActivate = E_FAIL;
        if (SUCCEEDED(operation->GetActivateResult(&hrActivate, &punk)) && SUCCEEDED(hrActivate) && punk) {
            punk->QueryInterface(__uuidof(IAudioClient), reinterpret_cast<void**>(&audioClient));
            punk->Release();
        }
        activateResult = hrActivate;
        SetEvent(eventHandle);
        return S_OK;
    }
};

AudioCapture::AudioCapture() {
    m_ringBuffer.resize(MAX_BUFFER_SAMPLES, 0);
}

AudioCapture::~AudioCapture() {
    Stop();
}

bool AudioCapture::Start() {
    if (m_running.load()) return true;

    m_readPos = 0;
    m_writePos = 0;
    m_available = 0;
    m_running.store(true);

    m_captureThread = std::thread(&AudioCapture::CaptureLoop, this);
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
    size_t toRead = (std::min)(maxSamples, m_available);
    outSamples.resize(toRead);

    for (size_t i = 0; i < toRead; ++i) {
        outSamples[i] = m_ringBuffer[m_readPos];
        m_readPos = (m_readPos + 1) % MAX_BUFFER_SAMPLES;
    }
    m_available -= toRead;
    return toRead;
}

void AudioCapture::CaptureLoop() {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool comInit = SUCCEEDED(hr);

    IAudioClient* audioClient = nullptr;
    IAudioCaptureClient* captureClient = nullptr;

    auto cleanup = [&]() {
        if (captureClient) captureClient->Release();
        if (audioClient) { audioClient->Stop(); audioClient->Release(); }
        if (comInit) CoUninitialize();
        };

    // Настраиваем захват всего звука системы (исключая собственный PID DarkSoleil)
    AUDIOCLIENT_ACTIVATION_PARAMS audioclientActivationParams = {};
    audioclientActivationParams.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
    audioclientActivationParams.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_EXCLUDE_TARGET_PROCESS_TREE;
    audioclientActivationParams.ProcessLoopbackParams.TargetProcessId = GetCurrentProcessId();

    PROPVARIANT activateParams = {};
    activateParams.vt = VT_BLOB;
    activateParams.blob.cbSize = sizeof(audioclientActivationParams);
    activateParams.blob.pBlobData = reinterpret_cast<BYTE*>(&audioclientActivationParams);

    ComPtr<LoopbackCompletionHandler> handler = Make<LoopbackCompletionHandler>();
    IActivateAudioInterfaceAsyncOperation* asyncOp = nullptr;

    hr = ActivateAudioInterfaceAsync(
        VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK,
        __uuidof(IAudioClient),
        &activateParams,
        handler.Get(),
        &asyncOp
    );

    if (FAILED(hr) || !asyncOp) {
        std::cerr << "[AUDIO] Ошибка ActivateAudioInterfaceAsync (0x" << std::hex << hr << std::dec << ").\n";
        cleanup();
        return;
    }

    WaitForSingleObject(handler->eventHandle, 3000);
    asyncOp->Release();

    if (FAILED(handler->activateResult) || !handler->audioClient) {
        std::cerr << "[AUDIO] Сбой активации Process Loopback (0x" << std::hex << handler->activateResult << std::dec << ").\n";
        cleanup();
        return;
    }

    audioClient = handler->audioClient;

    // Сразу запрашиваем чистый формат 44.1 кГц / 16 бит / Стерео (идеально для A2DP SBC)
    WAVEFORMATEX pcmFormat = {};
    pcmFormat.wFormatTag = WAVE_FORMAT_PCM;
    pcmFormat.nChannels = 2;
    pcmFormat.nSamplesPerSec = 44100;
    pcmFormat.wBitsPerSample = 16;
    pcmFormat.nBlockAlign = 4;
    pcmFormat.nAvgBytesPerSec = 44100 * 4;
    pcmFormat.cbSize = 0;

    HRESULT initHr = audioClient->Initialize(
        AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
        200000, // 20 мс буфер
        0,
        &pcmFormat,
        nullptr
    );

    if (FAILED(initHr)) {
        std::cerr << "[AUDIO] Ошибка инициализации Process Loopback (HRESULT: 0x" << std::hex << initHr << std::dec << ").\n";
        cleanup();
        return;
    }

    if (FAILED(audioClient->GetService(__uuidof(IAudioCaptureClient), (void**)&captureClient))) {
        std::cerr << "[AUDIO] Ошибка получения IAudioCaptureClient.\n";
        cleanup();
        return;
    }

    if (FAILED(audioClient->Start())) {
        std::cerr << "[AUDIO] Не удалось запустить поток захвата звука.\n";
        cleanup();
        return;
    }

    std::cout << "[AUDIO] Захват системного звука запущен (Process Loopback: 44100 Гц, 16-бит Stereo)!\n";

    while (m_running.load()) {
        Sleep(5);

        UINT32 packetLength = 0;
        while (SUCCEEDED(captureClient->GetNextPacketSize(&packetLength)) && packetLength > 0) {
            BYTE* pData = nullptr;
            UINT32 numFramesAvailable = 0;
            DWORD flags = 0;

            if (FAILED(captureClient->GetBuffer(&pData, &numFramesAvailable, &flags, nullptr, nullptr))) {
                break;
            }

            {
                std::lock_guard<std::mutex> lock(m_bufferMutex);
                const int16_t* pcmSamples = reinterpret_cast<const int16_t*>(pData);

                for (UINT32 frame = 0; frame < numFramesAvailable; ++frame) {
                    int16_t sLeft = (flags & AUDCLNT_BUFFERFLAGS_SILENT || !pData) ? 0 : pcmSamples[frame * 2];
                    int16_t sRight = (flags & AUDCLNT_BUFFERFLAGS_SILENT || !pData) ? 0 : pcmSamples[frame * 2 + 1];

                    if (m_available + 2 <= MAX_BUFFER_SAMPLES) {
                        m_ringBuffer[m_writePos] = sLeft;
                        m_writePos = (m_writePos + 1) % MAX_BUFFER_SAMPLES;
                        m_ringBuffer[m_writePos] = sRight;
                        m_writePos = (m_writePos + 1) % MAX_BUFFER_SAMPLES;
                        m_available += 2;
                    }
                }
            }

            captureClient->ReleaseBuffer(numFramesAvailable);
        }
    }

    cleanup();
}
