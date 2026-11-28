#pragma once

#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <thread>
#include <mutex>
#include <queue>
#include <condition_variable>
#include <cstdint>

#if defined(_WIN32)
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#include <fcntl.h>
#endif

// ============================================================================
// Serial Transport - Cross-platform USB CDC communication
// ============================================================================

class SerialTransport {
public:
    using PacketCallback = std::function<void(const uint8_t* data, size_t len)>;

    SerialTransport();
    ~SerialTransport();

    bool open(const std::string& port, uint32_t baud = 115200);
    void close();
    bool isOpen() const { return _isOpen; }

    void setPacketCallback(PacketCallback cb) { _packetCallback = cb; }

    // Send raw data
    bool send(const uint8_t* data, size_t len);
    bool send(const std::vector<uint8_t>& data) { return send(data.data(), data.size()); }

    // Start/stop background read thread
    void startReading();
    void stopReading();

    // Get last error
    std::string getLastError() const { return _lastError; }

    // List available ports
    static std::vector<std::string> listPorts();

private:
    void readThreadFunc();
    bool parsePacket(const uint8_t* data, size_t len);
    void processBuffer();

#if defined(_WIN32)
    HANDLE _handle = INVALID_HANDLE_VALUE;
    OVERLAPPED _readOverlapped = {};
    OVERLAPPED _writeOverlapped = {};
#else
    int _fd = -1;
#endif

    std::string _port;
    uint32_t _baud;
    std::atomic<bool> _isOpen{false};
    std::atomic<bool> _reading{false};
    std::thread _readThread;
    std::mutex _bufferMutex;
    std::vector<uint8_t> _readBuffer;
    PacketCallback _packetCallback;
    std::string _lastError;

    // Packet parsing state
    enum ParseState { WAIT_SYNC, READ_HEADER, READ_PAYLOAD };
    ParseState _parseState = WAIT_SYNC;
    size_t _expectedPayloadLen = 0;
    std::vector<uint8_t> _packetBuffer;
};