#include "serial_transport.h"
#include <iostream>
#include <algorithm>

#if defined(_WIN32)
#include <setupapi.h>
#include <devguid.h>
#include <regstr.h>
#pragma comment(lib, "setupapi.lib")
#else
#include <dirent.h>
#include <sys/ioctl.h>
#include <linux/serial.h>
#endif

SerialTransport::SerialTransport() {
    _readBuffer.reserve(4096);
    _packetBuffer.reserve(256);
}

SerialTransport::~SerialTransport() {
    close();
}

bool SerialTransport::open(const std::string& port, uint32_t baud) {
    close();
    _port = port;
    _baud = baud;

#if defined(_WIN32)
    std::wstring wport(port.begin(), port.end());
    if (wport.find(L"COM") == 0) {
        wport = L"\\\\.\\" + wport;
    }

    _handle = CreateFileW(wport.c_str(),
                          GENERIC_READ | GENERIC_WRITE,
                          0, nullptr, OPEN_EXISTING,
                          FILE_FLAG_OVERLAPPED, nullptr);

    if (_handle == INVALID_HANDLE_VALUE) {
        _lastError = "Failed to open port: " + port;
        return false;
    }

    DCB dcb = {};
    dcb.DCBlength = sizeof(DCB);
    if (!GetCommState(_handle, &dcb)) {
        _lastError = "GetCommState failed";
        CloseHandle(_handle);
        _handle = INVALID_HANDLE_VALUE;
        return false;
    }

    dcb.BaudRate = baud;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;

    if (!SetCommState(_handle, &dcb)) {
        _lastError = "SetCommState failed";
        CloseHandle(_handle);
        _handle = INVALID_HANDLE_VALUE;
        return false;
    }

    COMMTIMEOUTS timeouts = {};
    timeouts.ReadIntervalTimeout = 1;
    timeouts.ReadTotalTimeoutConstant = 1;
    timeouts.ReadTotalTimeoutMultiplier = 0;
    timeouts.WriteTotalTimeoutConstant = 100;
    timeouts.WriteTotalTimeoutMultiplier = 0;
    SetCommTimeouts(_handle, &timeouts);

    // Setup overlapped I/O
    _readOverlapped.hEvent = CreateEvent(nullptr, TRUE, FALSE, nullptr);
    _writeOverlapped.hEvent = CreateEvent(nullptr, TRUE, FALSE, nullptr);

#else
    _fd = ::open(port.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (_fd < 0) {
        _lastError = "Failed to open port: " + port;
        return false;
    }

    struct termios tty = {};
    if (tcgetattr(_fd, &tty) != 0) {
        _lastError = "tcgetattr failed";
        ::close(_fd);
        _fd = -1;
        return false;
    }

    cfsetospeed(&tty, B115200);
    cfsetispeed(&tty, B115200);

    tty.c_cflag &= ~PARENB;
    tty.c_cflag &= ~CSTOPB;
    tty.c_cflag &= ~CSIZE;
    tty.c_cflag |= CS8;
    tty.c_cflag &= ~CRTSCTS;
    tty.c_cflag |= CREAD | CLOCAL;

    tty.c_lflag &= ~ICANON;
    tty.c_lflag &= ~ECHO;
    tty.c_lflag &= ~ECHOE;
    tty.c_lflag &= ~ECHONL;
    tty.c_lflag &= ~ISIG;

    tty.c_iflag &= ~(IXON | IXOFF | IXANY);
    tty.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL);

    tty.c_oflag &= ~OPOST;
    tty.c_oflag &= ~ONLCR;

    tty.c_cc[VTIME] = 0;
    tty.c_cc[VMIN] = 1;

    if (tcsetattr(_fd, TCSANOW, &tty) != 0) {
        _lastError = "tcsetattr failed";
        ::close(_fd);
        _fd = -1;
        return false;
    }

    // Flush
    tcflush(_fd, TCIOFLUSH);
#endif

    _isOpen = true;
    _lastError.clear();
    return true;
}

void SerialTransport::close() {
    stopReading();

#if defined(_WIN32)
    if (_handle != INVALID_HANDLE_VALUE) {
        CloseHandle(_handle);
        _handle = INVALID_HANDLE_VALUE;
    }
    if (_readOverlapped.hEvent) {
        CloseHandle(_readOverlapped.hEvent);
        _readOverlapped.hEvent = nullptr;
    }
    if (_writeOverlapped.hEvent) {
        CloseHandle(_writeOverlapped.hEvent);
        _writeOverlapped.hEvent = nullptr;
    }
#else
    if (_fd >= 0) {
        ::close(_fd);
        _fd = -1;
    }
#endif

    _isOpen = false;
}

bool SerialTransport::send(const uint8_t* data, size_t len) {
    if (!_isOpen || !data || len == 0) return false;

#if defined(_WIN32)
    DWORD written = 0;
    if (!WriteFile(_handle, data, (DWORD)len, &written, &_writeOverlapped)) {
        DWORD error = GetLastError();
        if (error == ERROR_IO_PENDING) {
            if (GetOverlappedResult(_handle, &_writeOverlapped, &written, TRUE)) {
                return written == len;
            }
        }
        _lastError = "WriteFile failed: " + std::to_string(GetLastError());
        return false;
    }
    return written == len;
#else
    ssize_t written = ::write(_fd, data, len);
    if (written < 0) {
        _lastError = "write failed: " + std::string(strerror(errno));
        return false;
    }
    return (size_t)written == len;
#endif
}

void SerialTransport::startReading() {
    if (_reading) return;
    _reading = true;
    _readThread = std::thread(&SerialTransport::readThreadFunc, this);
}

void SerialTransport::stopReading() {
    _reading = false;
    if (_readThread.joinable()) {
        _readThread.join();
    }
}

void SerialTransport::readThreadFunc() {
    const size_t CHUNK_SIZE = 512;
    std::vector<uint8_t> chunk(CHUNK_SIZE);

    while (_reading && _isOpen) {
        size_t bytesRead = 0;

#if defined(_WIN32)
        DWORD read = 0;
        if (!ReadFile(_handle, chunk.data(), (DWORD)CHUNK_SIZE, &read, &_readOverlapped)) {
            DWORD error = GetLastError();
            if (error == ERROR_IO_PENDING) {
                if (GetOverlappedResult(_handle, &_readOverlapped, &read, TRUE)) {
                    bytesRead = read;
                } else {
                    // Error or timeout
                    Sleep(1);
                    continue;
                }
            } else {
                _lastError = "ReadFile failed: " + std::to_string(error);
                break;
            }
        } else {
            bytesRead = read;
        }
#else
        bytesRead = ::read(_fd, chunk.data(), CHUNK_SIZE);
        if (bytesRead == (size_t)-1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                usleep(1000);
                continue;
            }
            _lastError = "read failed: " + std::string(strerror(errno));
            break;
        }
#endif

        if (bytesRead > 0) {
            {
                std::lock_guard<std::mutex> lock(_bufferMutex);
                _readBuffer.insert(_readBuffer.end(), chunk.data(), chunk.data() + bytesRead);
            }
            processBuffer();
        }
    }
}

void SerialTransport::processBuffer() {
    std::lock_guard<std::mutex> lock(_bufferMutex);

    while (!_readBuffer.empty()) {
        switch (_parseState) {
            case WAIT_SYNC: {
                // Find sync byte (0xAA)
                auto it = std::find(_readBuffer.begin(), _readBuffer.end(), 0xAA);
                if (it == _readBuffer.end()) {
                    _readBuffer.clear();
                    return;
                }
                // Remove bytes before sync
                _readBuffer.erase(_readBuffer.begin(), it);
                _parseState = READ_HEADER;
                break;
            }

            case READ_HEADER: {
                if (_readBuffer.size() < 2) return;  // Need at least sync + type

                uint8_t type = _readBuffer[1];

                // Determine expected packet size based on type
                switch (type) {
                    case 0x01:  // HMD IMU
                    case 0x10:  // Controller IMU forwarded
                        _expectedPayloadLen = 26;  // Full packet size
                        break;
                    case 0x02:  // Button
                    case 0x11:  // Controller inputs
                        _expectedPayloadLen = 16;
                        break;
                    case 0x03:  // Status
                    case 0x12:  // Battery
                    case 0x13:  // Controller status
                        _expectedPayloadLen = 16;
                        break;
                    default:
                        // Unknown type, skip sync byte and continue
                        _readBuffer.erase(_readBuffer.begin());
                        _parseState = WAIT_SYNC;
                        continue;
                }

                _parseState = READ_PAYLOAD;
                break;
            }

            case READ_PAYLOAD: {
                if (_readBuffer.size() < _expectedPayloadLen) return;

                // Verify checksum
                uint8_t checksum = 0;
                for (size_t i = 1; i < _expectedPayloadLen - 1; i++) {
                    checksum ^= _readBuffer[i];
                }

                if (checksum == _readBuffer[_expectedPayloadLen - 1]) {
                    // Valid packet - copy and callback
                    _packetBuffer.assign(_readBuffer.begin(), _readBuffer.begin() + _expectedPayloadLen);

                    if (_packetCallback) {
                        _packetCallback(_packetBuffer.data(), _packetBuffer.size());
                    }
                } else {
                    // Checksum failed - drop first byte and resync
                    _readBuffer.erase(_readBuffer.begin());
                    _parseState = WAIT_SYNC;
                    continue;
                }

                // Remove processed packet
                _readBuffer.erase(_readBuffer.begin(), _readBuffer.begin() + _expectedPayloadLen);
                _parseState = WAIT_SYNC;
                break;
            }
        }
    }
}

std::vector<std::string> SerialTransport::listPorts() {
    std::vector<std::string> ports;

#if defined(_WIN32)
    HDEVINFO devInfo = SetupDiGetClassDevs(&GUID_DEVCLASS_PORTS, nullptr, nullptr,
                                           DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (devInfo != INVALID_HANDLE_VALUE) {
        SP_DEVICE_INTERFACE_DATA ifaceData = {};
        ifaceData.cbSize = sizeof(ifaceData);

        for (DWORD i = 0; SetupDiEnumDeviceInterfaces(devInfo, nullptr, &GUID_DEVCLASS_PORTS, i, &ifaceData); i++) {
            DWORD requiredSize = 0;
            SetupDiGetDeviceInterfaceDetail(devInfo, &ifaceData, nullptr, 0, &requiredSize, nullptr);

            std::vector<BYTE> buffer(requiredSize);
            PSP_DEVICE_INTERFACE_DETAIL_DATA detail = (PSP_DEVICE_INTERFACE_DETAIL_DATA)buffer.data();
            detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA);

            if (SetupDiGetDeviceInterfaceDetail(devInfo, &ifaceData, detail, requiredSize, nullptr, nullptr)) {
                std::string port(detail->DevicePath);
                // Filter for COM ports
                if (port.find("COM") != std::string::npos) {
                    ports.push_back(port);
                }
            }
        }
        SetupDiDestroyDeviceInfoList(devInfo);
    }
#else
    DIR* dir = opendir("/dev");
    if (dir) {
        struct dirent* entry;
        while ((entry = readdir(dir)) != nullptr) {
            std::string name = entry->d_name;
            if (name.find("ttyUSB") == 0 || name.find("ttyACM") == 0 || name.find("ttyS") == 0) {
                ports.push_back("/dev/" + name);
            }
        }
        closedir(dir);
    }
#endif

    return ports;
}