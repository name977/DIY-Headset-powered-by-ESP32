/*
 * DIY PCVR Driver - Main Entry Point
 * Standalone application mode for testing without SteamVR
 * Also serves as the driver host when loaded by SteamVR
 */

#include <iostream>
#include <string>
#include <thread>
#include <atomic>
#include <chrono>
#include <signal.h>
#include "serial_transport.h"
#include "packet_parser.h"
#include "openvr_driver.h"

// ============================================================================
// Global State
// ============================================================================

static std::atomic<bool> g_running{true};
static SerialTransport g_serial;
static PacketParser g_parser;
static std::unique_ptr<DIYDriverHost> g_driverHost;
static std::string g_serialPort;
static bool g_standaloneMode = false;

// ============================================================================
// Signal Handler
// ============================================================================

void signalHandler(int signum) {
    std::cout << "\nShutdown signal received..." << std::endl;
    g_running = false;
}

// ============================================================================
// Callbacks
// ============================================================================

void onHMDData(const PacketParser::ParsedHMDData& data) {
    static uint32_t lastPrint = 0;
    uint32_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();

    if (g_driverHost) {
        g_driverHost->updateFromParser(g_parser);
    }

    if (g_standaloneMode && now - lastPrint > 100) {
        std::cout << "\rHMD: q=[" << data.qw << ", " << data.qx << ", "
                  << data.qy << ", " << data.qz << "] seq=" << data.sequence
                  << " btn=0x" << std::hex << (int)data.buttons << std::dec << "   " << std::flush;
        lastPrint = now;
    }
}

void onControllerData(const PacketParser::ParsedControllerData& data) {
    if (g_driverHost) {
        g_driverHost->updateFromParser(g_parser);
    }

    if (g_standaloneMode) {
        static uint32_t lastPrint[2] = {0, 0};
        int idx = (data.controller_id == 0x02) ? 0 : 1;
        uint32_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();

        if (now - lastPrint[idx] > 200) {
            std::string side = (data.controller_id == 0x02) ? "LEFT" : "RIGHT";
            std::cout << "\n[" << side << "] IMU: q=[" << data.qw << ", " << data.qx << ", "
                      << data.qy << ", " << data.qz << "] "
                      << "TS: [" << data.thumbstick_x << ", " << data.thumbstick_y << "] "
                      << "Trig: " << data.trigger
                      << " Btn: 0x" << std::hex << (int)data.buttons << std::dec
                      << " Bat: " << (int)data.battery_percent << "%"
                      << " RSSI: " << (int)data.rssi << "dBm" << std::endl;
            lastPrint[idx] = now;
        }
    }
}

void onStatus(const std::string& msg) {
    std::cout << "[STATUS] " << msg << std::endl;
}

// ============================================================================
// Serial Port Detection
// ============================================================================

std::string findDevicePort(const std::string& hint = "") {
    auto ports = SerialTransport::listPorts();

    for (const auto& port : ports) {
        std::cout << "Found port: " << port << std::endl;

        // Try to match hint
        if (!hint.empty() && port.find(hint) != std::string::npos) {
            return port;
        }

        // Common patterns for ESP32-S3
        if (port.find("USB") != std::string::npos ||
            port.find("ACM") != std::string::npos ||
            port.find("COM") != std::string::npos) {
            // Could add VID/PID check here
            return port;
        }
    }

    return "";
}

// ============================================================================
// Main Loop
// ============================================================================

int runStandalone() {
    std::cout << "=== DIY PCVR Driver - Standalone Mode ===" << std::endl;
    std::cout << "Press Ctrl+C to exit\n" << std::endl;

    // Find serial port
    if (g_serialPort.empty()) {
        g_serialPort = findDevicePort();
        if (g_serialPort.empty()) {
            std::cerr << "No serial port found! Specify with --port <port>" << std::endl;
            return 1;
        }
    }

    std::cout << "Using port: " << g_serialPort << std::endl;

    // Open serial
    if (!g_serial.open(g_serialPort, 115200)) {
        std::cerr << "Failed to open serial port: " << g_serial.getLastError() << std::endl;
        return 1;
    }

    std::cout << "Serial port opened successfully" << std::endl;

    // Setup parser callbacks
    g_parser.setHMDCallback(onHMDData);
    g_parser.setControllerCallback(onControllerData);
    g_parser.setStatusCallback(onStatus);

    // Start reading
    g_serial.setPacketCallback([](const uint8_t* data, size_t len) {
        g_parser.parse(data, len);
    });
    g_serial.startReading();

    std::cout << "Reading data... (Press Ctrl+C to stop)" << std::endl;

    // Main loop
    while (g_running) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // Cleanup
    g_serial.stopReading();
    g_serial.close();

    std::cout << "\nShutdown complete." << std::endl;
    return 0;
}

int runAsDriver() {
    std::cout << "=== DIY PCVR Driver - SteamVR Mode ===" << std::endl;

    // In SteamVR mode, the driver is loaded via HmdDriverFactory
    // This function would not normally be called directly
    // But we can run a test loop here

    g_driverHost = std::make_unique<DIYDriverHost>();

    // For testing, we still need serial connection
    if (g_serialPort.empty()) {
        g_serialPort = findDevicePort();
    }

    if (!g_serialPort.empty()) {
        if (g_serial.open(g_serialPort, 115200)) {
            g_serial.setPacketCallback([](const uint8_t* data, size_t len) {
                g_parser.parse(data, len);
            });
            g_serial.startReading();

            std::cout << "Driver running with serial input. Press Ctrl+C to exit." << std::endl;

            while (g_running) {
                if (g_driverHost) {
                    g_driverHost->updateFromParser(g_parser);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));  // ~1000Hz
            }

            g_serial.stopReading();
            g_serial.close();
        } else {
            std::cerr << "Failed to open serial: " << g_serial.getLastError() << std::endl;
            return 1;
        }
    } else {
        std::cerr << "No serial port found" << std::endl;
        return 1;
    }

    return 0;
}

// ============================================================================
// Entry Point
// ============================================================================

void printUsage(const char* progName) {
    std::cout << "Usage: " << progName << " [options]\n"
              << "Options:\n"
              << "  --port <port>     Serial port (e.g., COM3, /dev/ttyUSB0)\n"
              << "  --standalone      Run in standalone test mode (no SteamVR)\n"
              << "  --driver          Run as SteamVR driver (default)\n"
              << "  --list-ports      List available serial ports and exit\n"
              << "  --help            Show this help\n"
              << std::endl;
}

int main(int argc, char* argv[]) {
    // Parse arguments
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];

        if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "--port" && i + 1 < argc) {
            g_serialPort = argv[++i];
        } else if (arg == "--standalone") {
            g_standaloneMode = true;
        } else if (arg == "--driver") {
            g_standaloneMode = false;
        } else if (arg == "--list-ports") {
            auto ports = SerialTransport::listPorts();
            std::cout << "Available serial ports:" << std::endl;
            for (const auto& port : ports) {
                std::cout << "  " << port << std::endl;
            }
            return 0;
        }
    }

    // Setup signal handler
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
#if defined(_WIN32)
    signal(SIGBREAK, signalHandler);
#endif

    // Initialize parser callbacks
    g_parser.setHMDCallback(onHMDData);
    g_parser.setControllerCallback(onControllerData);
    g_parser.setStatusCallback(onStatus);

    // Run
    if (g_standaloneMode) {
        return runStandalone();
    } else {
        return runAsDriver();
    }
}