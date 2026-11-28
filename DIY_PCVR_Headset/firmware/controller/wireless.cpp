#include "wireless.h"
#include "config.h"

#if DEBUG_SERIAL
#define DEBUG_PRINT(...) Serial.printf(__VA_ARGS__)
#else
#define DEBUG_PRINT(...)
#endif

WirelessManager::WirelessManager() {}

bool WirelessManager::begin() {
    DEBUG_PRINT("Wireless: Initializing...\n");

    // Initialize WiFi (required for ESP-NOW)
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    delay(100);

    // Set channel
    esp_wifi_set_channel(ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE);

    // Initialize ESP-NOW
    if (!_initESPNow()) {
        DEBUG_PRINT("Wireless: ESP-NOW init failed\n");
        return false;
    }

    DEBUG_PRINT("Wireless: Ready (Channel %d)\n", ESPNOW_CHANNEL);
    DEBUG_PRINT("Wireless: MAC Address: %s\n", WiFi.macAddress().c_str());

    return true;
}

bool WirelessManager::_initESPNow() {
    if (esp_now_init() != ESP_OK) {
        DEBUG_PRINT("Wireless: esp_now_init failed\n");
        return false;
    }

    // Register callbacks
    esp_now_register_send_cb(_onSent);
    esp_now_register_recv_cb(_onRecv);

    // Configure peer (receiver) - will be set after pairing
    memset(&_peerInfo, 0, sizeof(_peerInfo));
    _peerInfo.channel = ESPNOW_CHANNEL;
    _peerInfo.encrypt = false;

    return true;
}

void WirelessManager::update() {
    uint32_t now = millis();

    // Calculate send rate
    if (now - _lastRateCalc >= 1000) {
        _sendRateHz = _packetsSinceRateCalc;
        _packetsSinceRateCalc = 0;
        _lastRateCalc = now;
    }

    // Handle pairing mode timeout
    if (_pairingMode && (now - _pairingStartTime > 30000)) {
        DEBUG_PRINT("Wireless: Pairing timeout\n");
        stopPairing();
        if (_pairingCallback) _pairingCallback(false);
    }
}

bool WirelessManager::sendImu(const ControllerImuPacket* pkt) {
    if (!_paired) return false;

    ControllerImuPacket p = *pkt;
    p.sequence = _imuSeq++;
    p.timestamp_us = micros();

    bool result = _sendESPNow((uint8_t*)&p, sizeof(p));
    if (result) {
        _packetsSent++;
        _packetsSinceRateCalc++;
    } else {
        _packetsFailed++;
    }
    return result;
}

bool WirelessManager::sendInputs(const ControllerInputPacket* pkt) {
    if (!_paired) return false;

    ControllerInputPacket p = *pkt;
    p.sequence = _inputSeq++;
    p.timestamp_us = micros();

    bool result = _sendESPNow((uint8_t*)&p, sizeof(p));
    if (result) {
        _packetsSent++;
        _packetsSinceRateCalc++;
    } else {
        _packetsFailed++;
    }
    return result;
}

bool WirelessManager::sendBattery(const ControllerBatteryPacket* pkt) {
    if (!_paired) return false;

    ControllerBatteryPacket p = *pkt;
    p.sequence = _batterySeq++;
    p.timestamp_us = micros();

    bool result = _sendESPNow((uint8_t*)&p, sizeof(p));
    if (result) {
        _packetsSent++;
        _packetsSinceRateCalc++;
    } else {
        _packetsFailed++;
    }
    return result;
}

bool WirelessManager::sendStatus(const ControllerStatusPacket* pkt) {
    if (!_paired) return false;

    ControllerStatusPacket p = *pkt;
    p.sequence = _statusSeq++;
    p.timestamp_us = micros();

    bool result = _sendESPNow((uint8_t*)&p, sizeof(p));
    if (result) {
        _packetsSent++;
        _packetsSinceRateCalc++;
    } else {
        _packetsFailed++;
    }
    return result;
}

bool WirelessManager::sendPairing(const ControllerPairingPacket* pkt) {
    ControllerPairingPacket p = *pkt;
    p.sequence = _pairingSeq++;
    p.timestamp_us = micros();

    // Send to broadcast address during pairing
    uint8_t broadcastMAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

    // Add temporary peer for broadcast
    esp_now_peer_info_t peerInfo = _peerInfo;
    memcpy(peerInfo.peer_addr, broadcastMAC, 6);
    esp_now_add_peer(&peerInfo);

    bool result = _sendESPNow((uint8_t*)&p, sizeof(p));

    // Remove broadcast peer
    esp_now_del_peer(broadcastMAC);

    if (result) {
        _packetsSent++;
        _packetsSinceRateCalc++;
    } else {
        _packetsFailed++;
    }
    return result;
}

bool WirelessManager::_sendESPNow(const uint8_t* data, size_t len) {
    if (!_paired && !_pairingMode) return false;

    esp_err_t result = esp_now_send(_paired ? _receiverMAC : (uint8_t*)"\xFF\xFF\xFF\xFF\xFF\xFF", data, len);
    return result == ESP_OK;
}

void WirelessManager::startPairing() {
    DEBUG_PRINT("Wireless: Starting pairing mode...\n");
    _pairingMode = true;
    _pairingStartTime = millis();
    _paired = false;

    // Send pairing request periodically
    ControllerPairingPacket pairPkt;
    buildPairingPacket(&pairPkt, DEVICE_ID, _pairingSeq++, micros(), 0,
                       (DEVICE_ID == 0x02) ? 0 : 1);  // 0=left, 1=right
    sendPairing(&pairPkt);
}

void WirelessManager::stopPairing() {
    _pairingMode = false;
    DEBUG_PRINT("Wireless: Pairing mode stopped\n");
}

void WirelessManager::onPairingComplete(void (*callback)(bool success)) {
    _pairingCallback = callback;
}

void WirelessManager::onDataSent(void (*callback)(const uint8_t* mac, bool success)) {
    _sendCallback = callback;
}

// ============================================================================
// ESP-NOW Callbacks (Static)
// ============================================================================

void WirelessManager::_onSent(const uint8_t* mac, esp_now_send_status_t status) {
    bool success = (status == ESP_NOW_SEND_SUCCESS);

    // Update RSSI from send status (approximate)
    // Note: ESP-NOW doesn't provide RSSI on send, only on receive

    if (wireless._sendCallback) {
        wireless._sendCallback(mac, success);
    }
}

void WirelessManager::_onRecv(const uint8_t* mac, const uint8_t* data, int len) {
    // Check sync byte
    if (len < 2 || data[0] != PACKET_SYNC_BYTE) return;

    uint8_t type = data[1];

    // Handle pairing response
    if (type == PKT_TYPE_PAIRING && wireless._pairingMode) {
        ControllerPairingPacket* pkt = (ControllerPairingPacket*)data;
        if (verifyChecksum(data, len) && pkt->action == 1) {  // Accept
            DEBUG_PRINT("Wireless: Pairing accepted by receiver\n");
            memcpy(wireless._receiverMAC, mac, 6);
            wireless._paired = true;
            wireless._pairingMode = false;

            // Add receiver as peer
            memcpy(wireless._peerInfo.peer_addr, mac, 6);
            esp_now_add_peer(&wireless._peerInfo);

            if (wireless._pairingCallback) {
                wireless._pairingCallback(true);
            }
        }
        return;
    }

    // Handle other commands from receiver (recenter, config, etc.)
    if (type == PKT_TYPE_COMMAND) {
        // Process commands from receiver
        DEBUG_PRINT("Wireless: Received command from receiver\n");
    }
}