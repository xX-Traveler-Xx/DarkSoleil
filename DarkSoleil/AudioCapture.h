#pragma once

#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <vector>
#include <mutex>
#include <thread>
#include <atomic>
#include <cstdint>

class AudioCapture {
public:
    AudioCapture();
    ~AudioCapture();

    AudioCapture(const AudioCapture&) = delete;
    AudioCapture& operator=(const AudioCapture&) = delete;

    // Запуск захвата системного звука (44.1 кГц, 16-бит, Стерео)
    bool Start();

    // Безопасная остановка потока
    void Stop();

    bool IsRunning() const { return m_running.load(); }

    // Забрать накопленные стерео-сэмплы (16-бит PCM) для отправки в Bluetooth
    size_t PopSamples(std::vector<int16_t>& outSamples, size_t maxSamples);

private:
    void CaptureLoop();

    std::atomic<bool> m_running{ false };
    std::thread m_captureThread;

    // Кольцевой буфер с защитой от переполнения (подушка безопасности)
    std::mutex m_bufferMutex;
    std::vector<int16_t> m_ringBuffer;
    size_t m_readPos = 0;
    size_t m_writePos = 0;
    size_t m_available = 0;
    static constexpr size_t MAX_BUFFER_SAMPLES = 44100 * 2 * 2; // 2 секунды стерео
};
