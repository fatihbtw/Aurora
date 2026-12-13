# windows specific packaging
install(TARGETS sunshine RUNTIME DESTINATION "." COMPONENT application)

# Hardening: include zlib1.dll (loaded via LoadLibrary() in openssl's libcrypto.a)
install(FILES "${ZLIB}" DESTINATION "." COMPONENT application)

# ARM64: include minhook-detours DLL (shared library for ARM64)
if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64" AND DEFINED _MINHOOK_DLL)
    install(FILES "${_MINHOOK_DLL}" DESTINATION "." COMPONENT application)
endif()

# Adding tools
install(TARGETS dxgi-info RUNTIME DESTINATION "tools" COMPONENT dxgi)
install(TARGETS audio-info RUNTIME DESTINATION "tools" COMPONENT audio)

# Mandatory tools
install(TARGETS sunshinesvc RUNTIME DESTINATION "tools" COMPONENT application)

# Mandatory scripts
install(FILES
        "${SUNSHINE_SOURCE_ASSETS_DIR}/windows/misc/sunshine-setup.ps1"
        "${SUNSHINE_SOURCE_ASSETS_DIR}/windows/misc/sunshine-setup-process.ps1"
        DESTINATION "scripts"
        COMPONENT assets)
install(DIRECTORY "${SUNSHINE_SOURCE_ASSETS_DIR}/windows/misc/service/"
        DESTINATION "scripts"
        COMPONENT assets)
install(DIRECTORY "${SUNSHINE_SOURCE_ASSETS_DIR}/windows/misc/migration/"
        DESTINATION "scripts"
        COMPONENT assets)
install(DIRECTORY "${SUNSHINE_SOURCE_ASSETS_DIR}/windows/misc/path/"
        DESTINATION "scripts"
        COMPONENT assets)

# Configurable options for the service
install(DIRECTORY "${SUNSHINE_SOURCE_ASSETS_DIR}/windows/misc/autostart/"
        DESTINATION "scripts"
        COMPONENT autostart)

# scripts
install(DIRECTORY "${SUNSHINE_SOURCE_ASSETS_DIR}/windows/misc/firewall/"
        DESTINATION "scripts"
        COMPONENT firewall)

# Optional Virtual Display Driver (https://github.com/VirtualDrivers/Virtual-Display-Driver, MIT)
# installed with NefCon (https://github.com/nefarius/nefcon, MIT). Both are downloaded at configure time.
option(AURORA_BUNDLE_VDD "Bundle the optional Virtual Display Driver in the Windows installer" ON)
if(AURORA_BUNDLE_VDD)
    set(AURORA_VDD_VERSION "25.7.23")
    set(AURORA_NEFCON_VERSION "1.14.0")
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "ARM64")
        set(AURORA_VDD_ARCH "ARM64")
        set(AURORA_VDD_SHA256 "dcd487161469c726bab60f174a7e7f70ee02afd437cad0d5c0e6755953de5a25")
    else()
        set(AURORA_VDD_ARCH "x86")  # the upstream x86 package contains the x64 driver
        set(AURORA_VDD_SHA256 "e24210692b442b39af763536330ce78b423f19342b7a7792c26de3944e418b3a")
    endif()
    set(AURORA_NEFCON_SHA256 "a15557da24a9efca203158de3b43b0eaf982db231f0194031f1ed428bc13e669")

    set(AURORA_VDD_DOWNLOAD_DIR "${CMAKE_BINARY_DIR}/aurora_vdd")
    set(AURORA_VDD_ZIP "${AURORA_VDD_DOWNLOAD_DIR}/vdd-${AURORA_VDD_VERSION}-${AURORA_VDD_ARCH}.zip")
    set(AURORA_NEFCON_ZIP "${AURORA_VDD_DOWNLOAD_DIR}/nefcon-${AURORA_NEFCON_VERSION}.zip")
    set(AURORA_VDD_BASE_URL "https://github.com/VirtualDrivers/Virtual-Display-Driver/releases/download")
    set(AURORA_NEFCON_BASE_URL "https://github.com/nefarius/nefcon/releases/download")
    file(DOWNLOAD
            "${AURORA_VDD_BASE_URL}/${AURORA_VDD_VERSION}/VirtualDisplayDriver-${AURORA_VDD_ARCH}.Driver.Only.zip"
            "${AURORA_VDD_ZIP}"
            EXPECTED_HASH SHA256=${AURORA_VDD_SHA256}
            TLS_VERIFY ON)
    file(DOWNLOAD
            "${AURORA_NEFCON_BASE_URL}/v${AURORA_NEFCON_VERSION}/nefcon_v${AURORA_NEFCON_VERSION}.zip"
            "${AURORA_NEFCON_ZIP}"
            EXPECTED_HASH SHA256=${AURORA_NEFCON_SHA256}
            TLS_VERIFY ON)
    # cmake-lint: disable=E1126
    file(ARCHIVE_EXTRACT INPUT "${AURORA_VDD_ZIP}" DESTINATION "${AURORA_VDD_DOWNLOAD_DIR}/vdd")
    file(ARCHIVE_EXTRACT INPUT "${AURORA_NEFCON_ZIP}" DESTINATION "${AURORA_VDD_DOWNLOAD_DIR}/nefcon")

    if(CMAKE_SYSTEM_PROCESSOR MATCHES "ARM64")
        set(AURORA_NEFCON_ARCH "ARM64")
    else()
        set(AURORA_NEFCON_ARCH "x64")
    endif()

    install(DIRECTORY "${AURORA_VDD_DOWNLOAD_DIR}/vdd/VirtualDisplayDriver/"
            DESTINATION "tools/vdd"
            COMPONENT vdd)
    install(PROGRAMS "${AURORA_VDD_DOWNLOAD_DIR}/nefcon/${AURORA_NEFCON_ARCH}/nefconw.exe"
            DESTINATION "tools/vdd"
            COMPONENT vdd)
    install(FILES "${CMAKE_SOURCE_DIR}/cmake/packaging/vdd/THIRD-PARTY-NOTICES.txt"
            DESTINATION "tools/vdd"
            COMPONENT vdd)
    install(DIRECTORY "${SUNSHINE_SOURCE_ASSETS_DIR}/windows/misc/vdd/"
            DESTINATION "scripts"
            COMPONENT vdd)
endif()

# Sunshine assets
install(DIRECTORY "${SUNSHINE_SOURCE_ASSETS_DIR}/windows/assets/"
        DESTINATION "${SUNSHINE_ASSETS_DIR}"
        COMPONENT assets)

# copy assets (excluding shaders) to build directory, for running without install
file(COPY "${SUNSHINE_SOURCE_ASSETS_DIR}/windows/assets/"
        DESTINATION "${CMAKE_BINARY_DIR}/assets"
        PATTERN "shaders" EXCLUDE)
# use junction for shaders directory
cmake_path(CONVERT "${SUNSHINE_SOURCE_ASSETS_DIR}/windows/assets/shaders"
        TO_NATIVE_PATH_LIST shaders_in_build_src_native)
cmake_path(CONVERT "${CMAKE_BINARY_DIR}/assets/shaders" TO_NATIVE_PATH_LIST shaders_in_build_dest_native)
execute_process(COMMAND cmd.exe /c mklink /J "${shaders_in_build_dest_native}" "${shaders_in_build_src_native}")

set(CPACK_PACKAGE_ICON "${CMAKE_SOURCE_DIR}\\\\sunshine.ico")

# The name of the directory that will be created in C:/Program files/.
# migrate-config.bat copies the configuration of a previous "Program Files/Sunshine" installation.
set(CPACK_PACKAGE_INSTALL_DIRECTORY "${PROJECT_DISPLAY_NAME}")

# Name shown in the installer and in Windows "Apps & features"
set(CPACK_PACKAGE_NAME "${PROJECT_DISPLAY_NAME}")

# Setting components groups and dependencies
set(CPACK_COMPONENT_GROUP_CORE_EXPANDED true)

# sunshine binary
set(CPACK_COMPONENT_APPLICATION_DISPLAY_NAME "${PROJECT_DISPLAY_NAME}")
set(CPACK_COMPONENT_APPLICATION_DESCRIPTION "${PROJECT_DISPLAY_NAME} main application and required components.")
set(CPACK_COMPONENT_APPLICATION_GROUP "Core")
set(CPACK_COMPONENT_APPLICATION_REQUIRED true)
set(CPACK_COMPONENT_APPLICATION_DEPENDS assets)

# service auto-start script
set(CPACK_COMPONENT_AUTOSTART_DISPLAY_NAME "Launch on Startup")
set(CPACK_COMPONENT_AUTOSTART_DESCRIPTION
        "If enabled, launches ${PROJECT_DISPLAY_NAME} automatically on system startup.")
set(CPACK_COMPONENT_AUTOSTART_GROUP "Core")

# assets
set(CPACK_COMPONENT_ASSETS_DISPLAY_NAME "Required Assets")
set(CPACK_COMPONENT_ASSETS_DESCRIPTION "Shaders, default box art, and web UI.")
set(CPACK_COMPONENT_ASSETS_GROUP "Core")
set(CPACK_COMPONENT_ASSETS_REQUIRED true)

# audio tool
set(CPACK_COMPONENT_AUDIO_DISPLAY_NAME "audio-info")
set(CPACK_COMPONENT_AUDIO_DESCRIPTION "CLI tool providing information about sound devices.")
set(CPACK_COMPONENT_AUDIO_GROUP "Tools")

# display tool
set(CPACK_COMPONENT_DXGI_DISPLAY_NAME "dxgi-info")
set(CPACK_COMPONENT_DXGI_DESCRIPTION "CLI tool providing information about graphics cards and displays.")
set(CPACK_COMPONENT_DXGI_GROUP "Tools")

# firewall scripts
set(CPACK_COMPONENT_FIREWALL_DISPLAY_NAME "Add Firewall Exclusions")
set(CPACK_COMPONENT_FIREWALL_DESCRIPTION "Scripts to enable or disable firewall rules.")
set(CPACK_COMPONENT_FIREWALL_GROUP "Scripts")

# optional virtual display driver, not selected by default
if(AURORA_BUNDLE_VDD)
    set(CPACK_COMPONENT_VDD_DISPLAY_NAME "Virtual Display Driver")
    set(CPACK_COMPONENT_VDD_DESCRIPTION
            "Optional virtual monitor for streaming without a physical display or HDMI dummy plug.")
    set(CPACK_COMPONENT_VDD_GROUP "Tools")
    set(CPACK_COMPONENT_VDD_DISABLED true)
endif()

# include specific packaging
include(${CMAKE_MODULE_PATH}/packaging/windows_nsis.cmake)
include(${CMAKE_MODULE_PATH}/packaging/windows_wix.cmake)
