#pragma once

#include "SbcEncoder.h"
#include <vector>
#include <cstdint>
#include <cstddef>

struct aptx_context;
struct AACENCODER;

// Порядок значений = приоритет выбора (больше - лучше)
enum class CodecType { SBC = 0, AAC = 1, AptX = 2, AptXHD = 3 };

const char* CodecName(CodecType type);

// Один кодек на стороне наушников, который мы умеем включить
struct CodecChoice {
    CodecType type = CodecType::SBC;
    uint8_t seid = 1;
    std::vector<uint8_t> config;   // codec type + параметры для AVDTP Set Configuration
    uint32_t bitrate = 0;          // только AAC
};

// Текущая конфигурация SBC: 44.1 кГц, Stereo, 16 блоков, 8 поддиапазонов, Bitpool 53
CodecChoice DefaultSbc(uint8_t seid);

// Разбор ответа AVDTP Get Capabilities (вместе с 2 байтами заголовка AVDTP)
bool ParseCapabilities(const std::vector<uint8_t>& response, uint8_t seid, CodecChoice& out);

// Кодирует PCM (44.1 кГц, int16 стерео) и собирает медиапакеты
class AudioEncoder {
public:
    explicit AudioEncoder(SbcEncoder& sbc) : m_sbc(sbc) {}
    ~AudioEncoder();

    AudioEncoder(const AudioEncoder&) = delete;
    AudioEncoder& operator=(const AudioEncoder&) = delete;

    bool Init(CodecType type, size_t mtu, uint32_t bitrate);
    size_t SamplesPerPacket() const { return m_samples; }   // на один канал

    // pcm: SamplesPerPacket() * 2 значений. Пустой packet = пока нечего отправлять
    bool BuildPacket(const int16_t* pcm, std::vector<uint8_t>& packet);

private:
    void RtpHeader(std::vector<uint8_t>& packet);

    SbcEncoder& m_sbc;
    CodecType m_type = CodecType::SBC;
    size_t m_mtu = 672;
    size_t m_samples = 0;
    uint16_t m_seq = 1;
    uint32_t m_timestamp = 0;
    aptx_context* m_aptx = nullptr;
    AACENCODER* m_aac = nullptr;
};
