#include "AudioCodec.h"
#include <algorithm>
#include <iostream>
#include <deque>
#include <cstring>

// aptX / aptX HD: libopenaptx (openaptx.c и openaptx.h в проекте)
#if __has_include("openaptx.h")
#define DS_HAS_APTX 1
extern "C" {
#include "openaptx.h"
}
#else
#define DS_HAS_APTX 0
#endif

// AAC: системный энкодер Windows (Media Foundation)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mftransform.h>
#include <wmcodecdsp.h>
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "wmcodecdspuuid.lib")   // CLSID_AACMFTEncoder
#pragma comment(lib, "ole32.lib")

namespace {
constexpr uint8_t CODEC_SBC = 0x00;
constexpr uint8_t CODEC_AAC = 0x02;
constexpr uint8_t CODEC_VENDOR = 0xFF;
constexpr size_t AAC_FRAME = 1024;
constexpr uint32_t AAC_MAX_BITRATE = 192000;  // предел энкодера Windows для стерео
constexpr uint32_t AAC_MIN_BITRATE = 96000;

// LATM-BEGIN
// Запись битов старшими вперёд
struct BitWriter {
    std::vector<uint8_t>& out;
    int used = 8;   // занято бит в последнем байте
    void Put(uint32_t value, int bits) {
        while (bits-- > 0) {
            if (used == 8) { out.push_back(0); used = 0; }
            out.back() |= uint8_t(((value >> bits) & 1) << (7 - used));
            ++used;
        }
    }
};

// AudioMuxElement (muxConfigPresent = 1), конфигурация в каждом пакете
void AppendLatm(std::vector<uint8_t>& packet, const std::vector<uint8_t>& frame) {
    BitWriter w{ packet };
    w.Put(0, 1);      // useSameStreamMux
    w.Put(0, 1);      // audioMuxVersion
    w.Put(1, 1);      // allStreamsSameTimeFraming
    w.Put(0, 6);      // numSubFrames
    w.Put(0, 4);      // numProgram
    w.Put(0, 3);      // numLayer
    w.Put(2, 5);      // AudioSpecificConfig: AAC LC
    w.Put(4, 4);      // 44100 Гц
    w.Put(2, 4);      // Stereo
    w.Put(0, 3);      // GASpecificConfig
    w.Put(0, 3);      // frameLengthType
    w.Put(0xFF, 8);   // latmBufferFullness
    w.Put(0, 1);      // otherDataPresent
    w.Put(0, 1);      // crcCheckPresent

    size_t left = frame.size();                       // PayloadLengthInfo
    for (; left >= 255; left -= 255) w.Put(255, 8);
    w.Put(uint32_t(left), 8);
    for (uint8_t b : frame) w.Put(b, 8);              // PayloadMux, хвост добит нулями
}
// LATM-END

template <typename T>
void ReleaseCom(T*& ptr) {
    if (ptr) { ptr->Release(); ptr = nullptr; }
}

IMFMediaType* AudioType(const GUID& subtype) {
    IMFMediaType* type = nullptr;
    if (FAILED(MFCreateMediaType(&type))) return nullptr;
    type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    type->SetGUID(MF_MT_SUBTYPE, subtype);
    type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 44100);
    type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
    return type;
}
}

// Тип объявлен в AudioCodec.h, поэтому заголовок менять не нужно.
// Создаётся и удаляется в одном и том же потоке (COM)
struct AACENCODER {
    IMFTransform* mft = nullptr;
    std::deque<std::vector<uint8_t>> frames;   // готовые сырые кадры AAC
    LONGLONG time = 0;
    bool comStarted = false;
    bool mfStarted = false;

    ~AACENCODER() {
        ReleaseCom(mft);
        if (mfStarted) MFShutdown();
        if (comStarted) CoUninitialize();
    }

    bool Open(uint32_t bytesPerSecond) {
        const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        comStarted = SUCCEEDED(co);
        if (FAILED(co) && co != RPC_E_CHANGED_MODE) return false;
        mfStarted = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
        if (!mfStarted) return false;
        if (FAILED(CoCreateInstance(CLSID_AACMFTEncoder, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&mft)))) {
            return false;
        }

        IMFMediaType* input = AudioType(MFAudioFormat_PCM);
        IMFMediaType* output = AudioType(MFAudioFormat_AAC);
        bool ok = input && output;
        if (ok) {
            input->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
            input->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 44100 * 4);
            output->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, bytesPerSecond);
            output->SetUINT32(MF_MT_AAC_PAYLOAD_TYPE, 0);   // сырые кадры без ADTS
            ok = SUCCEEDED(mft->SetInputType(0, input, 0)) &&
                 SUCCEEDED(mft->SetOutputType(0, output, 0)) &&
                 SUCCEEDED(mft->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0));
        }
        ReleaseCom(input);
        ReleaseCom(output);
        return ok;
    }

    bool Encode(const int16_t* pcm) {
        const DWORD bytes = DWORD(AAC_FRAME * 2 * sizeof(int16_t));
        IMFMediaBuffer* buffer = nullptr;
        IMFSample* sample = nullptr;
        BYTE* data = nullptr;
        bool ok = SUCCEEDED(MFCreateMemoryBuffer(bytes, &buffer)) &&
                  SUCCEEDED(buffer->Lock(&data, nullptr, nullptr));
        if (ok) {
            std::memcpy(data, pcm, bytes);
            buffer->Unlock();
            const LONGLONG duration = LONGLONG(AAC_FRAME) * 10000000 / 44100;   // в 100 нс
            ok = SUCCEEDED(buffer->SetCurrentLength(bytes)) &&
                 SUCCEEDED(MFCreateSample(&sample)) &&
                 SUCCEEDED(sample->AddBuffer(buffer)) &&
                 SUCCEEDED(sample->SetSampleTime(time)) &&
                 SUCCEEDED(sample->SetSampleDuration(duration)) &&
                 SUCCEEDED(mft->ProcessInput(0, sample, 0));
            time += duration;
        }
        ReleaseCom(sample);
        ReleaseCom(buffer);
        return ok && Drain();
    }

    // Забираем всё, что энкодер уже выдал
    bool Drain() {
        MFT_OUTPUT_STREAM_INFO info = {};
        if (FAILED(mft->GetOutputStreamInfo(0, &info))) return false;
        const bool ownSample = !(info.dwFlags &
            (MFT_OUTPUT_STREAM_PROVIDES_SAMPLES | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES));

        for (;;) {
            MFT_OUTPUT_DATA_BUFFER out = {};
            if (ownSample) {
                IMFMediaBuffer* buffer = nullptr;
                const bool ok = SUCCEEDED(MFCreateMemoryBuffer((std::max)(info.cbSize, DWORD(2048)), &buffer)) &&
                                SUCCEEDED(MFCreateSample(&out.pSample)) &&
                                SUCCEEDED(out.pSample->AddBuffer(buffer));
                ReleaseCom(buffer);
                if (!ok) { ReleaseCom(out.pSample); return false; }
            }

            DWORD status = 0;
            const HRESULT hr = mft->ProcessOutput(0, 1, &out, &status);
            ReleaseCom(out.pEvents);

            bool copied = false;
            if (SUCCEEDED(hr) && out.pSample) {
                IMFMediaBuffer* buffer = nullptr;
                BYTE* data = nullptr;
                DWORD length = 0;
                if (SUCCEEDED(out.pSample->ConvertToContiguousBuffer(&buffer)) &&
                    SUCCEEDED(buffer->Lock(&data, nullptr, &length))) {
                    if (length > 0) frames.emplace_back(data, data + length);
                    buffer->Unlock();
                    copied = true;
                }
                ReleaseCom(buffer);
            }
            ReleaseCom(out.pSample);

            if (hr == MF_E_TRANSFORM_NEED_MORE_INPUT) return true;
            if (FAILED(hr) || !copied) return false;
        }
    }
};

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
            return false;   // тест: AAC выключен
            // MPEG-2/4 AAC LC, 44100 Гц, 2 канала
            const uint8_t object = (info[0] & 0x80) ? 0x80 : uint8_t(info[0] & 0x40);
            if (!object || !(info[1] & 0x01) || !(info[2] & 0x04)) return false;
            uint32_t peer = (uint32_t(info[3] & 0x7F) << 16) | (uint32_t(info[4]) << 8) | info[5];
            const uint32_t rate = (peer == 0) ? AAC_MAX_BITRATE : (std::min)(peer, AAC_MAX_BITRATE);
            if (rate < AAC_MIN_BITRATE) return false;
            out.type = CodecType::AAC;
            out.seid = seid;
            out.bitrate = rate;
            out.config = { CODEC_AAC, object, 0x01, 0x04,
                uint8_t((rate >> 16) & 0x7F), uint8_t(rate >> 8), uint8_t(rate) };
            return true;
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
    delete m_aac;
}

bool AudioEncoder::Init(CodecType type, size_t mtu, uint32_t bitrate) {
    m_type = type;
    m_mtu = mtu;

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
    if (type == CodecType::AAC) {
        if (mtu < 128) return false;
        // Наибольший из битрейтов энкодера, при котором кадр помещается в пакет
        const uint32_t fit = uint32_t((mtu - 12 - 16) * 8 * 44100 / AAC_FRAME);
        uint32_t bytesPerSecond = 0;
        for (uint32_t candidate : { 24000u, 20000u, 16000u, 12000u }) {
            // Кадры энкодера Windows разного размера: оставляем запас 15% до MTU
            if (candidate * 8 <= bitrate && candidate * 8 <= fit * 85 / 100) { bytesPerSecond = candidate; break; }
        }
        if (bytesPerSecond == 0) return false;

        delete m_aac;
        m_aac = new AACENCODER();
        m_samples = AAC_FRAME;
        if (m_aac->Open(bytesPerSecond)) return true;
        std::cout << "  [CODEC] Системный AAC-энкодер Windows недоступен.\n";
        return false;
    }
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
    if (m_type == CodecType::AAC) {
        if (!m_aac || !m_aac->Encode(pcm)) return false;
        if (!m_aac->frames.empty()) {
            RtpHeader(packet);
            // Бит M: в пакете целый AudioMuxElement. Без него наушники ждут продолжения
            packet[1] |= 0x80;
            AppendLatm(packet, m_aac->frames.front());
            m_aac->frames.pop_front();
            if (packet.size() > m_mtu) {   // не влезает в MTU наушников - пропуск
                std::cout << "  [CODEC] Кадр AAC " << packet.size() << " байт больше MTU "
                    << m_mtu << ", пропущен.\n";
                packet.clear();
            }
        }
        return true;
    }
    return false;
}
