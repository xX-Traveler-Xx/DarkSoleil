#include "AudioCapture.h"
#include <iostream>
#include <algorithm>
#include <cmath>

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

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* audioClient = nullptr;
    IAudioCaptureClient* captureClient = nullptr;
    WAVEFORMATEX* mixFormat = nullptr;

    auto cleanup = [&]() {
        if (captureClient) captureClient->Release();
        if (audioClient) { audioClient->Stop(); audioClient->Release(); }
        if (mixFormat) CoTaskMemFree(mixFormat);
        if (device) device->Release();
        if (enumerator) enumerator->Release();
        if (comInit) CoUninitialize();
        };

    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&enumerator))) {
        std::cerr << "[AUDIO] Ошибка создания MMDeviceEnumerator.\n";
        cleanup();
        return;
    }

    if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device))) {
        std::cerr << "[AUDIO] Устройство вывода звука не найдено.\n";
        cleanup();
        return;
    }

    if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&audioClient))) {
        std::cerr << "[AUDIO] Не удалось активировать IAudioClient.\n";
        cleanup();
        return;
    }

    if (FAILED(audioClient->GetMixFormat(&mixFormat))) {
        std::cerr << "[AUDIO] Ошибка получения формата микшера.\n";
        cleanup();
        return;
    }

    // Инициализируем WASAPI в режиме Loopback (захват системного звука)
    if (FAILED(audioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, 10000000, 0, mixFormat, nullptr))) {
        std::cerr << "[AUDIO] Ошибка инициализации WASAPI Loopback.\n";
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

    std::cout << "[AUDIO] Захват системного звука запущен (" << mixFormat->nSamplesPerSec << " Гц, " << mixFormat->nChannels << " канала).\n";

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

            std::lock_guard<std::mutex> lock(m_bufferMutex);
            const float* floatSamples = reinterpret_cast<const float*>(pData);
            UINT32 channels = mixFormat->nChannels;

            for (UINT32 frame = 0; frame < numFramesAvailable; ++frame) {
                float left = 0.0f;
                float right = 0.0f;

                if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT) && pData != nullptr) {
                    if (channels >= 2) {
                        left = floatSamples[frame * channels];
                        right = floatSamples[frame * channels + 1];
                    }
                    else if (channels == 1) {
                        left = right = floatSamples[frame];
                    }
                }

                // Конвертация float [-1.0..1.0] в чистый 16-бит PCM
                int16_t sLeft = static_cast<int16_t>((std::clamp)(left, -1.0f, 1.0f) * 32767.0f);
                int16_t sRight = static_cast<int16_t>((std::clamp)(right, -1.0f, 1.0f) * 32767.0f);

                // Запись в кольцевой буфер с защитой от переполнения
                if (m_available + 2 <= MAX_BUFFER_SAMPLES) {
                    m_ringBuffer[m_writePos] = sLeft;
                    m_writePos = (m_writePos + 1) % MAX_BUFFER_SAMPLES;
                    m_ringBuffer[m_writePos] = sRight;
                    m_writePos = (m_writePos + 1) % MAX_BUFFER_SAMPLES;
                    m_available += 2;
                }
            }

            captureClient->ReleaseBuffer(numFramesAvailable);
        }
    }

    cleanup();
}
