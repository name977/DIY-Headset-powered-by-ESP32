#include "openvr_driver.h"
#include <cmath>
#include <cstring>
#include <iostream>

// ============================================================================
// DIYHMDDriver Implementation
// ============================================================================

DIYHMDDriver::DIYHMDDriver() {
    memset(&_pose, 0, sizeof(_pose));
    _pose.poseTimeOffset = 0.0f;
    _pose.poseIsValid = false;
    _pose.result = vr::TrackingResult_Uninitialized;
    _pose.deviceIsConnected = true;
}

DIYHMDDriver::~DIYHMDDriver() {}

vr::EVRInitError DIYHMDDriver::Activate(vr::TrackedDeviceIndex_t unObjectId) {
    _deviceIndex = unObjectId;
    _propertyContainer = vr::VRProperties()->TrackedDeviceToPropertyContainer(_deviceIndex);

    setupProperties();

    _active = true;
    std::cout << "DIY HMD Driver: Activated (index " << unObjectId << ")" << std::endl;

    return vr::VRInitError_None;
}

void DIYHMDDriver::Deactivate() {
    _active = false;
    _deviceIndex = vr::k_unTrackedDeviceIndexInvalid;
    _propertyContainer = vr::k_ulInvalidPropertyContainer;
    std::cout << "DIY HMD Driver: Deactivated" << std::endl;
}

void DIYHMDDriver::EnterStandby() {}

void* DIYHMDDriver::GetComponent(const char* pchComponentNameAndVersion) {
    if (strcmp(pchComponentNameAndVersion, vr::ITrackedDeviceServerDriver_Version) == 0) {
        return this;
    }
    if (_propertyContainer != vr::k_ulInvalidPropertyContainer &&
        strcmp(pchComponentNameAndVersion, vr::IVRDisplayComponent_Version) == 0) {
        return this;
    }
    return nullptr;
}

void DIYHMDDriver::DebugRequest(const char* pchRequest, char* pchResponseBuffer, uint32_t unResponseBufferSize) {
    if (strcmp(pchRequest, "get_pose") == 0) {
        snprintf(pchResponseBuffer, unResponseBufferSize,
                 "Pos: %.3f %.3f %.3f | Rot: %.3f %.3f %.3f %.3f | Valid: %d",
                 _pose.vecPosition.v[0], _pose.vecPosition.v[1], _pose.vecPosition.v[2],
                 _pose.qRotation.w, _pose.qRotation.x, _pose.qRotation.y, _pose.qRotation.z,
                 _pose.poseIsValid);
    } else if (strcmp(pchRequest, "recenter") == 0) {
        _needsRecenter = true;
        snprintf(pchResponseBuffer, unResponseBufferSize, "Recenter queued");
    } else {
        snprintf(pchResponseBuffer, unResponseBufferSize, "Unknown request");
    }
}

vr::DriverPose_t DIYHMDDriver::GetPose() {
    return _pose;
}

void DIYHMDDriver::updatePose(const PacketParser::ParsedHMDData& data) {
    if (!data.valid || !_active) return;

    // Convert quaternion (BNO085: qw, qx, qy, qz) -> OpenVR: w, x, y, z
    vr::HmdQuaternion_t q = {
        data.qw,  // w
        data.qx,  // x
        data.qy,  // y
        data.qz   // z
    };

    // Apply recenter offset if needed
    if (_needsRecenter) {
        _recenterOffset = conjugateQuat(q);
        _needsRecenter = false;
    }

    // Apply recenter
    q = multiplyQuat(_recenterOffset, q);

    // Normalize
    float len = sqrt(q.w*q.w + q.x*q.x + q.y*q.y + q.z*q.z);
    if (len > 0) {
        q.w /= len; q.x /= len; q.y /= len; q.z /= len;
    }

    // Update pose
    _pose.qRotation = q;
    _pose.vecPosition = {0.0f, 0.0f, 0.0f};  // Position from optical tracking (external)
    _pose.vecVelocity = {0.0f, 0.0f, 0.0f};
    _pose.vecAngularVelocity = {0.0f, 0.0f, 0.0f};
    _pose.vecAcceleration = {0.0f, 0.0f, 0.0f};
    _pose.vecAngularAcceleration = {0.0f, 0.0f, 0.0f};
    _pose.poseTimeOffset = -0.01f;  // Estimated latency
    _pose.poseIsValid = true;
    _pose.result = vr::TrackingResult_Running_OK;
    _pose.deviceIsConnected = true;

    _poseValid = true;

    // Notify SteamVR of pose update
    if (_serverDriverHost) {
        _serverDriverHost->TrackedDevicePoseUpdated(_deviceIndex, _pose, sizeof(_pose));
    }
}

void DIYHMDDriver::updateInputs(const PacketParser::ParsedControllerData& left,
                                 const PacketParser::ParsedControllerData& right) {
    // HMD doesn't have direct inputs, but could forward button events
    if (left.valid && (left.buttons & 0x01)) {  // Recenter button
        _needsRecenter = true;
    }
}

void DIYHMDDriver::setupProperties() {
    vr::VRProperties()->SetStringProperty(_propertyContainer, vr::Prop_ModelNumber_String, "DIY_PCVR_HMD");
    vr::VRProperties()->SetStringProperty(_propertyContainer, vr::Prop_RenderModelName_String, "diy_pcv_hmd");
    vr::VRProperties()->SetStringProperty(_propertyContainer, vr::Prop_ManufacturerName_String, "DIY_PCVR");
    vr::VRProperties()->SetStringProperty(_propertyContainer, vr::Prop_TrackingSystemName_String, "DIY_PCVR");
    vr::VRProperties()->SetStringProperty(_propertyContainer, vr::Prop_SerialNumber_String, "DIY_HMD_001");

    vr::VRProperties()->SetUint64Property(_propertyContainer, vr::Prop_CurrentUniverseId_Uint64, 1);
    vr::VRProperties()->SetUint64Property(_propertyContainer, vr::Prop_PreviousUniverseId_Uint64, 1);

    vr::VRProperties()->SetInt32Property(_propertyContainer, vr::Prop_DeviceClass_Int32, vr::TrackedDeviceClass_HMD);

    // Display properties (minimal for SteamVR)
    vr::VRProperties()->SetFloatProperty(_propertyContainer, vr::Prop_UserIpdMeters_Float, 0.063f);
    vr::VRProperties()->SetFloatProperty(_propertyContainer, vr::Prop_UserHeadToEyeDepthMeters_Float, 0.0f);
    vr::VRProperties()->SetFloatProperty(_propertyContainer, vr::Prop_DisplayFrequency_Float, 90.0f);
    vr::VRProperties()->SetFloatProperty(_propertyContainer, vr::Prop_SecondsFromVsyncToPhotons_Float, 0.011f);

    // Tracking capabilities
    vr::VRProperties()->SetBoolProperty(_propertyContainer, vr::Prop_DeviceIsWireless_Bool, true);
    vr::VRProperties()->SetBoolProperty(_propertyContainer, vr::Prop_DeviceProvidesBatteryStatus_Bool, false);
    vr::VRProperties()->SetBoolProperty(_propertyContainer, vr::Prop_Firmware_ManualUpdate_Bool, false);
}

void DIYHMDDriver::applyRecenter(const vr::HmdQuaternion_t& q) {
    _recenterOffset = conjugateQuat(q);
}

vr::HmdQuaternion_t DIYHMDDriver::multiplyQuat(const vr::HmdQuaternion_t& a, const vr::HmdQuaternion_t& b) {
    vr::HmdQuaternion_t result;
    result.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    result.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
    result.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
    result.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
    return result;
}

vr::HmdQuaternion_t DIYHMDDriver::conjugateQuat(const vr::HmdQuaternion_t& q) {
    return {q.w, -q.x, -q.y, -q.z};
}

// ============================================================================
// DIYControllerDriver Implementation
// ============================================================================

DIYControllerDriver::DIYControllerDriver(vr::ETrackedControllerRole role)
    : _role(role) {
    memset(&_pose, 0, sizeof(_pose));
    _pose.poseTimeOffset = 0.0f;
    _pose.poseIsValid = false;
    _pose.result = vr::TrackingResult_Uninitialized;
    _pose.deviceIsConnected = true;

    memset(&_controllerState, 0, sizeof(_controllerState));
    _controllerState.unPacketNum = 0;
}

DIYControllerDriver::~DIYControllerDriver() {}

vr::EVRInitError DIYControllerDriver::Activate(vr::TrackedDeviceIndex_t unObjectId) {
    _deviceIndex = unObjectId;
    _propertyContainer = vr::VRProperties()->TrackedDeviceToPropertyContainer(_deviceIndex);

    setupProperties();
    setupInputComponents();

    _active = true;
    std::cout << "DIY Controller Driver: Activated (index " << unObjectId
              << ", role " << (_role == vr::TrackedControllerRole_LeftHand ? "Left" : "Right") << ")"
              << std::endl;

    return vr::VRInitError_None;
}

void DIYControllerDriver::Deactivate() {
    _active = false;
    _deviceIndex = vr::k_unTrackedDeviceIndexInvalid;
    _propertyContainer = vr::k_ulInvalidPropertyContainer;
    std::cout << "DIY Controller Driver: Deactivated" << std::endl;
}

void DIYControllerDriver::EnterStandby() {}

void* DIYControllerDriver::GetComponent(const char* pchComponentNameAndVersion) {
    if (strcmp(pchComponentNameAndVersion, vr::ITrackedDeviceServerDriver_Version) == 0) {
        return this;
    }
    if (_propertyContainer != vr::k_ulInvalidPropertyContainer &&
        strcmp(pchComponentNameAndVersion, vr::IVRControllerComponent_Version) == 0) {
        return this;
    }
    return nullptr;
}

void DIYControllerDriver::DebugRequest(const char* pchRequest, char* pchResponseBuffer, uint32_t unResponseBufferSize) {
    if (strcmp(pchRequest, "get_pose") == 0) {
        snprintf(pchResponseBuffer, unResponseBufferSize,
                 "Pos: %.3f %.3f %.3f | Rot: %.3f %.3f %.3f %.3f | Buttons: 0x%llX",
                 _pose.vecPosition.v[0], _pose.vecPosition.v[1], _pose.vecPosition.v[2],
                 _pose.qRotation.w, _pose.qRotation.x, _pose.qRotation.y, _pose.qRotation.z,
                 _controllerState.ulButtonPressed);
    } else {
        snprintf(pchResponseBuffer, unResponseBufferSize, "Unknown request");
    }
}

vr::DriverPose_t DIYControllerDriver::GetPose() {
    return _pose;
}

void DIYControllerDriver::updatePose(const PacketParser::ParsedControllerData& data) {
    if (!data.valid || !data.has_imu || !_active) return;

    vr::HmdQuaternion_t q = {data.qw, data.qx, data.qy, data.qz};

    // Normalize
    float len = sqrt(q.w*q.w + q.x*q.x + q.y*q.y + q.z*q.z);
    if (len > 0) {
        q.w /= len; q.x /= len; q.y /= len; q.z /= len;
    }

    _pose.qRotation = q;
    _pose.vecPosition = {0.0f, 0.0f, 0.0f};  // Position from optical tracking
    _pose.vecVelocity = {0.0f, 0.0f, 0.0f};
    _pose.vecAngularVelocity = {0.0f, 0.0f, 0.0f};
    _pose.poseTimeOffset = -0.01f;
    _pose.poseIsValid = true;
    _pose.result = vr::TrackingResult_Running_OK;
    _pose.deviceIsConnected = true;

    _poseValid = true;

    if (_serverDriverHost) {
        _serverDriverHost->TrackedDevicePoseUpdated(_deviceIndex, _pose, sizeof(_pose));
    }
}

void DIYControllerDriver::updateInputs(const PacketParser::ParsedControllerData& data) {
    if (!data.valid || !_active) return;

    updateControllerState(data);

    // Update input components
    if (_input) {
        // Analog inputs
        float tx = data.thumbstick_x / 32767.0f;
        float ty = data.thumbstick_y / 32767.0f;
        float trig = data.trigger / 65535.0f;

        _input->UpdateBooleanComponent(_handleClick, data.buttons & BTN_THUMBSTICK_CLICK, 0);
        _input->UpdateBooleanComponent(_handleTouch, data.buttons & (BTN_A | BTN_B), 0);
        _input->UpdateScalarComponent(_handleTrigger, trig, 0);
        _input->UpdateScalarComponent(_handleGrip, (data.buttons & BTN_GRIP) ? 1.0f : 0.0f, 0);

        // Touchpad/thumbstick
        _input->UpdateScalarComponent(_handleTouch, tx, 0);  // X
        _input->UpdateScalarComponent(_handleTouch, ty, 0);  // Y - need separate handle
    }
}

void DIYControllerDriver::setupProperties() {
    const char* roleStr = (_role == vr::TrackedControllerRole_LeftHand) ? "left" : "right";
    const char* serial = (_role == vr::TrackedControllerRole_LeftHand) ? "DIY_CTRL_L_001" : "DIY_CTRL_R_001";
    const char* model = "DIY_PCVR_Controller";

    vr::VRProperties()->SetStringProperty(_propertyContainer, vr::Prop_ModelNumber_String, model);
    vr::VRProperties()->SetStringProperty(_propertyContainer, vr::Prop_RenderModelName_String, "diy_pcv_controller");
    vr::VRProperties()->SetStringProperty(_propertyContainer, vr::Prop_ManufacturerName_String, "DIY_PCVR");
    vr::VRProperties()->SetStringProperty(_propertyContainer, vr::Prop_TrackingSystemName_String, "DIY_PCVR");
    vr::VRProperties()->SetStringProperty(_propertyContainer, vr::Prop_SerialNumber_String, serial);
    vr::VRProperties()->SetStringProperty(_propertyContainer, vr::Prop_ControllerType_String, "diy_pcv_controller");
    vr::VRProperties()->SetStringProperty(_propertyContainer, vr::Prop_InputProfilePath_String, "{diy_pcv}/input/diy_controller_profile.json");

    vr::VRProperties()->SetUint64Property(_propertyContainer, vr::Prop_CurrentUniverseId_Uint64, 1);
    vr::VRProperties()->SetUint64Property(_propertyContainer, vr::Prop_PreviousUniverseId_Uint64, 1);

    vr::VRProperties()->SetInt32Property(_propertyContainer, vr::Prop_DeviceClass_Int32, vr::TrackedDeviceClass_Controller);
    vr::VRProperties()->SetInt32Property(_propertyContainer, vr::Prop_ControllerRoleHint_Int32, _role);

    vr::VRProperties()->SetBoolProperty(_propertyContainer, vr::Prop_DeviceIsWireless_Bool, true);
    vr::VRProperties()->SetBoolProperty(_propertyContainer, vr::Prop_DeviceProvidesBatteryStatus_Bool, true);
}

void DIYControllerDriver::setupInputComponents() {
    _input = vr::VRDriverInput();

    // Create input components
    vr::EVRInputError err;

    // Pose
    err = _input->CreateScalarComponent(_propertyContainer, "/input/pose/raw", &_handlePose,
                                        vr::EVRScalarType_Absolute, vr::EVRScalarUnits_NormalizedOneSided);
    if (err != vr::VRInputError_None) std::cerr << "Failed to create pose component: " << err << std::endl;

    // Haptic
    err = _input->CreateHapticComponent(_propertyContainer, "/output/haptic", &_handleHaptic);
    if (err != vr::VRInputError_None) std::cerr << "Failed to create haptic component: " << err << std::endl;

    // Click (thumbstick press)
    err = _input->CreateBooleanComponent(_propertyContainer, "/input/click", &_handleClick);
    if (err != vr::VRInputError_None) std::cerr << "Failed to create click component: " << err << std::endl;

    // Touch (thumbstick touch / face buttons)
    err = _input->CreateBooleanComponent(_propertyContainer, "/input/touch", &_handleTouch);
    if (err != vr::VRInputError_None) std::cerr << "Failed to create touch component: " << err << std::endl;

    // Trigger
    err = _input->CreateScalarComponent(_propertyContainer, "/input/trigger", &_handleTrigger,
                                        vr::EVRScalarType_Absolute, vr::EVRScalarUnits_NormalizedOneSided);
    if (err != vr::VRInputError_None) std::cerr << "Failed to create trigger component: " << err << std::endl;

    // Grip
    err = _input->CreateScalarComponent(_propertyContainer, "/input/grip", &_handleGrip,
                                        vr::EVRScalarType_Absolute, vr::EVRScalarUnits_NormalizedOneSided);
    if (err != vr::VRInputError_None) std::cerr << "Failed to create grip component: " << err << std::endl;

    // Thumbstick X/Y (need separate components)
    // For simplicity, using touch for thumbstick
}

void DIYControllerDriver::updateControllerState(const PacketParser::ParsedControllerData& data) {
    _controllerState.unPacketNum++;

    // Buttons
    _controllerState.ulButtonPressed = buttonsToVRButtons(data.buttons);
    _controllerState.ulButtonTouched = buttonsToVRButtons(data.buttons);  // Simplified

    // Analog
    _controllerState.rAxis[0].x = data.thumbstick_x / 32767.0f;  // Thumbstick X
    _controllerState.rAxis[0].y = data.thumbstick_y / 32767.0f;  // Thumbstick Y
    _controllerState.rAxis[1].x = data.trigger / 65535.0f;       // Trigger
    _controllerState.rAxis[2].x = (data.buttons & BTN_GRIP) ? 1.0f : 0.0f;  // Grip
    _controllerState.rAxis[3].x = (data.buttons & BTN_SYSTEM) ? 1.0f : 0.0f; // System

    // Trackpad (alias thumbstick)
    _controllerState.rAxis[4].x = data.thumbstick_x / 32767.0f;
    _controllerState.rAxis[4].y = data.thumbstick_y / 32767.0f;
}

uint64_t DIYControllerDriver::buttonsToVRButtons(uint8_t buttons) {
    uint64_t vrButtons = 0;

    if (buttons & BTN_THUMBSTICK_CLICK) vrButtons |= vr::ButtonMaskFromId(vr::k_EButton_SteamVR_Touchpad);
    if (buttons & BTN_A) vrButtons |= vr::ButtonMaskFromId(vr::k_EButton_A);
    if (buttons & BTN_B) vrButtons |= vr::ButtonMaskFromId(vr::k_EButton_B);
    if (buttons & BTN_GRIP) vrButtons |= vr::ButtonMaskFromId(vr::k_EButton_Grip);
    if (buttons & BTN_SYSTEM) vrButtons |= vr::ButtonMaskFromId(vr::k_EButton_System);

    return vrButtons;
}

// ============================================================================
// DIYDriverHost Implementation
// ============================================================================

DIYDriverHost::DIYDriverHost()
    : _hmd(std::make_unique<DIYHMDDriver>()),
      _leftController(std::make_unique<DIYControllerDriver>(vr::TrackedControllerRole_LeftHand)),
      _rightController(std::make_unique<DIYControllerDriver>(vr::TrackedControllerRole_RightHand)) {}

DIYDriverHost::~DIYDriverHost() {
    Cleanup();
}

vr::EVRInitError DIYDriverHost::Init(vr::IVRDriverContext* pDriverContext) {
    _driverContext = pDriverContext;

    // Get server driver host interface
    vr::EVRInitError err;
    _serverDriverHost = (vr::IVRServerDriverHost*)pDriverContext->GetGenericInterface(vr::IVRServerDriverHost_Version, &err);
    if (err != vr::VRInitError_None) {
        std::cerr << "Failed to get IVRServerDriverHost: " << err << std::endl;
        return err;
    }

    // Initialize HMD
    vr::TrackedDeviceIndex_t hmdIndex = vr::k_unTrackedDeviceIndexInvalid;
    err = _serverDriverHost->TrackedDeviceAdded("DIY_HMD_001", vr::TrackedDeviceClass_HMD, _hmd.get());
    if (err != vr::VRInitError_None) {
        std::cerr << "Failed to add HMD: " << err << std::endl;
        return err;
    }

    // Initialize Left Controller
    vr::TrackedDeviceIndex_t leftIndex = vr::k_unTrackedDeviceIndexInvalid;
    err = _serverDriverHost->TrackedDeviceAdded("DIY_CTRL_L_001", vr::TrackedDeviceClass_Controller, _leftController.get());
    if (err != vr::VRInitError_None) {
        std::cerr << "Failed to add Left Controller: " << err << std::endl;
        return err;
    }

    // Initialize Right Controller
    vr::TrackedDeviceIndex_t rightIndex = vr::k_unTrackedDeviceIndexInvalid;
    err = _serverDriverHost->TrackedDeviceAdded("DIY_CTRL_R_001", vr::TrackedDeviceClass_Controller, _rightController.get());
    if (err != vr::VRInitError_None) {
        std::cerr << "Failed to add Right Controller: " << err << std::endl;
        return err;
    }

    _initialized = true;
    std::cout << "DIY PCVR Driver: Initialized successfully" << std::endl;

    return vr::VRInitError_None;
}

void DIYDriverHost::Cleanup() {
    if (_initialized) {
        _serverDriverHost = nullptr;
        _driverContext = nullptr;
        _initialized = false;
        std::cout << "DIY PCVR Driver: Cleaned up" << std::endl;
    }
}

const char* const* DIYDriverHost::GetInterfaceVersions() {
    static const char* versions[] = {
        vr::ITrackedDeviceServerDriver_Version,
        vr::IServerTrackedDeviceProvider_Version,
        nullptr
    };
    return versions;
}

uint32_t DIYDriverHost::GetTrackedDeviceCount() {
    return 3;  // HMD + Left + Right
}

vr::ITrackedDeviceServerDriver* DIYDriverHost::GetTrackedDeviceDriver(const char* pchDeviceSerialNumber) {
    if (strcmp(pchDeviceSerialNumber, "DIY_HMD_001") == 0) return _hmd.get();
    if (strcmp(pchDeviceSerialNumber, "DIY_CTRL_L_001") == 0) return _leftController.get();
    if (strcmp(pchDeviceSerialNumber, "DIY_CTRL_R_001") == 0) return _rightController.get();
    return nullptr;
}

void DIYDriverHost::RunFrame() {
    // Called every frame by SteamVR
    // Could process pending commands here
}

bool DIYDriverHost::ShouldBlockStandbyMode() {
    return false;
}

void DIYDriverHost::EnterStandby() {
    if (_hmd) _hmd->EnterStandby();
    if (_leftController) _leftController->EnterStandby();
    if (_rightController) _rightController->EnterStandby();
}

void DIYDriverHost::LeaveStandby() {
    // Not in interface, but for completeness
}

void DIYDriverHost::updateFromParser(PacketParser& parser) {
    if (!_initialized) return;

    // Update HMD
    const auto& hmdData = parser.getLatestHMD();
    if (hmdData.valid) {
        _hmd->updatePose(hmdData);
    }

    // Update Controllers
    const auto* leftCtrl = parser.getController(0x02);
    const auto* rightCtrl = parser.getController(0x03);

    if (leftCtrl && leftCtrl->valid) {
        _leftController->updatePose(*leftCtrl);
        _leftController->updateInputs(*leftCtrl);
    }

    if (rightCtrl && rightCtrl->valid) {
        _rightController->updatePose(*rightCtrl);
        _rightController->updateInputs(*rightCtrl);
    }
}

DIYControllerDriver* DIYDriverHost::getController(vr::ETrackedControllerRole role) {
    if (role == vr::TrackedControllerRole_LeftHand) return _leftController.get();
    if (role == vr::TrackedControllerRole_RightHand) return _rightController.get();
    return nullptr;
}

// ============================================================================
// SteamVR Factory Function
// ============================================================================

static DIYDriverHost g_driverHost;

extern "C" __declspec(dllexport) void* HmdDriverFactory(const char* pInterfaceName, int* pReturnCode) {
    if (strcmp(pInterfaceName, vr::IServerTrackedDeviceProvider_Version) == 0) {
        if (pReturnCode) *pReturnCode = vr::VRInitError_None;
        return &g_driverHost;
    }

    if (pReturnCode) *pReturnCode = vr::VRInitError_Init_InterfaceNotFound;
    return nullptr;
}