# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.1.1)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.1.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico_w CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(blink_any C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()


# Add executable. Default name is the project name, version 0.1
set(FREERTOS_KERNEL_PATH "${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS-Kernel")

set(FREERTOS_CONFIG_FILE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/" CACHE STRING "Local Config")
include(${FREERTOS_KERNEL_PATH}/portable/ThirdParty/GCC/RP2040/FreeRTOS_Kernel_import.cmake)
# Add executable. Default name is the project name, version 0.1

if(NOT PICO_CYW43_SUPPORTED)
    message("Only building blink_any for non W boards as PICO_CYW43_SUPPORTED is not set")
endif()


set(WIFI_SSID "iaq_wifi")
set(WIFI_PASSWORD "1234567890")


set(TEST_TCP_SERVER_IP "192.168.100.79") # Change this to your TCP server IP

add_executable(blink_any
    picow_tcp_client_freertos.c
)
target_include_directories(blink_any PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
)
target_compile_definitions(blink_any PRIVATE
        WIFI_SSID=\"${WIFI_SSID}\"
        WIFI_PASSWORD=\"${WIFI_PASSWORD}\"
        # CYW43_NETUTILS
            TEST_TCP_SERVER_IP=\"${TEST_TCP_SERVER_IP}\"

)

# pull in common dependencies
target_link_libraries(blink_any pico_stdlib
    # pico_async_context_threadsafe_background
    # pico_async_context_freertos
    pico_cyw43_arch_lwip_threadsafe_background
    cmsis_core
    # pico_stdlib
    FreeRTOS-Kernel
    FreeRTOS-Kernel-Heap4
    # pico_cyw43_arch_lwip_sys_freertos
    # pico_cyw43_arch_none

)

target_compile_definitions(pico_cyw43_arch_lwip_sys_freertos INTERFACE
    LWIP_TIMEVAL_PRIVATE=0
)


# create map/bin/hex file etc.
pico_add_extra_outputs(blink_any)

pico_enable_stdio_usb(blink_any 1)
pico_enable_stdio_uart(blink_any 1)
# add url via pico_set_program_url
