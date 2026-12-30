#pragma once

#include <windows.h>
#include <winusb.h>
#include <setupapi.h>
#include <string>
#include <vector>
#include <cstdint>

class UsbTransport {
public:
    UsbTransport();
    ~UsbTransport();

    // Запрещаем копирование, чтобы не дублировать системные дескрипторы
    UsbTransport(const UsbTransport&) = delete;
    UsbTransport& operator=(const UsbTransport&) = delete;

    // Поиск адаптера по VID и PID и открытие интерфейса WinUSB
    bool Open(uint16_t vid, uint16_t pid);

    // Безопасное закрытие всех дескрипторов
    void Close();

    bool IsOpen() const { return m_winUsbHandle != nullptr; }

    // Отправка HCI-команды (Control Transfer, Endpoint 0)
    bool SendHciCommand(const uint8_t* data, uint16_t length);

    // Чтение HCI-события (Interrupt IN, Endpoint 0x81)
    bool ReadHciEvent(std::vector<uint8_t>& outBuffer, uint32_t timeoutMs = 500);

    // Отправка ACL-данных (аудиопоток A2DP, Bulk OUT, Endpoint 0x02)
    bool SendAclData(const uint8_t* data, uint32_t length);

    // Чтение ACL-данных (Bulk IN, Endpoint 0x82)
    bool ReadAclData(std::vector<uint8_t>& outBuffer, uint32_t timeoutMs = 100);

private:
    bool FindDevicePath(uint16_t vid, uint16_t pid, std::wstring& outPath);
    bool ConfigureEndpoints();

    HANDLE m_deviceHandle = INVALID_HANDLE_VALUE;
    WINUSB_INTERFACE_HANDLE m_winUsbHandle = nullptr;

    UCHAR m_pipeInterruptIn = 0x81;
    UCHAR m_pipeBulkOut = 0x02;
    UCHAR m_pipeBulkIn = 0x82;
};
