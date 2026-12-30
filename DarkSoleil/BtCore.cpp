#include "BtCore.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstring>
#include <chrono>
#include <cmath>

std::string BtDeviceInfo::MacToString() const {
    std::ostringstream oss;
    for (int i = 5; i >= 0; --i) {
        oss << std::hex << std::uppercase << std::setw(2) << std::setfill('0') << int(mac[i]);
        if (i > 0) oss << ":";
    }
    return oss.str();
}

BtCore::BtCore(UsbTransport& usb, AudioCapture& audio)
    : m_usb(usb), m_audio(audio) {
}

BtCore::~BtCore() {
    Disconnect();
}

bool BtCore::WaitForCommandComplete(uint16_t expectedOpcode, std::vector<uint8_t>& outEvent, uint32_t timeoutMs) {
    auto start = std::chrono::steady_clock::now();
    while (true) {
        auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count() > timeoutMs) {
            return false;
        }

        std::vector<uint8_t> ev;
        if (m_usb.ReadHciEvent(ev, 80)) {
            if (ev.size() >= 6 && ev[0] == 0x0E) {
                uint16_t opcode = ev[3] | (uint16_t(ev[4]) << 8);
                if (opcode == expectedOpcode) {
                    outEvent = std::move(ev);
                    return outEvent[5] == 0x00;
                }
            }
        }
    }
}

bool BtCore::InitializeChip() {
    std::cout << "  [*] Очистка буферов и сброс контроллера CSR8510...\n";

    std::vector<uint8_t> flushBuf;
    for (int i = 0; i < 15; ++i) {
        if (!m_usb.ReadHciEvent(flushBuf, 15)) break;
    }
    for (int i = 0; i < 15; ++i) {
        if (!m_usb.ReadAclData(flushBuf, 15)) break;
    }

    uint8_t hciReset[] = { 0x03, 0x0C, 0x00 };
    std::vector<uint8_t> ev;
    bool resetOk = false;

    for (int attempt = 0; attempt < 3; ++attempt) {
        if (m_usb.SendHciCommand(hciReset, sizeof(hciReset)) && WaitForCommandComplete(0x0C03, ev, 800)) {
            resetOk = true;
            break;
        }
        Sleep(150);
    }

    if (!resetOk) {
        std::cerr << "  [!] Чип не ответил на HCI_Reset. Переткните USB-адаптер.\n";
        return false;
    }

    uint8_t setEventMask[] = { 0x01, 0x0C, 0x08, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x3F };
    m_usb.SendHciCommand(setEventMask, sizeof(setEventMask));
    WaitForCommandComplete(0x0C01, ev, 500);

    uint8_t writeInqMode[] = { 0x45, 0x0C, 0x01, 0x02 };
    m_usb.SendHciCommand(writeInqMode, sizeof(writeInqMode));
    WaitForCommandComplete(0x0C45, ev, 500);

    uint8_t readBdAddr[] = { 0x09, 0x10, 0x00 };
    if (m_usb.SendHciCommand(readBdAddr, sizeof(readBdAddr))) {
        if (WaitForCommandComplete(0x1009, ev, 1000) && ev.size() >= 12) {
            std::memcpy(m_localMac.data(), &ev[6], 6);
            BtDeviceInfo selfInfo{ m_localMac, "DarkSoleil Host", 0 };
            std::cout << "  [+] Контроллер готов | MAC: " << selfInfo.MacToString() << "\n";
        }
    }

    uint8_t writeSsp[] = { 0x56, 0x0C, 0x01, 0x01 };
    m_usb.SendHciCommand(writeSsp, sizeof(writeSsp));
    WaitForCommandComplete(0x0C56, ev, 500);

    uint8_t writeScan[] = { 0x1A, 0x0C, 0x01, 0x03 };
    m_usb.SendHciCommand(writeScan, sizeof(writeScan));
    WaitForCommandComplete(0x0C1A, ev, 500);

    uint8_t clearFilter[] = { 0x05, 0x0C, 0x01, 0x00 };
    m_usb.SendHciCommand(clearFilter, sizeof(clearFilter));
    WaitForCommandComplete(0x0C05, ev, 500);

    return true;
}

std::string BtCore::ParseEirName(const uint8_t* eirData, size_t len) {
    size_t pos = 0;
    while (pos < len) {
        uint8_t fieldLen = eirData[pos];
        if (fieldLen == 0 || pos + 1 + fieldLen > len) break;
        uint8_t fieldType = eirData[pos + 1];
        if (fieldType == 0x08 || fieldType == 0x09) {
            return std::string(reinterpret_cast<const char*>(&eirData[pos + 2]), fieldLen - 1);
        }
        pos += 1 + fieldLen;
    }
    return "";
}

std::string BtCore::QueryRemoteName(const std::array<uint8_t, 6>& mac) {
    uint8_t req[13] = { 0x19, 0x04, 0x0A };
    std::memcpy(&req[3], mac.data(), 6);
    req[9] = 0x01;
    req[10] = 0x00;
    req[11] = 0x00;
    req[12] = 0x00;

    if (!m_usb.SendHciCommand(req, sizeof(req))) return "Без имени";

    auto start = std::chrono::steady_clock::now();
    while (std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start).count() < 3) {
        std::vector<uint8_t> ev;
        if (m_usb.ReadHciEvent(ev, 150)) {
            if (ev.size() >= 10 && ev[0] == 0x07) {
                if (ev[2] == 0x00) {
                    const char* namePtr = reinterpret_cast<const char*>(&ev[9]);
                    size_t maxLen = ev.size() - 9;
                    size_t actualLen = 0;
                    while (actualLen < maxLen && namePtr[actualLen] != '\0') ++actualLen;
                    if (actualLen > 0) return std::string(namePtr, actualLen);
                }
                break;
            }
        }
    }
    return "Без имени";
}
std::vector<BtDeviceInfo> BtCore::ScanDevices(uint8_t durationSeconds) {
    std::vector<BtDeviceInfo> found;
    uint8_t inquiryLen = (durationSeconds * 100) / 128;
    if (inquiryLen < 3) inquiryLen = 5;

    uint8_t inquiryCmd[] = { 0x01, 0x04, 0x05, 0x33, 0x8B, 0x9E, inquiryLen, 0x0F };
    std::cout << "\n  [~] Сканирование радиоэфира (" << int(durationSeconds) << " сек)...\n";

    if (!m_usb.SendHciCommand(inquiryCmd, sizeof(inquiryCmd))) return found;

    auto start = std::chrono::steady_clock::now();
    while (std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start).count() <= durationSeconds + 2) {
        std::vector<uint8_t> ev;
        if (m_usb.ReadHciEvent(ev, 200)) {
            if (ev.empty()) continue;
            if (ev[0] == 0x01) break;

            if (ev[0] == 0x2F && ev.size() >= 17) {
                BtDeviceInfo info;
                std::memcpy(info.mac.data(), &ev[3], 6);
                info.rssi = static_cast<int8_t>(ev[16]);
                if (ev.size() > 17) {
                    info.name = ParseEirName(&ev[17], ev.size() - 17);
                }

                bool exists = false;
                for (auto& existing : found) {
                    if (existing.mac == info.mac) {
                        exists = true;
                        if (existing.name.empty() && !info.name.empty()) existing.name = info.name;
                        break;
                    }
                }
                if (!exists) {
                    found.push_back(info);
                    std::cout << "      -> Обнаружен сигнал: " << info.MacToString()
                        << " | Сигнал: " << int(info.rssi) << " dBm"
                        << (info.name.empty() ? "" : " | Имя: " + info.name) << "\n";
                }
            }
            else if ((ev[0] == 0x02 || ev[0] == 0x22) && ev.size() >= 10) {
                uint8_t numResponses = ev[2];
                size_t offset = 3;
                for (uint8_t i = 0; i < numResponses && offset + 6 <= ev.size(); ++i) {
                    BtDeviceInfo info;
                    std::memcpy(info.mac.data(), &ev[offset], 6);
                    info.rssi = (ev[0] == 0x22 && offset + 13 < ev.size()) ? static_cast<int8_t>(ev[offset + 13]) : 0;

                    bool exists = false;
                    for (const auto& existing : found) {
                        if (existing.mac == info.mac) { exists = true; break; }
                    }
                    if (!exists) {
                        found.push_back(info);
                        std::cout << "      -> Обнаружен сигнал: " << info.MacToString() << "\n";
                    }
                    offset += 14;
                }
            }
        }
    }

    uint8_t cancelCmd[] = { 0x02, 0x04, 0x00 };
    m_usb.SendHciCommand(cancelCmd, sizeof(cancelCmd));
    std::vector<uint8_t> dummy;
    WaitForCommandComplete(0x0402, dummy, 300);

    for (auto& dev : found) {
        if (dev.name.empty()) {
            std::cout << "  [*] Запрос имени для " << dev.MacToString() << "...\n";
            dev.name = QueryRemoteName(dev.mac);
        }
    }

    return found;
}

bool BtCore::SendL2capPacket(uint16_t cid, const std::vector<uint8_t>& payload) {
    if (!m_connected.load() || m_aclHandle == 0) return false;

    uint16_t l2capLen = uint16_t(payload.size());
    uint16_t aclTotalLen = l2capLen + 4;

    std::vector<uint8_t> packet(4 + aclTotalLen);
    uint16_t handleFlags = (m_aclHandle & 0x0FFF) | (0x02 << 12);
    packet[0] = uint8_t(handleFlags & 0xFF);
    packet[1] = uint8_t((handleFlags >> 8) & 0xFF);
    packet[2] = uint8_t(aclTotalLen & 0xFF);
    packet[3] = uint8_t((aclTotalLen >> 8) & 0xFF);

    packet[4] = uint8_t(l2capLen & 0xFF);
    packet[5] = uint8_t((l2capLen >> 8) & 0xFF);
    packet[6] = uint8_t(cid & 0xFF);
    packet[7] = uint8_t((cid >> 8) & 0xFF);

    if (!payload.empty()) {
        std::memcpy(&packet[8], payload.data(), payload.size());
    }

    return m_usb.SendAclData(packet.data(), uint16_t(packet.size()));
}

bool BtCore::ConnectA2DP(const std::array<uint8_t, 6>& targetMac) {
    Disconnect();
    m_remoteMac = targetMac;

    BtDeviceInfo targetInfo{ targetMac, "", 0 };
    std::cout << "  [BT] Установка ACL-соединения с " << targetInfo.MacToString() << "...\n";

    uint8_t createConn[16] = { 0x05, 0x04, 0x0D };
    std::memcpy(&createConn[3], targetMac.data(), 6);
    createConn[9] = 0x18;
    createConn[10] = 0xCC;
    createConn[11] = 0x01;
    createConn[12] = 0x00;
    createConn[13] = 0x00;
    createConn[14] = 0x00;
    createConn[15] = 0x00;

    if (!m_usb.SendHciCommand(createConn, sizeof(createConn))) return false;

    auto handleHciEvent = [&](const std::vector<uint8_t>& ev) {
        if (ev.empty()) return;
        if (ev[0] == 0x17 && ev.size() >= 8) {
            uint8_t negReply[9] = { 0x0C, 0x04, 0x06 };
            std::memcpy(&negReply[3], &ev[2], 6);
            m_usb.SendHciCommand(negReply, sizeof(negReply));
        }
        else if (ev[0] == 0x31 && ev.size() >= 8) {
            uint8_t ioReply[12] = { 0x2B, 0x04, 0x09 };
            std::memcpy(&ioReply[3], &ev[2], 6);
            ioReply[9] = 0x03;
            ioReply[10] = 0x00;
            ioReply[11] = 0x00;
            m_usb.SendHciCommand(ioReply, sizeof(ioReply));
        }
        else if (ev[0] == 0x33 && ev.size() >= 8) {
            uint8_t confReply[9] = { 0x2C, 0x04, 0x06 };
            std::memcpy(&confReply[3], &ev[2], 6);
            m_usb.SendHciCommand(confReply, sizeof(confReply));
        }
        else if (ev[0] == 0x18) {
            std::cout << "  [+] Ключ сопряжения (Link Key) сгенерирован наушниками!\n";
        }
        };

    auto start = std::chrono::steady_clock::now();
    bool aclReady = false;
    while (std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start).count() < 10) {
        std::vector<uint8_t> ev;
        if (m_usb.ReadHciEvent(ev, 200)) {
            if (ev.empty()) continue;
            handleHciEvent(ev);

            if (ev[0] == 0x03 && ev.size() >= 13) {
                if (ev[2] == 0x00) {
                    m_aclHandle = ev[3] | (uint16_t(ev[4]) << 8);
                    aclReady = true;
                    break;
                }
                else {
                    std::cerr << "  [BT] Ошибка создания соединения (код HCI: 0x" << std::hex << int(ev[2]) << std::dec << ").\n";
                    return false;
                }
            }
        }
    }

    if (!aclReady) {
        std::cerr << "  [BT] Таймаут подключения к наушникам. Проверьте, включены ли они.\n";
        return false;
    }

    m_connected.store(true);
    std::cout << "  [BT] ACL-канал открыт (Handle: 0x" << std::hex << m_aclHandle << std::dec << "). Аутентификация...\n";

    uint8_t authCmd[5] = {
        0x11, 0x04, 0x02,
        uint8_t(m_aclHandle & 0xFF),
        uint8_t((m_aclHandle >> 8) & 0xFF)
    };
    m_usb.SendHciCommand(authCmd, sizeof(authCmd));

    auto authStart = std::chrono::steady_clock::now();
    while (std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - authStart).count() < 6) {
        std::vector<uint8_t> ev;
        if (m_usb.ReadHciEvent(ev, 150)) {
            if (ev.empty()) continue;
            handleHciEvent(ev);
            if (ev[0] == 0x06 && ev.size() >= 5) {
                std::cout << "  [BT] Аутентификация завершена (статус: 0x" << std::hex << int(ev[2]) << std::dec << ").\n";
                break;
            }
        }
    }

    uint8_t encCmd[6] = {
        0x13, 0x04, 0x03,
        uint8_t(m_aclHandle & 0xFF),
        uint8_t((m_aclHandle >> 8) & 0xFF),
        0x01
    };
    m_usb.SendHciCommand(encCmd, sizeof(encCmd));
    Sleep(300);
    auto waitL2capResponse = [&](uint16_t expectedLocalCid, uint8_t expectedCode, std::vector<uint8_t>& outPayload, int timeoutMs) -> bool {
        auto t0 = std::chrono::steady_clock::now();
        while (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count() < timeoutMs) {
            std::vector<uint8_t> ev;
            if (m_usb.ReadHciEvent(ev, 10)) handleHciEvent(ev);

            std::vector<uint8_t> acl;
            if (m_usb.ReadAclData(acl, 60) && acl.size() >= 9) {
                uint16_t cid = acl[6] | (uint16_t(acl[7]) << 8);
                uint8_t code = acl[8];

                if (cid == 0x0001 && code == 0x04 && acl.size() >= 14) {
                    uint8_t reqId = acl[9];
                    uint16_t ourCid = acl[12] | (uint16_t(acl[13]) << 8);
                    uint16_t peerCid = (ourCid == 0x0041) ? m_avdtpMediaCid : m_avdtpSignalingCid;
                    std::vector<uint8_t> cfgRsp = {
                        0x05, reqId, 0x06, 0x00,
                        uint8_t(peerCid & 0xFF), uint8_t(peerCid >> 8),
                        0x00, 0x00, 0x00, 0x00
                    };
                    SendL2capPacket(0x0001, cfgRsp);
                    continue;
                }

                if (cid == expectedLocalCid && code == expectedCode) {
                    outPayload.assign(acl.begin() + 8, acl.end());
                    return true;
                }
            }
        }
        return false;
        };

    std::vector<uint8_t> resp;

    std::vector<uint8_t> l2capConnReq = { 0x02, 0x01, 0x04, 0x00, 0x19, 0x00, 0x40, 0x00 };
    SendL2capPacket(0x0001, l2capConnReq);
    if (waitL2capResponse(0x0001, 0x03, resp, 2000) && resp.size() >= 12) {
        m_avdtpSignalingCid = resp[4] | (uint16_t(resp[5]) << 8);
        std::cout << "  [BT] Сигнальный канал L2CAP открыт (Remote CID: 0x" << std::hex << m_avdtpSignalingCid << std::dec << ")\n";
        std::vector<uint8_t> cfgReq = {
            0x04, 0x02, 0x08, 0x00,
            uint8_t(m_avdtpSignalingCid & 0xFF), uint8_t(m_avdtpSignalingCid >> 8),
            0x00, 0x00, 0x01, 0x02, 0xA0, 0x02
        };
        SendL2capPacket(0x0001, cfgReq);
        waitL2capResponse(0x0001, 0x05, resp, 800);
    }

    std::vector<uint8_t> avdtpDiscover = { 0x00, 0x01 };
    SendL2capPacket(m_avdtpSignalingCid, avdtpDiscover);
    if (waitL2capResponse(0x0040, 0x02, resp, 1500) && resp.size() >= 4) {
        for (size_t i = 2; i + 1 < resp.size(); i += 2) {
            uint8_t seid = resp[i] >> 2;
            uint8_t mediaType = resp[i + 1] >> 4;
            bool isSink = (resp[i + 1] & 0x08) != 0;
            if (mediaType == 0x00 && isSink) {
                m_remoteSeid = seid;
                std::cout << "  [BT] Найден Audio Sink SEID наушников: " << int(m_remoteSeid) << "\n";
                break;
            }
        }
    }

    std::vector<uint8_t> avdtpSetConfig = {
        0x10, 0x03,
        uint8_t(m_remoteSeid << 2),
        0x04,
        0x01, 0x00,
        0x07, 0x06,
        0x00, 0x00,
        0x22,
        0x15,
        0x02, 0x35
    };
    SendL2capPacket(m_avdtpSignalingCid, avdtpSetConfig);
    waitL2capResponse(0x0040, 0x12, resp, 800);

    std::vector<uint8_t> avdtpOpen = { 0x20, 0x06, uint8_t(m_remoteSeid << 2) };
    SendL2capPacket(m_avdtpSignalingCid, avdtpOpen);
    waitL2capResponse(0x0040, 0x22, resp, 800);

    std::vector<uint8_t> l2capMediaReq = { 0x02, 0x03, 0x04, 0x00, 0x19, 0x00, 0x41, 0x00 };
    SendL2capPacket(0x0001, l2capMediaReq);
    if (waitL2capResponse(0x0001, 0x03, resp, 1500) && resp.size() >= 12) {
        m_avdtpMediaCid = resp[4] | (uint16_t(resp[5]) << 8);
        std::cout << "  [BT] Медиа-канал L2CAP открыт (Remote Media CID: 0x" << std::hex << m_avdtpMediaCid << std::dec << ")\n";
        std::vector<uint8_t> cfgMedia = {
            0x04, 0x04, 0x08, 0x00,
            uint8_t(m_avdtpMediaCid & 0xFF), uint8_t(m_avdtpMediaCid >> 8),
            0x00, 0x00, 0x01, 0x02, 0xA0, 0x02
        };
        SendL2capPacket(0x0001, cfgMedia);
        waitL2capResponse(0x0001, 0x05, resp, 800);
    }

    std::vector<uint8_t> avdtpStart = { 0x30, 0x07, uint8_t(m_remoteSeid << 2) };
    SendL2capPacket(m_avdtpSignalingCid, avdtpStart);
    waitL2capResponse(0x0040, 0x32, resp, 800);

    std::cout << "  [BT] Профиль A2DP Stereo (44.1 кГц, Bitpool 53) активирован!\n";
    return true;
}

bool BtCore::StartAudioStream() {
    if (!m_connected.load() || m_streaming.load()) return false;
    m_sbcEncoder.Reset();
    m_streaming.store(true);
    m_streamThread = std::thread(&BtCore::AudioStreamLoop, this);
    return true;
}

void BtCore::AudioStreamLoop() {
    std::cout << "  [STREAM] Потоковая передача стереозвука в наушники запущена!\n";
    uint16_t rtpSeq = 1;
    uint32_t rtpTimestamp = 0;

    constexpr size_t FRAMES_PER_PACKET = 5;
    constexpr size_t SAMPLES_PER_FRAME = 128 * 2;
    auto nextPacketTime = std::chrono::steady_clock::now();
    int logCounter = 0;

    while (m_streaming.load() && m_connected.load()) {
        std::vector<int16_t> pcm;
        size_t got = m_audio.PopSamples(pcm, FRAMES_PER_PACKET * SAMPLES_PER_FRAME);

        if (got < FRAMES_PER_PACKET * SAMPLES_PER_FRAME) {
            Sleep(2);
            continue;
        }

        if (++logCounter >= 70) {
            logCounter = 0;
            int16_t peak = 0;
            for (int16_t s : pcm) {
                int16_t val = (s < 0) ? -s : s;
                if (val > peak) peak = val;
            }
            std::cout << "  [AUDIO-LVL] Пик сигнала с Windows: " << peak << " / 32767\n";
        }

        std::vector<uint8_t> mediaPacket;
        mediaPacket.reserve(13 + FRAMES_PER_PACKET * 118);

        mediaPacket.push_back(0x80);
        mediaPacket.push_back(0x60);
        mediaPacket.push_back(uint8_t((rtpSeq >> 8) & 0xFF));
        mediaPacket.push_back(uint8_t(rtpSeq & 0xFF));
        rtpSeq++;

        mediaPacket.push_back(uint8_t((rtpTimestamp >> 24) & 0xFF));
        mediaPacket.push_back(uint8_t((rtpTimestamp >> 16) & 0xFF));
        mediaPacket.push_back(uint8_t((rtpTimestamp >> 8) & 0xFF));
        mediaPacket.push_back(uint8_t(rtpTimestamp & 0xFF));
        rtpTimestamp += 128 * FRAMES_PER_PACKET;

        mediaPacket.push_back(0x00);
        mediaPacket.push_back(0x00);
        mediaPacket.push_back(0x00);
        mediaPacket.push_back(0x01);

        mediaPacket.push_back(uint8_t(FRAMES_PER_PACKET));

        for (size_t f = 0; f < FRAMES_PER_PACKET; ++f) {
            auto sbcFrame = m_sbcEncoder.EncodeFrame(&pcm[f * SAMPLES_PER_FRAME]);
            mediaPacket.insert(mediaPacket.end(), sbcFrame.begin(), sbcFrame.end());
        }

        if (!SendL2capPacket(m_avdtpMediaCid, mediaPacket)) {
            std::cerr << "  [STREAM] Ошибка отправки аудиопакета.\n";
            m_connected.store(false);
            break;
        }

        nextPacketTime += std::chrono::microseconds(14512);
        auto now = std::chrono::steady_clock::now();
        if (nextPacketTime > now) {
            std::this_thread::sleep_until(nextPacketTime);
        }
        else {
            nextPacketTime = now;
        }
    }
}

void BtCore::Disconnect() {
    if (m_streaming.exchange(false)) {
        if (m_streamThread.joinable()) {
            m_streamThread.join();
        }
    }
    if (m_connected.exchange(false) && m_aclHandle != 0 && m_usb.IsOpen()) {
        std::cout << "  [BT] Разрыв соединения с наушниками...\n";
        std::vector<uint8_t> discCmd = {
            0x06, 0x04, 0x03,
            uint8_t(m_aclHandle & 0xFF),
            uint8_t((m_aclHandle >> 8) & 0xFF),
            0x13
        };
        m_usb.SendHciCommand(discCmd.data(), uint16_t(discCmd.size()));
        Sleep(100);
    }
    m_aclHandle = 0;
}

bool BtCore::SaveSavedMac(const std::array<uint8_t, 6>& mac, const std::string& filename) {
    std::ofstream file(filename, std::ios::trunc);
    if (!file.is_open()) return false;
    for (int i = 0; i < 6; ++i) {
        int val = mac[i];
        file << std::hex << std::setw(2) << std::setfill('0') << val;
        if (i < 5) file << " ";
    }
    return true;
}

bool BtCore::LoadSavedMac(std::array<uint8_t, 6>& outMac, const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) return false;
    for (int i = 0; i < 6; ++i) {
        unsigned int byteVal = 0;
        if (!(file >> std::hex >> byteVal)) return false;
        outMac[i] = uint8_t(byteVal & 0xFF);
    }
    return true;
}
