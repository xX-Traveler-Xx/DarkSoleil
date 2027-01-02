#include "BtCore.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstring>
#include <chrono>
#include <cmath>
#include <algorithm>
#include <mutex>
#include <functional>
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")

// Отладочная статистика (пакеты, пик): 0 - выключена, 1 - включена
#define DS_SHOW_STATS 0
// Диагностика обмена с наушниками: 0 - выключена, 1 - включена
#define DS_DIAG 0
// Принудительно SBC вместо лучшего кодека: 0 - выключено, 1 - включено
#define DS_FORCE_SBC 1
// Канал заряда батареи (SDP/RFCOMM/HFP): 0 - выключен, 1 - включен
#define DS_BATTERY 1

namespace {
// Состояние канала (в программе один BtCore, поэтому BtCore.h не меняется)
std::mutex g_txMutex;                       // отправка ACL из двух потоков
std::atomic<uint16_t> g_aclMtu{ 27 };       // размер ACL-буфера адаптера
std::atomic<int> g_aclTotal{ 1 };           // всего ACL-буферов
std::atomic<int> g_aclCredits{ 1 };         // свободных сейчас
std::atomic<uint16_t> g_peerMediaMtu{ 672 };// L2CAP MTU наушников
std::atomic<bool> g_readersRun{ false };
std::thread g_eventThread;
std::thread g_aclThread;

// Диагностический вывод с временем (мс). При DS_DIAG 0 ничего не печатает
std::mutex g_diagMutex;
std::atomic<unsigned> g_diagCompleted{ 0 };   // пакетов подтверждено адаптером за интервал

void Diag(const std::string& text, const uint8_t* data = nullptr, size_t len = 0) {
#if DS_DIAG
    static const auto t0 = std::chrono::steady_clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    std::ostringstream out;
    out << "  [DIAG " << ms << "] " << text;
    if (data) {
        out << " |" << std::hex << std::setfill('0');
        for (size_t i = 0; i < len && i < 32; ++i) out << ' ' << std::setw(2) << int(data[i]);
        if (len > 32) out << " ...";
    }
    out << "\n";
    std::lock_guard<std::mutex> lock(g_diagMutex);
    std::cout << out.str();
#else
    (void)text; (void)data; (void)len;
#endif
}

// Учёт освободившихся буферов (HCI Number Of Completed Packets)
void TrackCredits(const std::vector<uint8_t>& ev) {
    if (ev.size() < 3 || ev[0] != 0x13) return;
    int done = 0;
    for (size_t i = 0, p = 3; i < ev[2] && p + 3 < ev.size(); ++i, p += 4) {
        done += ev[p + 2] | (ev[p + 3] << 8);
    }
    g_diagCompleted += unsigned(done);
    int cur = g_aclCredits.load();
    while (!g_aclCredits.compare_exchange_weak(cur, (std::min)(cur + done, g_aclTotal.load()))) {}
}

// Запоминаем MTU из L2CAP Configure Request для медиаканала
void TrackPeerMtu(const std::vector<uint8_t>& acl) {
    if (acl.size() < 16 || acl[8] != 0x04) return;
    const uint16_t ourCid = acl[12] | (uint16_t(acl[13]) << 8);
    if (ourCid != 0x0041) return;
    for (size_t p = 16; p + 1 < acl.size(); p += 2 + acl[p + 1]) {
        if ((acl[p] & 0x7F) == 0x01 && acl[p + 1] == 2 && p + 3 < acl.size()) {
            g_peerMediaMtu = uint16_t(acl[p + 2] | (acl[p + 3] << 8));
        }
    }
}

// Закрытие окна/выключение: main.cpp может не успеть, рвём связь сами
std::atomic<UsbTransport*> g_ctrlUsb{ nullptr };
std::atomic<uint16_t> g_ctrlHandle{ 0 };

BOOL WINAPI DisconnectOnClose(DWORD type) {
    if (type == CTRL_CLOSE_EVENT || type == CTRL_LOGOFF_EVENT || type == CTRL_SHUTDOWN_EVENT) {
        UsbTransport* usb = g_ctrlUsb.load();
        const uint16_t h = g_ctrlHandle.load();
        if (usb && h) {
            const uint8_t cmd[] = { 0x06, 0x04, 0x03, uint8_t(h & 0xFF), uint8_t(h >> 8), 0x13 };
            usb->SendHciCommand(cmd, sizeof(cmd));
        }
    }
    return FALSE;
}

// ---------- Заряд батареи: SDP -> RFCOMM -> HFP (AT-команды) ----------
// BATTERY-BEGIN
class BatteryLink {
public:
    using Sender = std::function<void(uint16_t, const std::vector<uint8_t>&)>;

    void Start(Sender sender, const std::string& label) {
        *this = BatteryLink();
        m_send = std::move(sender);
        m_label = label;
        m_send(0x0001, { 0x02, 0x10, 0x04, 0x00, 0x01, 0x00, SDP_CID, 0x00 });   // L2CAP к SDP (PSM 1)
    }

    // payload - данные L2CAP без заголовков. true, если пакет относится к нашим каналам
    bool OnPacket(uint16_t cid, const std::vector<uint8_t>& p) {
        if (!m_send) return false;
        if (cid == 0x0001) return OnSignal(p);
        if (cid == SDP_CID) { OnSdp(p); return true; }
        if (cid == RF_CID) { OnRfcomm(p); return true; }
        return false;
    }

private:
    static constexpr uint8_t SDP_CID = 0x42;
    static constexpr uint8_t RF_CID = 0x43;
    struct Channel { uint16_t remote = 0; bool cfgIn = false, cfgOut = false, ready = false; };

    Sender m_send;
    std::string m_label, m_line;
    Channel m_sdp, m_rf;
    std::vector<uint8_t> m_sdpData, m_txQueue;
    int m_sdpRounds = 0, m_txCredits = 0, m_percent = -1;
    size_t m_frameSize = 127;
    uint8_t m_dlci = 0;
    bool m_creditFlow = false, m_exact = false;

    bool OnSignal(const std::vector<uint8_t>& p) {
        if (p.size() < 6) return false;
        const uint8_t code = p[0], id = p[1];
        const uint16_t first = uint16_t(p[4] | (p[5] << 8));

        if (code == 0x03 && p.size() >= 10) {                    // Connection Response
            const uint16_t ours = uint16_t(p[6] | (p[7] << 8));
            Channel* ch = Find(ours);
            if (!ch) return false;
            const uint16_t result = uint16_t(p[8] | (p[9] << 8));
            if (result == 0) {
                ch->remote = first;
                m_send(0x0001, { 0x04, uint8_t(ours == SDP_CID ? 0x11 : 0x13), 0x04, 0x00,
                    uint8_t(first & 0xFF), uint8_t(first >> 8), 0x00, 0x00 });
            }
            else if (result != 1) {
                std::cout << "  [БАТАРЕЯ] Устройство отклонило канал, заряд недоступен.\n";
            }
            return true;
        }

        Channel* ch = Find(first);
        if (!ch) return false;
        if (code == 0x04) {                                      // Configure Request
            m_send(0x0001, { 0x05, id, 0x06, 0x00, uint8_t(ch->remote & 0xFF), uint8_t(ch->remote >> 8), 0, 0, 0, 0 });
            ch->cfgIn = true;
        }
        else if (code == 0x05) {                                 // Configure Response
            if (p.size() >= 10 && p[8] == 0 && p[9] == 0) ch->cfgOut = true;
        }
        else if (code == 0x06 && p.size() >= 8) {                // Disconnection Request
            m_send(0x0001, { 0x07, id, 0x04, 0x00, p[4], p[5], p[6], p[7] });
            ch->ready = false;
            return true;
        }
        else {
            return true;
        }

        if (ch->cfgIn && ch->cfgOut && !ch->ready) {
            ch->ready = true;
            Diag(first == SDP_CID ? "Батарея: канал SDP открыт" : "Батарея: канал RFCOMM открыт");
            if (first == SDP_CID) SendSdpRequest({ 0x00 });
            else SendFrame(0, 0x3F, {});                          // SABM на DLCI 0
        }
        return true;
    }

    Channel* Find(uint16_t ourCid) {
        if (ourCid == SDP_CID) return &m_sdp;
        if (ourCid == RF_CID) return &m_rf;
        return nullptr;
    }

    // Ищем RFCOMM-канал сервиса Hands-Free (UUID 0x111E)
    void SendSdpRequest(const std::vector<uint8_t>& continuation) {
        std::vector<uint8_t> params = { 0x35, 0x03, 0x19, 0x11, 0x1E, 0x01, 0x00, 0x35, 0x03, 0x09, 0x00, 0x04 };
        params.insert(params.end(), continuation.begin(), continuation.end());
        std::vector<uint8_t> pdu = { 0x06, 0x00, 0x01, 0x00, uint8_t(params.size()) };
        pdu.insert(pdu.end(), params.begin(), params.end());
        m_send(m_sdp.remote, pdu);
    }

    void OnSdp(const std::vector<uint8_t>& p) {
        if (p.size() < 8 || p[0] != 0x07) return;
        const size_t count = (size_t(p[5]) << 8) | p[6];
        if (7 + count >= p.size()) return;
        m_sdpData.insert(m_sdpData.end(), p.begin() + 7, p.begin() + 7 + count);

        const size_t cont = 7 + count;
        if (p[cont] != 0 && cont + 1 + p[cont] <= p.size() && ++m_sdpRounds < 32) {
            SendSdpRequest(std::vector<uint8_t>(p.begin() + cont, p.begin() + cont + 1 + p[cont]));
            return;
        }

        uint8_t channel = 0;
        for (size_t i = 0; i + 4 < m_sdpData.size(); ++i) {
            if (m_sdpData[i] == 0x19 && m_sdpData[i + 1] == 0x00 && m_sdpData[i + 2] == 0x03 && m_sdpData[i + 3] == 0x08) {
                channel = m_sdpData[i + 4];
                break;
            }
        }
        m_send(0x0001, { 0x06, 0x12, 0x04, 0x00, uint8_t(m_sdp.remote & 0xFF), uint8_t(m_sdp.remote >> 8), SDP_CID, 0x00 });
        if (channel == 0 || channel > 30) {
            std::cout << "  [БАТАРЕЯ] Устройство не поддерживает Hands-Free, заряд недоступен.\n";
            return;
        }
        m_dlci = uint8_t(channel << 1);
        m_send(0x0001, { 0x02, 0x14, 0x04, 0x00, 0x03, 0x00, RF_CID, 0x00 });     // L2CAP к RFCOMM (PSM 3)
    }

    static uint8_t Fcs(const uint8_t* data, size_t len) {
        uint8_t crc = 0xFF;
        for (size_t i = 0; i < len; ++i) {
            crc ^= data[i];
            for (int b = 0; b < 8; ++b) crc = (crc & 1) ? uint8_t((crc >> 1) ^ 0xE0) : uint8_t(crc >> 1);
        }
        return uint8_t(0xFF - crc);
    }

    // credits >= 0: кадр UIH с байтом кредитов
    void SendFrame(uint8_t dlci, uint8_t control, const std::vector<uint8_t>& data, int credits = -1) {
        const uint8_t cr = (control == 0x73) ? 0x00 : 0x02;
        std::vector<uint8_t> f = { uint8_t((dlci << 2) | cr | 0x01), control };
        if (data.size() < 128) f.push_back(uint8_t((data.size() << 1) | 1));
        else {
            f.push_back(uint8_t((data.size() << 1) & 0xFE));
            f.push_back(uint8_t(data.size() >> 7));
        }
        const uint8_t fcs = Fcs(f.data(), (control & 0xEF) == 0xEF ? 2 : f.size());
        if (credits >= 0) f.push_back(uint8_t(credits));
        f.insert(f.end(), data.begin(), data.end());
        f.push_back(fcs);
        m_send(m_rf.remote, f);
    }

    void OnRfcomm(const std::vector<uint8_t>& p) {
        if (p.size() < 4) return;
        const uint8_t dlci = p[0] >> 2, control = p[1], type = control & 0xEF;
        size_t len = p[2] >> 1, pos = 3;
        if (!(p[2] & 1)) len |= size_t(p[pos++]) << 7;

        if (type == 0x63) {                                      // UA
            if (dlci == 0) {
                SendFrame(0, 0xEF, { 0x83, 0x11, m_dlci, 0xF0, 0x00, 0x00, 127, 0x00, 0x00, 0x07 }); // PN
            }
            else if (dlci == m_dlci) {
                SendFrame(0, 0xEF, { 0xE3, 0x05, uint8_t((m_dlci << 2) | 3), 0x8D });                 // MSC
                std::cout << "  [БАТАРЕЯ] Канал открыт, жду отчет о заряде от устройства...\n";
            }
            return;
        }
        if (type == 0x43) { SendFrame(dlci, 0x73, {}); return; } // DISC
        if (type == 0x0F) {                                      // DM
            std::cout << "  [БАТАРЕЯ] Устройство отказало в RFCOMM, заряд недоступен.\n";
            return;
        }
        if (type != 0xEF) return;

        if (dlci != 0 && (control & 0x10) && m_creditFlow) {
            if (pos >= p.size()) return;
            m_txCredits += p[pos++];
        }
        if (pos + len >= p.size()) return;
        const uint8_t* data = p.data() + pos;

        if (dlci == 0) {
            if (len < 2) return;
            const uint8_t cmd = data[0];
            const size_t n = data[1] >> 1;
            if (n + 2 > len) return;
            if (cmd == 0x81 && n >= 8) {                         // ответ PN
                m_creditFlow = (data[3] & 0xF0) == 0xE0;
                m_frameSize = size_t(data[6] | (data[7] << 8));
                if (m_frameSize == 0 || m_frameSize > 127) m_frameSize = 127;
                m_txCredits = m_creditFlow ? (data[9] & 0x07) : 0;
                SendFrame(m_dlci, 0x3F, {});                     // SABM на канал HFP
            }
            else if (cmd == 0xE3 || cmd == 0x93 || cmd == 0x53 || cmd == 0x23) {
                std::vector<uint8_t> rsp(data, data + 2 + n);
                rsp[0] = uint8_t(cmd & ~0x02);                   // та же команда как ответ
                SendFrame(0, 0xEF, rsp);
            }
        }
        else if (dlci == m_dlci && len > 0) {
            for (size_t i = 0; i < len; ++i) {
                if (data[i] == '\r') { OnAt(m_line); m_line.clear(); }
                else if (data[i] != '\n' && m_line.size() < 512) m_line += char(data[i]);
            }
            if (m_creditFlow) SendFrame(m_dlci, 0xFF, {}, 1);    // вернуть кредит
        }
        Flush();
    }

    void Flush() {
        while (!m_txQueue.empty() && (!m_creditFlow || m_txCredits > 0)) {
            const size_t n = (std::min)(m_frameSize, m_txQueue.size());
            SendFrame(m_dlci, 0xEF, std::vector<uint8_t>(m_txQueue.begin(), m_txQueue.begin() + n));
            m_txQueue.erase(m_txQueue.begin(), m_txQueue.begin() + n);
            if (m_creditFlow) --m_txCredits;
        }
    }

    void Reply(const std::string& text) {
        const std::string line = "\r\n" + text + "\r\n";
        m_txQueue.insert(m_txQueue.end(), line.begin(), line.end());
    }

    // Мы играем роль телефона (Audio Gateway)
    void OnAt(const std::string& at) {
        auto is = [&](const char* prefix) { return at.rfind(prefix, 0) == 0; };
        if (at.empty()) return;

        if (is("AT+BRSF=")) Reply("+BRSF: 1024");               // поддерживаем HF Indicators
        else if (is("AT+CIND=?")) Reply("+CIND: (\"service\",(0,1)),(\"call\",(0,1)),(\"callsetup\",(0-3)),"
            "(\"callheld\",(0-2)),(\"signal\",(0-5)),(\"roam\",(0,1)),(\"battchg\",(0-5))");
        else if (is("AT+CIND?")) Reply("+CIND: 1,0,0,0,5,0,5");
        else if (is("AT+BIND=?")) Reply("+BIND: (2)");           // 2 = уровень батареи
        else if (is("AT+BIND?")) Reply("+BIND: 2,1");
        else if (is("AT+XAPL=")) Reply("+XAPL=iPhone,2");        // разрешаем AT+IPHONEACCEV
        else if (is("AT+BIEV=")) {
            int indicator = 0, value = -1;
            if (ParseInts(at.substr(8), indicator, value) && indicator == 2 && value >= 0 && value <= 100) {
                m_exact = true;
                Report(value);
            }
        }
        else if (is("AT+IPHONEACCEV=")) {
            std::istringstream in(at.substr(15));
            int pairs = 0, key = 0, value = 0;
            char comma = 0;
            in >> pairs;
            for (int i = 0; i < pairs && (in >> comma >> key >> comma >> value); ++i) {
                if (key == 1 && value >= 0 && value <= 9 && !m_exact) Report((value + 1) * 10);
            }
        }
        else if (!(is("AT+BAC=") || is("AT+CMER=") || is("AT+BIND=") || is("AT+CMEE=") || is("AT+CLIP=") ||
                   is("AT+CCWA=") || is("AT+NREC=") || is("AT+VGS=") || is("AT+VGM="))) {
            Reply("ERROR");
            return;
        }
        Reply("OK");
    }

    static bool ParseInts(const std::string& s, int& a, int& b) {
        std::istringstream in(s);
        char comma = 0;
        return static_cast<bool>(in >> a >> comma >> b);
    }

    void Report(int percent) {
        if (percent == m_percent) return;
        m_percent = percent;
        std::cout << "  [БАТАРЕЯ] " << m_label << " заряд " << percent << "%"
            << (m_exact ? "" : " (шаг устройства 10%)") << "\n";
    }
};
// BATTERY-END

BatteryLink g_battery;                       // работает только в потоке приема ACL
}

std::string BtDeviceInfo::MacToString() const {
    std::ostringstream oss;
    for (int i = 5; i >= 0; --i) {
        oss << std::hex << std::uppercase << std::setw(2) << std::setfill('0') << int(mac[i]);
        if (i > 0) oss << ":";
    }
    return oss.str();
}

// Тип устройства по Class of Device
std::string BtDeviceInfo::TypeLabel() const {
    const uint32_t major = (cod >> 8) & 0x1F;
    const uint32_t minor = (cod >> 2) & 0x3F;
    if (major == 0x02) return minor == 3 ? "[СМАРТФОН]" : "[ТЕЛЕФОН]";
    if (major == 0x04) {
        if (minor == 1 || minor == 2 || minor == 6) return "[НАУШНИКИ]";
        return minor == 5 ? "[КОЛОНКА]" : "[АУДИО]";
    }
    if (major == 0x05) {
        const uint32_t kind = (cod >> 2) & 0x0F;
        if (kind == 1 || kind == 2) return "[ГЕЙМПАД]";
        const uint32_t input = (cod >> 6) & 0x03;
        if (input == 2) return "[МЫШЬ]";
        if (input != 0) return "[КЛАВИАТУРА]";
    }
    if (major == 0x01) return "[КОМПЬЮТЕР]";
    return "[?]";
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

    uint8_t readBufSize[] = { 0x05, 0x10, 0x00 };
    if (!m_usb.SendHciCommand(readBufSize, sizeof(readBufSize)) ||
        !WaitForCommandComplete(0x1005, ev, 1000) || ev.size() < 11) {
        std::cerr << "  [!] Адаптер не сообщил размер ACL-буфера.\n";
        return false;
    }
    g_aclMtu = uint16_t(ev[6] | (ev[7] << 8));
    g_aclTotal = ev[9] | (ev[10] << 8);
    g_aclCredits = g_aclTotal.load();
    if (g_aclMtu == 0 || g_aclTotal == 0) return false;
    std::cout << "  [+] ACL-буфер адаптера: " << g_aclMtu.load() << " байт x " << g_aclTotal.load() << "\n";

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
                info.cod = ev[11] | (uint32_t(ev[12]) << 8) | (uint32_t(ev[13]) << 16);
                if (ev.size() > 17) {
                    info.name = ParseEirName(&ev[17], ev.size() - 17);
                }

                bool exists = false;
                for (auto& existing : found) {
                    if (existing.mac == info.mac) {
                        exists = true;
                        if (existing.name.empty() && !info.name.empty()) existing.name = info.name;
                        existing.cod = info.cod;
                        break;
                    }
                }
                if (!exists) {
                    found.push_back(info);
                    std::cout << "      -> Обнаружен сигнал: " << info.TypeLabel() << " " << info.MacToString()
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
                    const size_t codPos = 3 + size_t(numResponses) * (ev[0] == 0x22 ? 8 : 9) + size_t(i) * 3;
                    if (codPos + 2 < ev.size()) {
                        info.cod = ev[codPos] | (uint32_t(ev[codPos + 1]) << 8) | (uint32_t(ev[codPos + 2]) << 16);
                    }

                    bool exists = false;
                    for (const auto& existing : found) {
                        if (existing.mac == info.mac) { exists = true; break; }
                    }
                    if (!exists) {
                        found.push_back(info);
                        std::cout << "      -> Обнаружен сигнал: " << info.TypeLabel() << " " << info.MacToString() << "\n";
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
    std::lock_guard<std::mutex> lock(g_txMutex);

    const uint16_t l2capLen = uint16_t(payload.size());
    std::vector<uint8_t> pdu = {
        uint8_t(l2capLen & 0xFF), uint8_t(l2capLen >> 8),
        uint8_t(cid & 0xFF), uint8_t(cid >> 8)
    };
    pdu.insert(pdu.end(), payload.begin(), payload.end());

    // Пакет больше буфера адаптера режем на ACL-фрагменты
    for (size_t offset = 0; offset < pdu.size(); ) {
        uint16_t chunk = uint16_t((std::min)(size_t(g_aclMtu.load()), pdu.size() - offset));
        // USB-передача длиной, кратной 64, не заканчивается коротким пакетом, а пустой (ZLP)
        // мы не шлём. Отдаём на байт меньше, остаток уйдёт следующим фрагментом
        if (chunk > 1 && (chunk + 4) % 64 == 0) --chunk;

        // Ждём свободный буфер. Пока нет потока событий, не блокируемся.
        if (g_readersRun.load()) {
            const ULONGLONG t0 = GetTickCount64();
            while (g_aclCredits.load() <= 0) {
                if (!m_connected.load()) return false;
                if (GetTickCount64() - t0 > 1000) {
                    std::cerr << "  [USB] Адаптер 1 с не освобождает ACL-буферы (пакет "
                        << pdu.size() << " байт).\n";
                    return false;
                }
                Sleep(1);
            }
        }

        std::vector<uint8_t> packet(4 + chunk);
        const uint16_t pb = (offset == 0) ? 0x02 : 0x01; // начало / продолжение
        const uint16_t handleFlags = uint16_t((m_aclHandle & 0x0FFF) | (pb << 12));
        packet[0] = uint8_t(handleFlags & 0xFF);
        packet[1] = uint8_t(handleFlags >> 8);
        packet[2] = uint8_t(chunk & 0xFF);
        packet[3] = uint8_t(chunk >> 8);
        std::memcpy(&packet[4], &pdu[offset], chunk);

        --g_aclCredits;
        if (!m_usb.SendAclData(packet.data(), uint32_t(packet.size()))) {
            const DWORD error = GetLastError();
            ++g_aclCredits;
            std::cerr << "  [USB] Ошибка записи ACL " << packet.size() << " байт, код Windows "
                << error << ".\n";
            return false;
        }
        offset += chunk;
    }
    return true;
}

bool BtCore::ConnectA2DP(const std::array<uint8_t, 6>& targetMac, uint32_t cod) {
    Disconnect();
    m_remoteMac = targetMac;
    m_remoteCod = cod;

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
        TrackCredits(ev);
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
    g_aclCredits = g_aclTotal.load();
    g_peerMediaMtu = 672;
    g_ctrlUsb = &m_usb;
    g_ctrlHandle = m_aclHandle;
    SetConsoleCtrlHandler(DisconnectOnClose, TRUE);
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

    // Состояние медиа-канала. Отдельный флаг: Remote CID наушников тоже может быть равен 0x0041
    m_avdtpMediaCid = 0x0041;
    bool mediaExpected = false;   // AVDTP Open отправлен, можно принимать медиа-канал
    bool mediaOpen = false;       // L2CAP Connection подтвержден
    bool mediaPeerCfg = false;    // ответили на Configure Request наушников для медиа-канала
    bool avdtpRejected = false;   // для диагностики: отказ, а не таймаут

    auto waitL2capResponse = [&](uint16_t expectedLocalCid, uint8_t expectedCode, std::vector<uint8_t>& outPayload, int timeoutMs) -> bool {
        auto t0 = std::chrono::steady_clock::now();
        while (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count() < timeoutMs) {
            std::vector<uint8_t> ev;
            if (m_usb.ReadHciEvent(ev, 10)) handleHciEvent(ev);

            std::vector<uint8_t> acl;
            if (m_usb.ReadAclData(acl, 60) && acl.size() >= 9) {
                uint16_t cid = acl[6] | (uint16_t(acl[7]) << 8);
                uint8_t code = acl[8];
                TrackPeerMtu(acl);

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
                    if (ourCid == 0x0041) {
                        mediaPeerCfg = true;
                        if (expectedCode == 0x04) return true;
                    }
                    continue;
                }

                // Information Request: отвечаем Not Supported
                if (cid == 0x0001 && code == 0x0A && acl.size() >= 14) {
                    SendL2capPacket(0x0001, { 0x0B, acl[9], 0x04, 0x00, acl[12], acl[13], 0x01, 0x00 });
                    continue;
                }

                // Сценарий А: наушники сами открывают медиа-канал (PSM 0x0019)
                if (mediaExpected && !mediaOpen && cid == 0x0001 && code == 0x02 && acl.size() >= 16 &&
                    (acl[12] | (uint16_t(acl[13]) << 8)) == 0x0019) {
                    m_avdtpMediaCid = acl[14] | (uint16_t(acl[15]) << 8);
                    // По спецификации L2CAP: destCid - наш канал, srcCid - канал наушников
                    SendL2capPacket(0x0001, { 0x03, acl[9], 0x08, 0x00, 0x41, 0x00, acl[14], acl[15], 0x00, 0x00, 0x00, 0x00 });
                    mediaOpen = true;
                    Diag("Медиа-канал открыли наушники");
                    if (expectedCode == 0x02) return true;
                    if (expectedCode == 0x03) return false;   // наш исходящий запрос больше не нужен
                    continue;
                }

                // Connection Pending: ждем финальный ответ
                if (expectedCode == 0x03 && cid == 0x0001 && code == 0x03 && acl.size() >= 18 &&
                    (acl[16] | (uint16_t(acl[17]) << 8)) == 0x0001) {
                    continue;
                }

                if (expectedLocalCid == 0x0040 && cid == 0x0040 && code == expectedCode + 1) {
                    std::cerr << "  [BT] Наушники отклонили AVDTP-команду (signal 0x" << std::hex
                        << int(acl.size() > 9 ? acl[9] : 0) << std::dec << ").\n";
                    avdtpRejected = true;
                    return false;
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
    std::vector<uint8_t> sinks;
    if (waitL2capResponse(0x0040, 0x02, resp, 1500) && resp.size() >= 4) {
        for (size_t i = 2; i + 1 < resp.size(); i += 2) {
            uint8_t seid = resp[i] >> 2;
            uint8_t mediaType = resp[i + 1] >> 4;
            bool isSink = (resp[i + 1] & 0x08) != 0;
            bool inUse = (resp[i] & 0x02) != 0;
            if (mediaType == 0x00 && isSink && !inUse) sinks.push_back(seid);
        }
    }
    if (!sinks.empty()) m_remoteSeid = sinks.front();

    // Спрашиваем у каждого Audio Sink, какой кодек он поддерживает
    std::vector<CodecChoice> choices;
    for (uint8_t seid : sinks) {
        SendL2capPacket(m_avdtpSignalingCid, { 0x40, 0x02, uint8_t(seid << 2) });
        CodecChoice choice;
        if (waitL2capResponse(0x0040, 0x42, resp, 800) && ParseCapabilities(resp, seid, choice)) {
            std::cout << "  [CODEC] SEID " << int(seid) << ": " << CodecName(choice.type) << "\n";
            choices.push_back(choice);
        }
    }
    // Лучший кодек первым, SBC остаётся запасным
    std::stable_sort(choices.begin(), choices.end(),
        [](const CodecChoice& a, const CodecChoice& b) { return a.type > b.type; });
    if (choices.empty() || choices.back().type != CodecType::SBC) choices.push_back(DefaultSbc(m_remoteSeid));
#if DS_FORCE_SBC
    choices.erase(choices.begin(), choices.end() - 1);   // SBC всегда последний
    Diag("Принудительно выбран SBC");
#endif

    for (size_t i = 0; i < choices.size(); ++i) {
        const CodecChoice& choice = choices[i];
        const bool last = (i + 1 == choices.size());

        AudioEncoder probe(m_sbcEncoder);
        if (!last && !probe.Init(choice.type, 672, choice.bitrate)) continue;

        m_remoteSeid = choice.seid;
        m_codec = choice.type;
        m_codecBitrate = choice.bitrate;

        std::vector<uint8_t> avdtpSetConfig = {
            0x10, 0x03,
            uint8_t(m_remoteSeid << 2),
            0x04,
            0x01, 0x00,
            0x07, uint8_t(choice.config.size() + 1),
            0x00
        };
        avdtpSetConfig.insert(avdtpSetConfig.end(), choice.config.begin(), choice.config.end());
        SendL2capPacket(m_avdtpSignalingCid, avdtpSetConfig);
        bool ok = waitL2capResponse(0x0040, 0x12, resp, 800);

        if (ok || last) {
            std::vector<uint8_t> avdtpOpen = { 0x20, 0x06, uint8_t(m_remoteSeid << 2) };
            mediaExpected = true;
            SendL2capPacket(m_avdtpSignalingCid, avdtpOpen);
            ok = waitL2capResponse(0x0040, 0x22, resp, 800);
        }
        if (ok || last) break;

        std::cout << "  [CODEC] " << CodecName(choice.type) << " не принят, пробуем следующий...\n";
        SendL2capPacket(m_avdtpSignalingCid, { 0x50, 0x0A, uint8_t(m_remoteSeid << 2) });   // AVDTP Abort
        waitL2capResponse(0x0040, 0x52, resp, 500);
        mediaExpected = mediaOpen = mediaPeerCfg = false;
        m_avdtpMediaCid = 0x0041;
    }

    // Сначала даем наушникам открыть медиа-канал самим (сценарий А)
    if (!mediaOpen) waitL2capResponse(0x0001, 0x02, resp, 500);

    // Сценарий Б: открываем медиа-канал сами
    if (!mediaOpen) {
        std::vector<uint8_t> l2capMediaReq = { 0x02, 0x03, 0x04, 0x00, 0x19, 0x00, 0x41, 0x00 };
        SendL2capPacket(0x0001, l2capMediaReq);
        if (waitL2capResponse(0x0001, 0x03, resp, 3000) && resp.size() >= 12 &&
            resp[6] == 0x41 && resp[7] == 0x00 && resp[8] == 0x00 && resp[9] == 0x00) {
            m_avdtpMediaCid = resp[4] | (uint16_t(resp[5]) << 8);
            mediaOpen = true;
            Diag("Медиа-канал открыли мы");
        }
    }

    if (!mediaOpen) {
        std::cerr << "  [BT] Медиа-канал L2CAP не открыт, AVDTP Start не отправляется.\n";
        return false;
    }
    std::cout << "  [BT] Медиа-канал L2CAP открыт (Remote Media CID: 0x" << std::hex << m_avdtpMediaCid << std::dec << ")\n";

    std::vector<uint8_t> cfgMedia = {
        0x04, 0x04, 0x08, 0x00,
        uint8_t(m_avdtpMediaCid & 0xFF), uint8_t(m_avdtpMediaCid >> 8),
        0x00, 0x00, 0x01, 0x02, 0xA0, 0x02
    };
    SendL2capPacket(0x0001, cfgMedia);
    const bool cfgAnswered = waitL2capResponse(0x0001, 0x05, resp, 800);
    if (cfgAnswered) Diag("Configure Response (ожидался медиа-канал, SCID 0x41):", resp.data(), resp.size());
    else Diag("Configure Response медиа-канала: таймаут");
    if (!mediaPeerCfg) waitL2capResponse(0x0001, 0x04, resp, 800);
    Diag(mediaPeerCfg ? "Configure Request наушников: получен, ответ отправлен" : "Configure Request наушников: не получен");

    std::vector<uint8_t> avdtpStart = { 0x30, 0x07, uint8_t(m_remoteSeid << 2) };
    SendL2capPacket(m_avdtpSignalingCid, avdtpStart);
    avdtpRejected = false;
    const bool started = waitL2capResponse(0x0040, 0x32, resp, 800);
    if (started) Diag("AVDTP Start: принят", resp.data(), resp.size());
    else Diag(avdtpRejected ? "AVDTP Start: отклонён" : "AVDTP Start: таймаут, ответа нет");

    std::cout << "  [BT] Профиль A2DP Stereo (44.1 кГц, " << CodecName(m_codec) << ") активирован!\n";
    return true;
}

bool BtCore::StartAudioStream() {
    if (!m_connected.load() || m_streaming.load()) return false;
    m_sbcEncoder.Reset();
    m_streaming.store(true);
    g_readersRun = true;

    // События адаптера: свободные буферы и разрыв связи
    g_eventThread = std::thread([this]() {
        std::vector<uint8_t> ev;
        while (g_readersRun.load()) {
            if (!m_usb.ReadHciEvent(ev, 100)) continue;
            TrackCredits(ev);
            // 0x13 (Number Of Completed Packets) слишком частое: только считаем
            if (!ev.empty() && ev[0] != 0x13) Diag("HCI-событие", ev.data(), ev.size());
            if (ev.size() >= 6 && ev[0] == 0x05 && ev[2] == 0x00 &&
                (ev[3] | (uint16_t(ev[4]) << 8)) == m_aclHandle) {
                std::cout << "  [BT] Наушники разорвали связь (причина 0x" << std::hex << int(ev[5]) << std::dec << ").\n";
                g_ctrlHandle = 0;
                m_connected.store(false);
            }
        }
    });

    // Входящие данные: отвечаем на служебные L2CAP-запросы наушников
    g_aclThread = std::thread([this]() {
#if DS_BATTERY
        const BtDeviceInfo target{ m_remoteMac, "", 0, m_remoteCod };
        g_battery.Start([this](uint16_t cid, const std::vector<uint8_t>& data) { SendL2capPacket(cid, data); },
            target.TypeLabel());
#else
        Diag("Канал батареи отключен");
#endif

        std::vector<uint8_t> part, acl;
        while (g_readersRun.load()) {
            if (!m_usb.ReadAclData(part, 100) || part.size() < 4) continue;
            // Сборка фрагментированных L2CAP-пакетов (PB = 01 - продолжение)
            if (((part[1] >> 4) & 0x03) == 0x01) {
                if (acl.empty()) continue;
                acl.insert(acl.end(), part.begin() + 4, part.end());
            }
            else acl = part;
            if (acl.size() < 8 || acl.size() < 8u + (acl[4] | (acl[5] << 8))) continue;

            const uint16_t cid = uint16_t(acl[6] | (acl[7] << 8));
            const std::vector<uint8_t> payload(acl.begin() + 8, acl.begin() + 8 + (acl[4] | (acl[5] << 8)));
            std::ostringstream in;
            in << "Входящий L2CAP, CID 0x" << std::hex << cid;
            Diag(in.str(), payload.data(), payload.size());
            if (g_battery.OnPacket(cid, payload)) continue;
            if (cid != 0x0001 || acl.size() < 12) continue;
            const uint8_t code = acl[8], id = acl[9];
            if (code == 0x04 && acl.size() >= 14) {          // Configure Request
                TrackPeerMtu(acl);
                const uint16_t ourCid = acl[12] | (uint16_t(acl[13]) << 8);
                const uint16_t peer = (ourCid == 0x0041) ? m_avdtpMediaCid : m_avdtpSignalingCid;
                SendL2capPacket(0x0001, { 0x05, id, 0x06, 0x00, uint8_t(peer & 0xFF), uint8_t(peer >> 8), 0, 0, 0, 0 });
            }
            else if (code == 0x0A && acl.size() >= 14) {     // Information Request
                SendL2capPacket(0x0001, { 0x0B, id, 0x04, 0x00, acl[12], acl[13], 0x01, 0x00 });
            }
            else if (code == 0x08) {                         // Echo Request
                SendL2capPacket(0x0001, { 0x09, id, 0x00, 0x00 });
            }
            else if (code == 0x02 && acl.size() >= 16) {     // Connection Request: отказ (нет такого PSM)
                SendL2capPacket(0x0001, { 0x03, id, 0x08, 0x00, 0, 0, acl[14], acl[15], 0x02, 0x00, 0, 0 });
            }
        }
    });

    m_streamThread = std::thread(&BtCore::AudioStreamLoop, this);
    return true;
}

void BtCore::AudioStreamLoop() {
    std::cout << "  [STREAM] Запущена передача аудиопотока в беспроводные наушники!\n";
    const size_t mtu = g_peerMediaMtu.load();
    AudioEncoder encoder(m_sbcEncoder);
    if (!encoder.Init(m_codec, mtu, m_codecBitrate)) {
        std::cerr << "  [STREAM] Не удалось запустить кодек " << CodecName(m_codec) << ".\n";
        m_connected.store(false);
        return;
    }
    const size_t samplesPerPacket = encoder.SamplesPerPacket();
    std::cout << "  [STREAM] MTU наушников: " << mtu << ", кодек: " << CodecName(m_codec)
        << ", сэмплов в пакете: " << samplesPerPacket << "\n";

    const std::chrono::nanoseconds packetTime(samplesPerPacket * 1000000000ULL / 44100ULL);
    auto nextPacketTime = std::chrono::steady_clock::now();
    auto lastReport = nextPacketTime;
    unsigned sent = 0, failed = 0, failedInRow = 0;
    int peak = 0;
    timeBeginPeriod(1);

    while (m_streaming.load() && m_connected.load()) {
        const auto now = std::chrono::steady_clock::now();
        if (now - lastReport >= std::chrono::seconds(2)) {
#if DS_SHOW_STATS
            std::cout << "  [BT-TX] пакетов: " << sent << " (сэмплов: " << sent * samplesPerPacket
                << ") | пик: " << peak << " / 32767 | ошибок: " << failed
                << " | свободно буферов: " << g_aclCredits.load() << "/" << g_aclTotal.load() << "\n";
#endif
            Diag("Подтверждено ACL-пакетов за интервал: " + std::to_string(g_diagCompleted.exchange(0)));
            sent = failed = 0;
            peak = 0;
            lastReport = now;
        }

        std::vector<int16_t> pcm;
        if (m_audio.PopSamples(pcm, samplesPerPacket * 2) == 0) {
            Sleep(2);
            continue;
        }

        std::vector<uint8_t> mediaPacket;
        if (!encoder.BuildPacket(pcm.data(), mediaPacket)) {
            std::cerr << "  [STREAM] Ошибка кодирования.\n";
            m_connected.store(false);
            break;
        }

        if (mediaPacket.empty()) {
            // кодер AAC ещё набирает данные
        }
        else if (SendL2capPacket(m_avdtpMediaCid, mediaPacket)) {
            ++sent;
            failedInRow = 0;
#if DS_SHOW_STATS
            for (int16_t v : pcm) peak = (std::max)(peak, std::abs(int(v)));
#endif
        }
        else {
            ++failed;
            if (++failedInRow >= 5) {
                std::cerr << "  [STREAM] Ошибка отправки аудиопакета.\n";
                m_connected.store(false);
                break;
            }
        }

        nextPacketTime += packetTime;
        const auto after = std::chrono::steady_clock::now();
        if (nextPacketTime > after) {
            std::this_thread::sleep_until(nextPacketTime);
        }
        else if (after - nextPacketTime > std::chrono::milliseconds(100)) {
            nextPacketTime = after;
        }
    }
    timeEndPeriod(1);
}

void BtCore::Disconnect() {
    m_streaming.store(false);
    if (m_streamThread.joinable()) m_streamThread.join();
    g_readersRun = false;
    if (g_eventThread.joinable()) g_eventThread.join();
    if (g_aclThread.joinable()) g_aclThread.join();

    SetConsoleCtrlHandler(DisconnectOnClose, FALSE);
    const bool linkAlive = g_ctrlHandle.exchange(0) != 0;
    m_connected.store(false);
    if (linkAlive && m_aclHandle != 0 && m_usb.IsOpen()) {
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

bool BtCore::SaveSavedMac(const std::array<uint8_t, 6>& mac, uint32_t cod, const std::string& filename) {
    std::ofstream file(filename, std::ios::trunc);
    if (!file.is_open()) return false;
    for (int i = 0; i < 6; ++i) {
        int val = mac[i];
        file << std::hex << std::setw(2) << std::setfill('0') << val;
        if (i < 5) file << " ";
    }
    file << " " << std::hex << cod;
    return true;
}

bool BtCore::LoadSavedMac(std::array<uint8_t, 6>& outMac, uint32_t* outCod, const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) return false;
    for (int i = 0; i < 6; ++i) {
        unsigned int byteVal = 0;
        if (!(file >> std::hex >> byteVal)) return false;
        outMac[i] = uint8_t(byteVal & 0xFF);
    }
    uint32_t cod = 0;
    if (outCod) *outCod = (file >> std::hex >> cod) ? cod : 0;   // в старом cfg этого поля нет
    return true;
}
