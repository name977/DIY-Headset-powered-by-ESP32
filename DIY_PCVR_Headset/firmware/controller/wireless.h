#ifndef WIRELESS_H
#define WIRELESS_H

#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include "config.h"
#include "protocol.h"

// ============================================================================
// Wireless Communication (ESP-NOW / WiFi UDP)
// ============================================================================

class WirelessManager {
public:
    WirelessManager();

    bool begin();
    void update();

    // Send functions
    bool sendImu(const ControllerImuPacket* pkt);
    bool sendInputs(const ControllerInputPacket* pkt);
    bool sendBattery(const ControllerBatteryPacket* pkt);
    bool sendStatus(const ControllerStatusPacket* pkt);
    bool sendPairing(const ControllerPairingPacket* pkt);

    // Pairing
    void startPairing();
    void stopPairing();
    bool isPaired() const { return _paired; }
    const uint8_t* getReceiverMAC() const { return _receiverMAC; }

    // Status
    int8_t getRSSI() const { return _rssi; }
    uint32_t getPacketsSent() const { return _packetsSent; }
    uint32_t getPacketsFailed() const { return _packetsFailed; }
    uint16_t getSendRateHz() const { return _sendRateHz; }

    // Callbacks
    void onPairingComplete(void (*callback)(bool success)) { _pairingCallback = callback; }
    void onDataSent(void (*callback)(const uint8_t* mac, bool success)) { _sendCallback = callback; }

private:
    // ESP-NOW
    bool _initESPNow();
    bool _sendESPNow(const uint8_t* data, size_t len);
    static void _onSent(const uint8_t* mac, esp_now_send_status_t status);
    static void _onRecv(const uint8_t* mac, const uint8_t* data, int len);

    // WiFi UDP (fallback)
    bool _initWiFiUDP();
    bool _sendUDP(const uint8_t* data, size_t len);

    // Pairing state
    bool _paired = false;
    bool _pairingMode = false;
    uint32_t _pairingStartTime = 0;
    uint8_t _receiverMAC[6] = {0};
    void (*_pairingCallback)(bool) = nullptr;

    // Send callback
    void (*_sendCallback)(const uint8_t*, bool) = nullptr;

    // Statistics
    int8_t _rssi = 0;
    uint32_t _packetsSent = 0;
    uint32_t _packetsFailed = 0;
    uint16_t _sendRateHz = 0;
    uint32_t _lastRateCalc = 0;
    uint32_t _packetsSinceRateCalc = 0;

    // Send timing
    uint32_t _lastImuSend = 0;
    uint32_t _lastInputSend = 0;
    uint32_t _lastBatterySend = 0;
    uint32_t _lastStatusSend = 0;

    // Sequence numbers
    uint8_t _imuSeq = 0;
    uint8_t _inputSeq = 0;
    uint8_t _batterySeq = 0;
    uint8_t _statusSeq = 0;
    uint8_t _pairingSeq = 0;

    // Peer info
    esp_now_peer_info_t _peerInfo;
};

extern WirelessManager wireless;

#endif // WIRELESS_H