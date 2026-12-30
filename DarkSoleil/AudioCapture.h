#pragma once

#include <windows.h>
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

    bool Start();
    void Stop();

    bool IsRunning() const { return m_running.load(); }

    void PushSamples(const int16_t* samples, size_t count);
    size_t PopSamples(std::vector<int16_t>& outSamples, size_t maxSamples);

    void MuteSpeakers();
    void RestoreSpeakers();

private:
    void CaptureLoop();

    std::atomic<bool> m_running{ false };
    std::atomic<bool> m_initOk{ false };
    std::atomic<bool> m_initDone{ false };
    std::atomic<float> m_volumeScale{ 1.0f };
    std::atomic<bool> m_speakersMutedByUs{ false };
    std::atomic<bool> m_savedSystemMute{ false };

    std::thread m_captureThread;

    std::mutex m_bufferMutex;
    std::vector<int16_t> m_ringBuffer;
    size_t m_readPos = 0;
    size_t m_writePos = 0;
    size_t m_available = 0;
    static constexpr size_t MAX_BUFFER_SAMPLES = 44100 * 2 * 2;
};
