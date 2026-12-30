#include "UsbTransport.h"
#include <iostream>
#include <cstdio>

// GUID стандартного интерфейса WinUSB
static const GUID GUID_DEVINTERFACE_USB_DEVICE =
{ 0xA5DCBF10L, 0x6530, 0x11D2, { 0x90, 0x1F, 0x00, 0xC0, 0x4F, 0xB9, 0x51, 0xED } };

UsbTransport::UsbTransport() = default;

UsbTransport::~UsbTransport() {
    Close();
}

void UsbTransport::Close() {
    if (m_winUsbHandle != nullptr) {
        WinUsb_Free(m_winUsbHandle);
        m_winUsbHandle = nullptr;
    }
    if (m_deviceHandle != INVALID_HANDLE_VALUE) {
        CloseHandle(m_deviceHandle);
        m_deviceHandle = INVALID_HANDLE_VALUE;
    }
}

bool UsbTransport::FindDevicePath(uint16_t vid, uint16_t pid, std::wstring& outPath) {
    HDEVINFO deviceInfo = SetupDiGetClassDevsW(
        &GUID_DEVINTERFACE_USB_DEVICE, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE
    );
    if (deviceInfo == INVALID_HANDLE_VALUE) return false;

    wchar_t targetTag[64];
    swprintf_s(targetTag, L"vid_%04x&pid_%04x", vid, pid);

    SP_DEVICE_INTERFACE_DATA interfaceData = {};
    interfaceData.cbSize = sizeof(SP_DEVICE_INTERFACE_DATA);

    bool found = false;
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(deviceInfo, nullptr, &GUID_DEVINTERFACE_USB_DEVICE, i, &interfaceData); ++i) {
        DWORD requiredSize = 0;
        SetupDiGetDeviceInterfaceDetailW(deviceInfo, &interfaceData, nullptr, 0, &requiredSize, nullptr);
        if (requiredSize == 0) continue;

        std::vector<uint8_t> detailBuffer(requiredSize);
        auto* detailData = reinterpret_cast<PSP_DEVICE_INTERFACE_DETAIL_DATA_W>(detailBuffer.data());
        detailData->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);

        if (SetupDiGetDeviceInterfaceDetailW(deviceInfo, &interfaceData, detailData, requiredSize, nullptr, nullptr)) {
            std::wstring path = detailData->DevicePath;
            for (auto& ch : path) ch = towlower(ch);

            if (path.find(targetTag) != std::wstring::npos) {
                outPath = detailData->DevicePath;
                found = true;
                break;
            }
        }
    }

    SetupDiDestroyDeviceInfoList(deviceInfo);
    return found;
}

bool UsbTransport::Open(uint16_t vid, uint16_t pid) {
    Close();

    std::wstring devicePath;
    if (!FindDevicePath(vid, pid, devicePath)) {
        std::cerr << "[USB] Адаптер VID_" << std::hex << vid << "&PID_" << pid << std::dec << " не найден в системе.\n";
        return false;
    }

    m_deviceHandle = CreateFileW(
        devicePath.c_str(),
        GENERIC_WRITE | GENERIC_READ,
        FILE_SHARE_WRITE | FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED,
        nullptr
    );

    if (m_deviceHandle == INVALID_HANDLE_VALUE) {
        std::cerr << "[USB] Ошибка открытия устройства (код: " << GetLastError() << "). Убедитесь, что через Zadig установлен WinUSB.\n";
        return false;
    }

    if (!WinUsb_Initialize(m_deviceHandle, &m_winUsbHandle)) {
        std::cerr << "[USB] Ошибка WinUsb_Initialize (код: " << GetLastError() << "). Драйвер WinUSB не привязан.\n";
        Close();
        return false;
    }

    if (!ConfigureEndpoints()) {
        std::cerr << "[USB] Не удалось настроить конечные точки (Endpoints) адаптера.\n";
        Close();
        return false;
    }

    std::cout << "[USB] Адаптер CSR8510 успешно открыт через WinUSB!\n";
    return true;
}

bool UsbTransport::ConfigureEndpoints() {
    USB_INTERFACE_DESCRIPTOR ifaceDesc = {};
    if (!WinUsb_QueryInterfaceSettings(m_winUsbHandle, 0, &ifaceDesc)) {
        return false;
    }

    for (UCHAR i = 0; i < ifaceDesc.bNumEndpoints; ++i) {
        WINUSB_PIPE_INFORMATION pipeInfo = {};
        if (WinUsb_QueryPipe(m_winUsbHandle, 0, i, &pipeInfo)) {
            if (pipeInfo.PipeType == UsbdPipeTypeInterrupt && USB_ENDPOINT_DIRECTION_IN(pipeInfo.PipeId)) {
                m_pipeInterruptIn = pipeInfo.PipeId;
            }
            else if (pipeInfo.PipeType == UsbdPipeTypeBulk) {
                if (USB_ENDPOINT_DIRECTION_OUT(pipeInfo.PipeId)) {
                    m_pipeBulkOut = pipeInfo.PipeId;
                }
                else {
                    m_pipeBulkIn = pipeInfo.PipeId;
                }
            }
        }
    }

    // Устанавливаем таймауты (подушка безопасности от зависания потоков)
    ULONG eventTimeout = 500;
    ULONG aclTimeout = 100;
    WinUsb_SetPipePolicy(m_winUsbHandle, m_pipeInterruptIn, PIPE_TRANSFER_TIMEOUT, sizeof(ULONG), &eventTimeout);
    WinUsb_SetPipePolicy(m_winUsbHandle, m_pipeBulkIn, PIPE_TRANSFER_TIMEOUT, sizeof(ULONG), &aclTimeout);
    WinUsb_SetPipePolicy(m_winUsbHandle, m_pipeBulkOut, PIPE_TRANSFER_TIMEOUT, sizeof(ULONG), &aclTimeout);

    return true;
}

bool UsbTransport::SendHciCommand(const uint8_t* data, uint16_t length) {
    if (!IsOpen() || !data || length == 0) return false;

    WINUSB_SETUP_PACKET setup = {};
    setup.RequestType = 0x20; // Host-to-Device | Class | Device
    setup.Request = 0x00;
    setup.Value = 0x0000;
    setup.Index = 0x0000;
    setup.Length = length;

    ULONG bytesTransferred = 0;
    return WinUsb_ControlTransfer(
        m_winUsbHandle, setup, const_cast<PUCHAR>(data), length, &bytesTransferred, nullptr
    ) == TRUE;
}

bool UsbTransport::ReadHciEvent(std::vector<uint8_t>& outBuffer, uint32_t timeoutMs) {
    if (!IsOpen()) return false;

    ULONG timeout = timeoutMs;
    WinUsb_SetPipePolicy(m_winUsbHandle, m_pipeInterruptIn, PIPE_TRANSFER_TIMEOUT, sizeof(ULONG), &timeout);

    outBuffer.resize(260);
    ULONG bytesRead = 0;
    BOOL ok = WinUsb_ReadPipe(m_winUsbHandle, m_pipeInterruptIn, outBuffer.data(), static_cast<ULONG>(outBuffer.size()), &bytesRead, nullptr);

    if (ok && bytesRead > 0) {
        outBuffer.resize(bytesRead);
        return true;
    }
    outBuffer.clear();
    return false;
}

bool UsbTransport::SendAclData(const uint8_t* data, uint32_t length) {
    if (!IsOpen() || !data || length == 0) return false;

    ULONG bytesWritten = 0;
    return WinUsb_WritePipe(m_winUsbHandle, m_pipeBulkOut, const_cast<PUCHAR>(data), length, &bytesWritten, nullptr) == TRUE;
}

bool UsbTransport::ReadAclData(std::vector<uint8_t>& outBuffer, uint32_t timeoutMs) {
    if (!IsOpen()) return false;

    ULONG timeout = timeoutMs;
    WinUsb_SetPipePolicy(m_winUsbHandle, m_pipeBulkIn, PIPE_TRANSFER_TIMEOUT, sizeof(ULONG), &timeout);

    outBuffer.resize(1024);
    ULONG bytesRead = 0;
    BOOL ok = WinUsb_ReadPipe(m_winUsbHandle, m_pipeBulkIn, outBuffer.data(), static_cast<ULONG>(outBuffer.size()), &bytesRead, nullptr);

    if (ok && bytesRead > 0) {
        outBuffer.resize(bytesRead);
        return true;
    }
    outBuffer.clear();
    return false;
}
