cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(H863_FIRMWARE_TYPE "" CACHE STRING "Explicit application selection: HWTEST or APP")
set_property(CACHE H863_FIRMWARE_TYPE PROPERTY STRINGS HWTEST APP)
if(H863_FIRMWARE_TYPE STREQUAL "HWTEST")
    set(CMAKE_PROJECT_NAME H863_HWTEST)
elseif(H863_FIRMWARE_TYPE STREQUAL "APP")
    set(CMAKE_PROJECT_NAME H863_APP)
else()
    message(FATAL_ERROR "Select firmware explicitly: -DH863_FIRMWARE_TYPE=HWTEST or APP")
endif()

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/debug_log.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/board_sdram.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/ntc_temperature.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/ssd2828_bus.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/board_ssd2828.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/gc9503_panel.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/ssd2828_video.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/ui_text.c
)

if(H863_FIRMWARE_TYPE STREQUAL "HWTEST")
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/display_test.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/board_screen.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/boot_screen.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/board_display_diag.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Applications/HardwareTest/board_test.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Applications/HardwareTest/hwtest_app.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/spi_nor.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Applications/HardwareTest/hwtest_flash.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Applications/HardwareTest/hwtest_io.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Applications/HardwareTest/hwtest_model.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Applications/HardwareTest/hwtest_memory.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Applications/HardwareTest/hwtest_pages.c
)
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Applications/HardwareTest
)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE H863_HWTEST=1)
else()
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    Applications/ProductApp/product_app.c
    Applications/ProductApp/product_display.c
    Applications/ProductApp/product_screen_policy.c
    Applications/ProductApp/product_control.c
    Applications/ProductApp/product_antifreeze.c
    Applications/ProductApp/product_io.c
    Applications/ProductApp/product_ui.c
    Applications/ProductApp/product_graphics.c
    Applications/ProductApp/product_record.c
    Applications/ProductApp/product_store.c
    Applications/ProductApp/product_nv.c
    Core/Src/flash_layout.c
    Core/Src/spi_nor.c
    Applications/ProductApp/product_memory.c
    Applications/ProductApp/h863_protocol.c
    Applications/ProductApp/h863_uart.c
    Applications/ProductApp/product_h863_model.c
    Applications/ProductApp/product_h863.c
    Applications/ProductApp/ba111_protocol.c
    Applications/ProductApp/product_tds.c
    Applications/ProductApp/product_voice.c
)
set(H863_CONFIG_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/../H863/mcu_configHiLink.c" CACHE FILEPATH "Original private H863 product configuration; not copied into repository")
if(NOT EXISTS "${H863_CONFIG_SOURCE}")
    message(FATAL_ERROR "Provide the existing private configuration with -DH863_CONFIG_SOURCE=<path>")
endif()
target_sources(${CMAKE_PROJECT_NAME} PRIVATE "${H863_CONFIG_SOURCE}")
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE Applications/ProductApp)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE H863_APP=1)
endif()

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)
