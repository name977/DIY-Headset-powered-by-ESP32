cmake_minimum_required(VERSION 3.16)
project(DIY_PCVR_Driver VERSION 1.0.0 LANGUAGES CXX)

# ============================================================================
// DIY PCVR SteamVR Driver Build Configuration
// ============================================================================

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# ============================================================================
// Find OpenVR SDK
// ============================================================================

# Try to find OpenVR in standard locations
set(OPENVR_ROOT "" CACHE PATH "Path to OpenVR SDK root")

if(NOT OPENVR_ROOT)
    # Check common locations
    find_path(OPENVR_INCLUDE_DIR
        openvr.h
        PATHS
        "$ENV{OPENVR_SDK}/headers"
        "C:/Program Files (x86)/Steam/steamapps/common/SteamVR/tools/openvr/headers"
        "C:/Program Files/Steam/steamapps/common/SteamVR/tools/openvr/headers"
        "/usr/include/openvr"
        "/usr/local/include/openvr"
        "${CMAKE_SOURCE_DIR}/../../openvr/headers"
    )

    find_library(OPENVR_LIBRARY
        NAMES openvr_api
        PATHS
        "$ENV{OPENVR_SDK}/lib/win64"
        "C:/Program Files (x86)/Steam/steamapps/common/SteamVR/bin/win64"
        "C:/Program Files/Steam/steamapps/common/SteamVR/bin/win64"
        "/usr/lib"
        "/usr/local/lib"
    )

    if(OPENVR_INCLUDE_DIR AND OPENVR_LIBRARY)
        get_filename_component(OPENVR_ROOT ${OPENVR_INCLUDE_DIR} DIRECTORY)
        get_filename_component(OPENVR_ROOT ${OPENVR_ROOT} DIRECTORY)
        message(STATUS "Found OpenVR: ${OPENVR_ROOT}")
    else()
        message(WARNING "OpenVR SDK not found automatically. Set OPENVR_ROOT manually.")
        message(WARNING "Download from: https://github.com/ValveSoftware/openvr")
    endif()
endif()

if(OPENVR_ROOT)
    set(OPENVR_INCLUDE_DIR "${OPENVR_ROOT}/headers")
    if(WIN32)
        set(OPENVR_LIBRARY "${OPENVR_ROOT}/lib/win64/openvr_api.lib")
    else()
        set(OPENVR_LIBRARY "${OPENVR_ROOT}/lib/linux64/libopenvr_api.so")
    endif()
endif()

# ============================================================================
// Source Files
// ============================================================================

set(SOURCES
    src/main.cpp
    src/serial_transport.cpp
    src/packet_parser.cpp
    src/openvr_driver.cpp
)

set(HEADERS
    src/serial_transport.h
    src/packet_parser.h
    src/openvr_driver.h
)

# ============================================================================
// Target: Driver DLL
// ============================================================================

add_library(diy_pcv_driver SHARED ${SOURCES} ${HEADERS})

target_include_directories(diy_pcv_driver PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${OPENVR_INCLUDE_DIR}
)

target_compile_definitions(diy_pcv_driver PRIVATE
    _CRT_SECURE_NO_WARNINGS
    NOMINMAX
)

if(WIN32)
    target_compile_definitions(diy_pcv_driver PRIVATE
        WIN32_LEAN_AND_MEAN
        _WIN32_WINNT=0x0A00
    )
    target_link_libraries(diy_pcv_driver PRIVATE
        ${OPENVR_LIBRARY}
        setupapi.lib
        ws2_32.lib
    )
else()
    target_link_libraries(diy_pcv_driver PRIVATE
        ${OPENVR_LIBRARY}
        pthread
        dl
        rt
    )
endif()

# Output name for SteamVR driver
set_target_properties(diy_pcv_driver PROPERTIES
    OUTPUT_NAME "diy_pcv_driver"
    PREFIX ""
    SUFFIX ".dll"
)

# ============================================================================
// Installation
// ============================================================================

# SteamVR driver install path
if(WIN32)
    set(STEAMVR_DRIVER_PATH "$ENV{PROGRAMFILES(X86)}/Steam/steamapps/common/SteamVR/drivers")
else()
    set(STEAMVR_DRIVER_PATH "$ENV{HOME}/.steam/steam/steamapps/common/SteamVR/drivers")
endif()

install(TARGETS diy_pcv_driver
    LIBRARY DESTINATION "${STEAMVR_DRIVER_PATH}/diy_pcv/bin/win64"
    RUNTIME DESTINATION "${STEAMVR_DRIVER_PATH}/diy_pcv/bin/win64"
)

# Install driver.json manifest
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/driver.json.in
    ${CMAKE_CURRENT_BINARY_DIR}/driver.json @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/driver.json
    DESTINATION "${STEAMVR_DRIVER_PATH}/diy_pcv"
)

# ============================================================================
// Build Tools Target
// ============================================================================

add_custom_target(install_driver
    COMMAND ${CMAKE_COMMAND} --install ${CMAKE_BINARY_DIR} --prefix ""
    COMMENT "Installing driver to SteamVR drivers folder"
)

# ============================================================================
// Testing Target
// ============================================================================

enable_testing()

add_executable(test_parser test/test_parser.cpp src/packet_parser.cpp)
target_include_directories(test_parser PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
add_test(NAME packet_parser_test COMMAND test_parser)