#include "AudioCodec.h"
#include <algorithm>
#include <iostream>

// aptX / aptX HD: libopenaptx (openaptx.c и openaptx.h в проекте)
#if __has_include("openaptx.h")
#define DS_HAS_APTX 1
extern "C" {
#include "openaptx.h"
}
#else
#define DS_HAS_APTX 0
#endif

// AAC: fdk-aac (vcpkg install fdk-aac). Без библиотеки проект собирается без AAC
#if __has_include(<fdk-aac/aacenc_lib.h>)
#define DS_HAS_AAC 1
#include <fdk-aac/aacenc_lib.h>
#else
#define DS_HAS_AAC 0
#endif

namespace {
constexpr uint8_t CODEC_SBC = 0x00;
constexpr uint8_t CODEC_AAC = 0x02;
constexpr uint8_t CODEC_VENDOR = 0xFF;
constexpr size_t AAC_FRAME = 1024;
}

const char* CodecName(CodecType type) {
    switch (type) {
    case CodecType::AptXHD: return "aptX HD";
    case CodecType::AptX:   return "aptX";
    case CodecType::AAC:    return "AAC";
    default:                return "SBC";
    }
}

CodecChoice DefaultSbc(uint8_t seid) {
    CodecChoice c;
    c.seid = seid;
    c.config = { CODEC_SBC, 0x22, 0x15, 0x02, 0x35 };
    return c;
}

bool ParseCapabilities(const std::vector<uint8_t>& r, uint8_t seid, CodecChoice& out) {
    // Ищем категорию Media Codec (0x07)
    for (size_t p = 2; p + 1 < r.size(); p += 2 + r[p + 1]) {
        const size_t len = r[p + 1];
        if (p + 2 + len > r.size()) break;
        if (r[p] != 0x07 || len < 2 || (r[p + 2] >> 4) != 0) continue;

        const uint8_t codec = r[p + 3];
        const uint8_t* info = r.data() + p + 4;
        const size_t n = len - 2;

        if (codec == CODEC_SBC && n >= 4) {
            if (!(info[0] & 0x20) || !(info[0] & 0x02)) return false;
            out = DefaultSbc(seid);
            return true;
        }
        if (codec == CODEC_AAC && n >= 6) {
            // MPEG-2/4 AAC LC, 44100 Гц, 2 канала
            const uint8_t object = (info[0] & 0x80) ? 0x80 : uint8_t(info[0] & 0x40);
            if (!object || !(info[1] & 0x01) || !(info[2] & 0x04)) return false;
#if DS_HAS_AAC
            uint32_t peer = (uint32_t(info[3] & 0x7F) << 16) | (uint32_t(info[4]) << 8) | info[5];
            const uint32_t rate = (peer == 0) ? 256000u : (std::min)(peer, 256000u);
            out.type = CodecType::AAC;
            out.seid = seid;
            out.bitrate = rate;
            out.config = { CODEC_AAC, object, 0x01, 0x04,
                uint8_t((rate >> 16) & 0x7F), uint8_t(rate >> 8), uint8_t(rate) };
            return true;
#else
            std::cout << "  [CODEC] Наушники умеют AAC, но программа собрана без fdk-aac.\n";
            return false;
#endif
        }
        if (codec == CODEC_VENDOR && n >= 7) {
            const uint32_t vendor = info[0] | (uint32_t(info[1]) << 8) | (uint32_t(info[2]) << 16) | (uint32_t(info[3]) << 24);
            const uint16_t id = uint16_t(info[4] | (info[5] << 8));
            const bool aptx = vendor == 0x4F && id == 0x0001;
            const bool aptxHd = vendor == 0xD7 && id == 0x0024;
            if ((!aptx && !aptxHd) || !(info[6] & 0x20) || !(info[6] & 0x02)) return false;
#if DS_HAS_APTX
            out.type = aptxHd ? CodecType::AptXHD : CodecType::AptX;
            out.seid = seid;
            out.config = { CODEC_VENDOR, info[0], info[1], info[2], info[3], info[4], info[5], 0x22 };
            if (aptxHd) out.config.insert(out.config.end(), 4, 0x00);
            return true;
#else
            return false;
#endif
        }
    }
    return false;
}

AudioEncoder::~AudioEncoder() {
#if DS_HAS_APTX
    if (m_aptx) aptx_finish(m_aptx);
#endif
#if DS_HAS_AAC
    if (m_aac) aacEncClose(&m_aac);
#endif
}

bool AudioEncoder::Init(CodecType type, size_t mtu, uint32_t bitrate) {
    m_type = type;
    m_mtu = mtu;
    (void)bitrate;

    if (type == CodecType::SBC) {
        // Столько SBC-кадров, сколько влезает в MTU наушников (не больше 5)
        const size_t frames = (mtu >= 13 + 118) ? (std::min)(size_t(5), (mtu - 13) / 118) : 1;
        m_samples = frames * 128;
        return true;
    }
#if DS_HAS_APTX
    if (type == CodecType::AptX || type == CodecType::AptXHD) {
        const bool hd = type == CodecType::AptXHD;
        if (mtu < 64) return false;
        // aptX: 1 байт на стерео-сэмпл без RTP; aptX HD: 1.5 байта плюс RTP
        const size_t fit = hd ? (mtu - 12) * 2 / 3 : mtu;
        m_samples = (std::min)(size_t(640), fit) & ~size_t(3);
        m_aptx = aptx_init(hd ? 1 : 0);
        return m_aptx != nullptr;
    }
#endif
#if DS_HAS_AAC
    if (type == CodecType::AAC) {
        if (mtu < 128) return false;
        // Битрейт такой, чтобы кадр помещался в один пакет
        const uint32_t fit = uint32_t((mtu - 12 - 16) * 8 * 44100 / AAC_FRAME);
        const uint32_t rate = (std::min)(bitrate, fit);
        if (aacEncOpen(&m_aac, 0, 2) != AACENC_OK) return false;
        const bool ok =
            aacEncoder_SetParam(m_aac, AACENC_AOT, AOT_AAC_LC) == AACENC_OK &&
            aacEncoder_SetParam(m_aac, AACENC_SAMPLERATE, 44100) == AACENC_OK &&
            aacEncoder_SetParam(m_aac, AACENC_CHANNELMODE, MODE_2) == AACENC_OK &&
            aacEncoder_SetParam(m_aac, AACENC_CHANNELORDER, 1) == AACENC_OK &&
            aacEncoder_SetParam(m_aac, AACENC_BITRATE, rate) == AACENC_OK &&
            aacEncoder_SetParam(m_aac, AACENC_PEAK_BITRATE, fit) == AACENC_OK &&
            aacEncoder_SetParam(m_aac, AACENC_TRANSMUX, TT_MP4_LATM_MCP1) == AACENC_OK &&
            aacEncoder_SetParam(m_aac, AACENC_HEADER_PERIOD, 1) == AACENC_OK &&
            aacEncoder_SetParam(m_aac, AACENC_AFTERBURNER, 1) == AACENC_OK &&
            aacEncEncode(m_aac, nullptr, nullptr, nullptr, nullptr) == AACENC_OK;
        m_samples = AAC_FRAME;
        return ok;
    }
#endif
    return false;
}

void AudioEncoder::RtpHeader(std::vector<uint8_t>& packet) {
    packet = {
        0x80, 0x60,
        uint8_t(m_seq >> 8), uint8_t(m_seq),
        uint8_t(m_timestamp >> 24), uint8_t(m_timestamp >> 16), uint8_t(m_timestamp >> 8), uint8_t(m_timestamp),
        0x00, 0x00, 0x00, 0x01
    };
    ++m_seq;
    m_timestamp += uint32_t(m_samples);
}

bool AudioEncoder::BuildPacket(const int16_t* pcm, std::vector<uint8_t>& packet) {
    packet.clear();

    if (m_type == CodecType::SBC) {
        RtpHeader(packet);
        packet.push_back(uint8_t(m_samples / 128));
        for (size_t f = 0; f < m_samples / 128; ++f) {
            auto frame = m_sbc.EncodeFrame(&pcm[f * 256]);
            packet.insert(packet.end(), frame.begin(), frame.end());
        }
        return true;
    }
#if DS_HAS_APTX
    if (m_type == CodecType::AptX || m_type == CodecType::AptXHD) {
        // libopenaptx принимает 24-битные сэмплы (little-endian)
        std::vector<uint8_t> input(m_samples * 2 * 3);
        for (size_t i = 0; i < m_samples * 2; ++i) {
            const uint16_t v = uint16_t(pcm[i]);
            input[i * 3] = 0;
            input[i * 3 + 1] = uint8_t(v);
            input[i * 3 + 2] = uint8_t(v >> 8);
        }
        std::vector<uint8_t> output(m_samples * 2);
        size_t written = 0;
        if (aptx_encode(m_aptx, input.data(), input.size(), output.data(), output.size(), &written) != input.size()) {
            return false;
        }
        if (m_type == CodecType::AptXHD) RtpHeader(packet);
        packet.insert(packet.end(), output.begin(), output.begin() + written);
        return true;
    }
#endif
#if DS_HAS_AAC
    if (m_type == CodecType::AAC) {
        uint8_t output[2048];
        void* inPtr = const_cast<int16_t*>(pcm);
        void* outPtr = output;
        INT inId = IN_AUDIO_DATA, inSize = INT(m_samples * 2 * sizeof(int16_t)), inElem = sizeof(int16_t);
        INT outId = OUT_BITSTREAM_DATA, outSize = sizeof(output), outElem = 1;
        AACENC_BufDesc in = { 1, &inPtr, &inId, &inSize, &inElem };
        AACENC_BufDesc out = { 1, &outPtr, &outId, &outSize, &outElem };
        AACENC_InArgs inArgs = {};
        inArgs.numInSamples = INT(m_samples * 2);
        AACENC_OutArgs outArgs = {};
        if (aacEncEncode(m_aac, &in, &out, &inArgs, &outArgs) != AACENC_OK) return false;
        if (outArgs.numOutBytes > 0 && size_t(outArgs.numOutBytes) + 12 <= m_mtu) {
            RtpHeader(packet);
            packet.insert(packet.end(), output, output + outArgs.numOutBytes);
        }
        return true;
    }
#endif
    return false;
}
