#pragma once

#include "UsbTransport.h"
#include "AudioCapture.h"
#include "SbcEncoder.h"
#include "AudioCodec.h"
#include <array>
#include <string>
#include <vector>
#include <atomic>
#include <thread>
#include <cstdint>

struct BtDeviceInfo {
    std::array<uint8_t, 6> mac{};
    std::string name;
    int8_t rssi = 0;
    uint32_t cod = 0;   // Class of Device (3 байта из Inquiry)
    std::string MacToString() const;
    std::string TypeLabel() const;
};

class BtCore {
public:
    BtCore(UsbTransport& usb, AudioCapture& audio);
    ~BtCore();

    BtCore(const BtCore&) = delete;
    BtCore& operator=(const BtCore&) = delete;

    bool InitializeChip();
    std::vector<BtDeviceInfo> ScanDevices(uint8_t durationSeconds = 8);
    bool ConnectA2DP(const std::array<uint8_t, 6>& targetMac, uint32_t cod = 0);
    bool StartAudioStream();
    void Disconnect();

    bool IsConnected() const { return m_connected.load(); }

    static bool SaveSavedMac(const std::array<uint8_t, 6>& mac, uint32_t cod = 0, const std::string& filename = "DarkSoleil.cfg");
    static bool LoadSavedMac(std::array<uint8_t, 6>& outMac, uint32_t* outCod = nullptr, const std::string& filename = "DarkSoleil.cfg");

private:
    bool WaitForCommandComplete(uint16_t expectedOpcode, std::vector<uint8_t>& outEvent, uint32_t timeoutMs = 1000);
    std::string QueryRemoteName(const std::array<uint8_t, 6>& mac);
    std::string ParseEirName(const uint8_t* eirData, size_t len);
    bool SendL2capPacket(uint16_t cid, const std::vector<uint8_t>& payload);
    void AudioStreamLoop();

    UsbTransport& m_usb;
    AudioCapture& m_audio;
    SbcEncoder m_sbcEncoder;

    std::array<uint8_t, 6> m_localMac{};
    std::array<uint8_t, 6> m_remoteMac{};
    uint16_t m_aclHandle = 0x0000;
    uint16_t m_avdtpSignalingCid = 0x0040;
    uint16_t m_avdtpMediaCid = 0x0041;
    uint8_t m_remoteSeid = 0x01;
    uint32_t m_remoteCod = 0;
    CodecType m_codec = CodecType::SBC;
    uint32_t m_codecBitrate = 0;

    std::atomic<bool> m_connected{ false };
    std::atomic<bool> m_streaming{ false };
    std::thread m_streamThread;
};
