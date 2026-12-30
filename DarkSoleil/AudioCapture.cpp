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
    // ВАЖНО ДЛЯ WIN11 WASAPI LOOPBACK: используем COINIT_APARTMENTTHREADED
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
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

    if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &device))) {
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

    // Инициализируем Loopback с нулевой длительностью буфера (0) и точным mixFormat
    HRESULT initHr = audioClient->Initialize(
        AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_LOOPBACK,
        0,
        0,
        mixFormat,
        nullptr
    );

    if (FAILED(initHr)) {
        std::cerr << "[AUDIO] Ошибка инициализации WASAPI Loopback (HRESULT: 0x"
            << std::hex << initHr << std::dec << ").\n";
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

    std::cout << "[AUDIO] Захват системного звука запущен (" << mixFormat->nSamplesPerSec << " Гц, " << mixFormat->nChannels << " канала)!\n";

    bool isFloat = (mixFormat->wFormatTag == WAVE_FORMAT_IEEE_FLOAT);
    if (mixFormat->wFormatTag == WAVE_FORMAT_EXTENSIBLE && mixFormat->cbSize >= 22) {
        auto* ext = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(mixFormat);
        isFloat = (ext->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
    }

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
                UINT32 channels = mixFormat->nChannels;

                for (UINT32 frame = 0; frame < numFramesAvailable; ++frame) {
                    int16_t sLeft = 0;
                    int16_t sRight = 0;

                    if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT) && pData != nullptr) {
                        if (isFloat) {
                            const float* fData = reinterpret_cast<const float*>(pData);
                            float l = (channels >= 2) ? fData[frame * channels] : fData[frame];
                            float r = (channels >= 2) ? fData[frame * channels + 1] : l;
                            sLeft = static_cast<int16_t>((std::clamp)(l, -1.0f, 1.0f) * 32767.0f);
                            sRight = static_cast<int16_t>((std::clamp)(r, -1.0f, 1.0f) * 32767.0f);
                        }
                        else if (mixFormat->wBitsPerSample == 16) {
                            const int16_t* iData = reinterpret_cast<const int16_t*>(pData);
                            sLeft = (channels >= 2) ? iData[frame * channels] : iData[frame];
                            sRight = (channels >= 2) ? iData[frame * channels + 1] : sLeft;
                        }
                    }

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
