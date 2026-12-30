#include "SbcEncoder.h"
#include <cstring>
#include <algorithm>
#include <cmath>

static constexpr int32_t SBC_PROTO_8[80] = {
       0,    15,    53,   119,   209,   314,   415,   486,
     495,   412,   214,  -104,  -523, -1001, -1472, -1849,
   -2031, -1918, -1425,  -499,   872,  2656,  4772,  7099,
    9487, 11769, 13781, 15374, 16429, 16863, 16638, 15763,
   14290, 12312,  9952,  7356,  4683,  2092,  -268, -2275,
   -3842, -4917, -5486, -5572, -5229, -4535, -3589, -2498,
   -1371,  -305,   616,  1334,  1814,  2047,  2051,  1864,
    1539,  1135,   712,   322,     5,  -214,  -327,  -345,
    -293,  -201,  -101,   -18,    33,    51,    44,    25,
       6,    -6,   -10,   -8,    -4,    -1,     0,     0
};

SbcEncoder::SbcEncoder() {
    Reset();
}

void SbcEncoder::Reset() {
    for (int ch = 0; ch < 2; ++ch) {
        m_x[ch].fill(0);
        m_position[ch] = 0;
    }
}

void SbcEncoder::AnalyzeChannel(int ch, const int16_t* pcm, int32_t sbSamples[16][8]) {
    int pos = m_position[ch];

    for (int blk = 0; blk < 16; ++blk) {
        pos = (pos == 0) ? 72 : (pos - 8);
        for (int i = 0; i < 8; ++i) {
            m_x[ch][pos + (7 - i)] = int32_t(pcm[(blk * 8 + i) * 2 + ch]);
        }

        int32_t z[16] = {};
        for (int i = 0; i < 16; ++i) {
            int64_t sum = 0;
            for (int j = 0; j < 5; ++j) {
                int idx = (pos + i + j * 16) % 80;
                sum += int64_t(m_x[ch][idx]) * int64_t(SBC_PROTO_8[i + j * 16]);
            }
            z[i] = int32_t(sum >> 15);
        }

        constexpr double PI = 3.14159265358979323846;
        for (int sb = 0; sb < 8; ++sb) {
            double acc = 0.0;
            for (int k = 0; k < 16; ++k) {
                double angle = (double(2 * sb + 1) * double(k - 4) * PI) / 16.0;
                acc += double(z[k]) * std::cos(angle);
            }
            sbSamples[blk][sb] = int32_t(acc) >> 3;
        }
    }

    m_position[ch] = pos;
}

uint8_t SbcEncoder::ComputeCrc8(const uint8_t* data, size_t bits) {
    uint8_t crc = 0x0F;
    size_t fullBytes = bits / 8;
    for (size_t i = 0; i < fullBytes; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc & 0x80) ? uint8_t((crc << 1) ^ 0x1D) : uint8_t(crc << 1);
        }
    }
    return crc;
}
std::vector<uint8_t> SbcEncoder::EncodeFrame(const int16_t* interleavedPcm) {
    constexpr size_t FRAME_BYTES = 118;
    std::vector<uint8_t> frame(FRAME_BYTES, 0);

    frame.at(0) = 0x9C;
    frame.at(1) = 0xB9;
    frame.at(2) = 0x35;

    int32_t sbSamples[2][16][8] = {};
    AnalyzeChannel(0, interleavedPcm, sbSamples[0]);
    AnalyzeChannel(1, interleavedPcm, sbSamples[1]);

    uint8_t scaleFactor[2][8] = {};
    for (int ch = 0; ch < 2; ++ch) {
        for (int sb = 0; sb < 8; ++sb) {
            uint32_t maxVal = 0;
            for (int blk = 0; blk < 16; ++blk) {
                uint32_t v = uint32_t(std::abs(sbSamples[ch][blk][sb]));
                if (v > maxVal) maxVal = v;
            }
            uint8_t sf = 0;
            while (sf < 15 && (uint32_t(1) << (sf + 1)) <= (maxVal >> 1)) {
                ++sf;
            }
            scaleFactor[ch][sb] = sf;
        }
    }

    for (int ch = 0; ch < 2; ++ch) {
        for (int sb = 0; sb < 4; ++sb) {
            uint8_t hi = scaleFactor[ch][sb * 2] & 0x0F;
            uint8_t lo = scaleFactor[ch][sb * 2 + 1] & 0x0F;
            frame.at(4 + ch * 4 + sb) = uint8_t((hi << 4) | lo);
        }
    }

    uint8_t crcInput[10] = {};
    crcInput[0] = frame.at(1);
    crcInput[1] = frame.at(2);
    std::memcpy(&crcInput[2], &frame[4], 8);
    frame.at(3) = ComputeCrc8(crcInput, 80);

    int bits[2][8] = {};
    int bitneed[2][8] = {};
    int maxBitneed = 0;
    for (int ch = 0; ch < 2; ++ch) {
        for (int sb = 0; sb < 8; ++sb) {
            bitneed[ch][sb] = int(scaleFactor[ch][sb]);
            if (bitneed[ch][sb] > maxBitneed) maxBitneed = bitneed[ch][sb];
        }
    }

    int bitcount = 0;
    int slicecount = 0;
    int bitslice = maxBitneed + 1;
    do {
        --bitslice;
        bitcount += slicecount;
        slicecount = 0;
        for (int ch = 0; ch < 2; ++ch) {
            for (int sb = 0; sb < 8; ++sb) {
                if (bitneed[ch][sb] > bitslice + 1 && bitneed[ch][sb] < bitslice + 16) {
                    ++slicecount;
                }
                else if (bitneed[ch][sb] == bitslice + 1) {
                    slicecount += 2;
                }
            }
        }
    } while (bitcount + slicecount < 53);

    if (bitcount + slicecount == 53) {
        bitcount += slicecount;
        --bitslice;
    }

    for (int ch = 0; ch < 2; ++ch) {
        for (int sb = 0; sb < 8; ++sb) {
            if (bitneed[ch][sb] < bitslice + 2) {
                bits[ch][sb] = 0;
            }
            else {
                bits[ch][sb] = (std::min)(bitneed[ch][sb] - bitslice, 16);
            }
        }
    }

    int ch = 0, sb = 0;
    while (bitcount < 53) {
        if (bits[ch][sb] >= 2 && bits[ch][sb] < 16) {
            ++bits[ch][sb];
            ++bitcount;
        }
        else if (bitneed[ch][sb] == bitslice + 1 && 53 > bitcount + 1) {
            bits[ch][sb] = 2;
            bitcount += 2;
        }
        if (++sb == 8) {
            sb = 0;
            if (++ch == 2) break;
        }
    }

    ch = 0; sb = 0;
    while (bitcount < 53) {
        if (bits[ch][sb] < 16) {
            ++bits[ch][sb];
            ++bitcount;
        }
        if (++sb == 8) {
            sb = 0;
            if (++ch == 2) break;
        }
    }

    size_t bitPos = 12 * 8;
    auto writeBits = [&](uint32_t value, int numBits) {
        for (int b = numBits - 1; b >= 0; --b) {
            size_t byteIdx = bitPos >> 3;
            int bitOffset = 7 - int(bitPos & 7);
            if (byteIdx < FRAME_BYTES && ((value >> b) & 1)) {
                frame.at(byteIdx) |= uint8_t(1 << bitOffset);
            }
            ++bitPos;
        }
        };

    for (int blk = 0; blk < 16; ++blk) {
        for (int c = 0; c < 2; ++c) {
            for (int s = 0; s < 8; ++s) {
                int b = bits[c][s];
                if (b > 0) {
                    int32_t levels = (1 << b) - 1;
                    int32_t scalef = 1 << (scaleFactor[c][s] + 1);
                    int32_t sample = sbSamples[c][blk][s];
                    int64_t scaled = (int64_t(sample) + int64_t(scalef)) * int64_t(levels);
                    int32_t quant = int32_t(scaled / (2 * int64_t(scalef)));
                    quant = (std::clamp)(quant, 0, levels - 1);
                    writeBits(uint32_t(quant), b);
                }
            }
        }
    }

    return frame;
}
