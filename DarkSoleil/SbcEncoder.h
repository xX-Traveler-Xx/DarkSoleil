#pragma once

#include <vector>
#include <array>
#include <cstdint>

class SbcEncoder {
public:
    SbcEncoder();
    void Reset();

    // Кодирует ровно 128 стерео-фреймов (256 int16_t сэмплов: L, R, L, R...)
    // в валидный SBC-кадр (44.1 кГц, Stereo, 16 блоков, 8 поддиапазонов, Bitpool 53)
    std::vector<uint8_t> EncodeFrame(const int16_t* interleavedPcm);

private:
    void AnalyzeChannel(int ch, const int16_t* pcm, int32_t sbSamples[16][8]);
    uint8_t ComputeCrc8(const uint8_t* data, size_t bits);

    // Буферы задержки полифазного анализатора (2 канала по 80 отсчётов)
    std::array<std::array<int32_t, 80>, 2> m_x{};
    int m_position[2] = { 0, 0 };
};
