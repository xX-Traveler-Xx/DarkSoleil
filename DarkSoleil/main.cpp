#include "UsbTransport.h"
#include "AudioCapture.h"
#include "BtCore.h"
#include <iostream>
#include <iomanip>
#include <atomic>
#include <string>

static std::atomic<bool> g_exitRequested{ false };
static AudioCapture* g_audioPtr = nullptr;

void SetColor(WORD color) {
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), color);
}

BOOL WINAPI ConsoleHandler(DWORD ctrlType) {
    if (ctrlType == CTRL_C_EVENT || ctrlType == CTRL_CLOSE_EVENT || ctrlType == CTRL_BREAK_EVENT) {
        SetColor(14);
        std::cout << "\n  [!] Завершение работы DarkSoleil, освобождение ресурсов...\n";
        SetColor(7);
        if (g_audioPtr) {
            g_audioPtr->RestoreSpeakers();
        }
        g_exitRequested.store(true);
        Sleep(300); // Даём основному потоку время корректно закрыть USB и Bluetooth
        return TRUE;
    }
    return FALSE;
}

void PrintBanner() {
    system("cls");
    SetColor(12);
    std::cout << "  ==========================================================\n";
    std::cout << "     DARKSOLEIL // DIRECT A2DP STEREO BRIDGE (USER-MODE)    \n";
    std::cout << "  ==========================================================\n";
    SetColor(8);
    std::cout << "     Chip: CSR8510 A10 (WinUSB) | Codec: SBC High-Bitrate   \n\n";
    SetColor(7);
}

int main() {
    SetConsoleOutputCP(1251);
    SetConsoleCP(1251);
    SetConsoleTitleW(L"DarkSoleil // Direct A2DP Stereo Bridge");
    SetConsoleCtrlHandler(ConsoleHandler, TRUE);

    PrintBanner();

    UsbTransport usb;
    if (!usb.Open(0x0A12, 0x0001)) {
        SetColor(12);
        std::cerr << "  [ERR] USB-адаптер (0A12:0001) не найден или не привязан к WinUSB.\n";
        SetColor(7);
        system("pause");
        return 1;
    }

    AudioCapture audio;
    g_audioPtr = &audio;
    BtCore bt(usb, audio);

    if (!bt.InitializeChip()) {
        SetColor(12);
        std::cerr << "  [ERR] Сбой инициализации Bluetooth-контроллера.\n";
        SetColor(7);
        g_audioPtr = nullptr;
        system("pause");
        return 1;
    }

    std::array<uint8_t, 6> targetMac{};
    uint32_t targetCod = 0;
    bool readyToConnect = false;

    if (BtCore::LoadSavedMac(targetMac, &targetCod)) {
        BtDeviceInfo savedInfo{ targetMac, "Saved Device", 0, targetCod };
        SetColor(11);
        std::cout << "\n  [CFG] Найден сохранённый профиль: " << savedInfo.TypeLabel() << " " << savedInfo.MacToString() << "\n";
        SetColor(7);
        std::cout << "        [1] Подключиться автоматически\n";
        std::cout << "        [2] Новое сканирование эфира\n";
        std::cout << "  Выбор > ";
        char ch = '1';
        std::cin >> ch;
        if (ch == '1') readyToConnect = true;
    }

    while (!readyToConnect && !g_exitRequested.load()) {
        auto devices = bt.ScanDevices(8);

        std::cout << "\n  ----------------------------------------------------------\n";
        if (devices.empty()) {
            SetColor(14);
            std::cout << "  [!] Устройства в режиме поиска не обнаружены.\n";
            SetColor(7);
            std::cout << "      Убедитесь, что индикатор на наушниках быстро мигает.\n";
            std::cout << "      Нажмите [R] для повторного поиска или [Q] для выхода > ";
            char retry = 'R';
            std::cin >> retry;
            if (retry == 'q' || retry == 'Q') {
                g_audioPtr = nullptr;
                return 0;
            }
            continue;
        }

        SetColor(10);
        std::cout << "  Найдено устройств: " << devices.size() << "\n";
        SetColor(7);
        std::cout << "  ----------------------------------------------------------\n";
        for (size_t i = 0; i < devices.size(); ++i) {
            std::cout << "   [" << i << "]  " << std::left << std::setw(13) << devices[i].TypeLabel() << " " << std::setw(24) << devices[i].name
                << " | MAC: " << devices[i].MacToString()
                << " | RSSI: " << int(devices[i].rssi) << " dBm\n";
        }
        std::cout << "  ----------------------------------------------------------\n";
        std::cout << "  Введите номер устройства (или 'r' для повторного поиска) > ";

        std::string input;
        std::cin >> input;
        if (input == "r" || input == "R") continue;

        try {
            size_t idx = std::stoul(input);
            if (idx < devices.size()) {
                targetMac = devices[idx].mac;
                targetCod = devices[idx].cod;
                BtCore::SaveSavedMac(targetMac, targetCod);
                SetColor(10);
                std::cout << "  [+] Выбрано: " << devices[idx].name << " (сохранено в DarkSoleil.cfg)\n";
                SetColor(7);
                readyToConnect = true;
            }
        }
        catch (...) {
            std::cout << "  [!] Некорректный ввод.\n";
        }
    }

    if (!bt.ConnectA2DP(targetMac, targetCod)) {
        SetColor(12);
        std::cerr << "  [ERR] Не удалось установить A2DP-соединение.\n";
        SetColor(7);
        g_audioPtr = nullptr;
        system("pause");
        return 1;
    }

    if (!audio.Start()) {
        SetColor(14);
        std::cerr << "  [WARN] Захват звука не запустился, но соединение с наушниками удержано!\n";
        SetColor(7);
    }

    bt.StartAudioStream();
    SetColor(10);
    std::cout << "\n  ==========================================================\n";
    std::cout << "   [LIVE] ТРАНСЛЯЦИЯ СТЕРЕОЗВУКА АКТИВНА (БЕЗ ОГРАНИЧЕНИЙ)   \n";
    std::cout << "   Для безопасного выхода нажмите Ctrl+C или закройте окно  \n";
    std::cout << "  ==========================================================\n";
    SetColor(7);

    while (!g_exitRequested.load() && bt.IsConnected()) {
        Sleep(200);
    }

    audio.Stop();
    bt.Disconnect();
    usb.Close();
    g_audioPtr = nullptr;

    std::cout << "  [OK] Все ресурсы безопасно освобождены.\n";
    return 0;
}
