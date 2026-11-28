#pragma once

#include <openvr.h>
#include <string>
#include <memory>
#include "packet_parser.h"

// ============================================================================
// OpenVR Driver Bridge - Implements ITrackedDeviceServerDriver
// Compatible with SteamVR via HadesVR-style driver
// ============================================================================

class DIYHMDDriver : public vr::ITrackedDeviceServerDriver {
public:
    DIYHMDDriver();
    virtual ~DIYHMDDriver();

    // ITrackedDeviceServerDriver
    virtual vr::EVRInitError Activate(vr::TrackedDeviceIndex_t unObjectId) override;
    virtual void Deactivate() override;
    virtual void EnterStandby() override;
    virtual void* GetComponent(const char* pchComponentNameAndVersion) override;
    virtual void DebugRequest(const char* pchRequest, char* pchResponseBuffer, uint32_t unResponseBufferSize) override;
    virtual vr::DriverPose_t GetPose() override;

    // Set parsed data from packet parser
    void updatePose(const PacketParser::ParsedHMDData& data);
    void updateInputs(const PacketParser::ParsedControllerData& left, const PacketParser::ParsedControllerData& right);

    // Device index
    vr::TrackedDeviceIndex_t getDeviceIndex() const { return _deviceIndex; }
    bool isActive() const { return _active; }

private:
    vr::TrackedDeviceIndex_t _deviceIndex = vr::k_unTrackedDeviceIndexInvalid;
    bool _active = false;
    bool _poseValid = false;

    // Current pose
    vr::DriverPose_t _pose = {};

    // Recenter offset
    vr::HmdQuaternion_t _recenterOffset = {1.0f, 0.0f, 0.0f, 0.0f};
    bool _needsRecenter = false;

    // Properties
    vr::PropertyContainerHandle_t _propertyContainer = vr::k_ulInvalidPropertyContainer;

    void setupProperties();
    void applyRecenter(const vr::HmdQuaternion_t& q);
    vr::HmdQuaternion_t multiplyQuat(const vr::HmdQuaternion_t& a, const vr::HmdQuaternion_t& b);
    vr::HmdQuaternion_t conjugateQuat(const vr::HmdQuaternion_t& q);
};

class DIYControllerDriver : public vr::ITrackedDeviceServerDriver {
public:
    DIYControllerDriver(vr::ETrackedControllerRole role);
    virtual ~DIYControllerDriver();

    // ITrackedDeviceServerDriver
    virtual vr::EVRInitError Activate(vr::TrackedDeviceIndex_t unObjectId) override;
    virtual void Deactivate() override;
    virtual void EnterStandby() override;
    virtual void* GetComponent(const char* pchComponentNameAndVersion) override;
    virtual void DebugRequest(const char* pchRequest, char* pchResponseBuffer, uint32_t unResponseBufferSize) override;
    virtual vr::DriverPose_t GetPose() override;

    // Set parsed data
    void updatePose(const PacketParser::ParsedControllerData& data);
    void updateInputs(const PacketParser::ParsedControllerData& data);

    vr::TrackedDeviceIndex_t getDeviceIndex() const { return _deviceIndex; }
    vr::ETrackedControllerRole getRole() const { return _role; }
    bool isActive() const { return _active; }

private:
    vr::TrackedDeviceIndex_t _deviceIndex = vr::k_unTrackedDeviceIndexInvalid;
    vr::ETrackedControllerRole _role;
    bool _active = false;
    bool _poseValid = false;

    vr::DriverPose_t _pose = {};

    // Controller state
    vr::VRControllerState_t _controllerState = {};
    uint32_t _lastButtonPress = 0;

    // Components
    vr::IVRDriverInput* _input = nullptr;
    vr::DriverHandle_t _handlePose = vr::k_ulInvalidDriverHandle;
    vr::DriverHandle_t _handleHaptic = vr::k_ulInvalidDriverHandle;
    vr::DriverHandle_t _handleClick = vr::k_ulInvalidDriverHandle;
    vr::DriverHandle_t _handleTouch = vr::k_ulInvalidDriverHandle;
    vr::DriverHandle_t _handleTrigger = vr::k_ulInvalidDriverHandle;
    vr::DriverHandle_t _handleGrip = vr::k_ulInvalidDriverHandle;

    void setupProperties();
    void setupInputComponents();
    void updateControllerState(const PacketParser::ParsedControllerData& data);
    uint64_t buttonsToVRButtons(uint8_t buttons);
};

// Driver host interface
class DIYDriverHost : public vr::IServerTrackedDeviceProvider {
public:
    DIYDriverHost();
    virtual ~DIYDriverHost();

    // IServerTrackedDeviceProvider
    virtual vr::EVRInitError Init(vr::IVRDriverContext* pDriverContext) override;
    virtual void Cleanup() override;
    virtual const char* const* GetInterfaceVersions() override;
    virtual uint32_t GetTrackedDeviceCount() override;
    virtual vr::ITrackedDeviceServerDriver* GetTrackedDeviceDriver(const char* pchDeviceSerialNumber) override;
    virtual void RunFrame() override;
    virtual bool ShouldBlockStandbyMode() override;
    virtual void EnterStandby() override;
    virtual void LeaveStandby() override;

    // Update from packet parser
    void updateFromParser(PacketParser& parser);

    // Get drivers
    DIYHMDDriver* getHMD() { return _hmd.get(); }
    DIYControllerDriver* getController(vr::ETrackedControllerRole role);

private:
    std::unique_ptr<DIYHMDDriver> _hmd;
    std::unique_ptr<DIYControllerDriver> _leftController;
    std::unique_ptr<DIYControllerDriver> _rightController;

    vr::IVRDriverContext* _driverContext = nullptr;
    vr::IVRServerDriverHost* _serverDriverHost = nullptr;

    bool _initialized = false;
};

// Factory function for SteamVR
extern "C" __declspec(dllexport) void* HmdDriverFactory(const char* pInterfaceName, int* pReturnCode);