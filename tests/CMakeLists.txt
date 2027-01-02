# Host-side tests of the firmware (Src/, Middlewares/liblcd/) against a
# recording fake STM32F1 HAL, CMSIS-RTOS, USB device library and a simulated
# ILI9320 LCD (fakes/). Not the firmware build, which needs the ARM toolchain
# and STM32Cube:
#   cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests
# -DCOVERAGE=ON adds gcc --coverage, for gcovr.
cmake_minimum_required(VERSION 3.16)
project(mcujishu_tests C CXX)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(COVERAGE "Build with gcc --coverage" OFF)
if(COVERAGE)
    add_compile_options(--coverage -O0 -g)
    add_link_options(--coverage)
endif()
add_compile_options(-Wall -Wextra)

set(REPO ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(FIRMWARE_SOURCES
    ${REPO}/Middlewares/liblcd/ili9320.c
    ${REPO}/Src/adc.c
    ${REPO}/Src/freertos.c
    ${REPO}/Src/gpio.c
    ${REPO}/Src/iwdg.c
    ${REPO}/Src/jdvlcd.c
    ${REPO}/Src/main.c
    ${REPO}/Src/spi.c
    ${REPO}/Src/stm32f1xx_hal_msp.c
    ${REPO}/Src/stm32f1xx_hal_timebase_TIM.c
    ${REPO}/Src/stm32f1xx_it.c
    ${REPO}/Src/system_stm32f1xx.c
    ${REPO}/Src/usart.c
    ${REPO}/Src/usb_device.c
    ${REPO}/Src/usbd_cdc_if.c
    ${REPO}/Src/usbd_conf.c
    ${REPO}/Src/usbd_desc.c)

# The firmware and the fakes, with main() renamed so that a test can call it.
add_library(firmware_host STATIC ${FIRMWARE_SOURCES} fakes/fake_hal.c fakes/fake_usbd.c firmware.c)
target_include_directories(firmware_host PUBLIC fakes ${REPO}/Inc ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(firmware_host PUBLIC STM32F103xB)
set_source_files_properties(${REPO}/Src/main.c PROPERTIES COMPILE_DEFINITIONS main=firmware_main)

# cJSON on its own: nothing in the firmware calls it yet.
add_library(cjson STATIC ${REPO}/Src/cJSON.c)
target_include_directories(cjson PUBLIC ${REPO}/Inc)

add_executable(test_cjson test_cjson.cpp limited_alloc.c)
target_link_libraries(test_cjson PRIVATE cjson)
add_executable(test_lcd test_lcd.cpp)
target_link_libraries(test_lcd PRIVATE firmware_host)
add_executable(test_jdvlcd test_jdvlcd.cpp)
target_link_libraries(test_jdvlcd PRIVATE firmware_host)
add_executable(test_peripherals test_peripherals.cpp)
target_link_libraries(test_peripherals PRIVATE firmware_host)
add_executable(test_firmware test_firmware.cpp)
target_link_libraries(test_firmware PRIVATE firmware_host)

enable_testing()
add_test(NAME cjson COMMAND test_cjson)
add_test(NAME lcd COMMAND test_lcd)
add_test(NAME jdvlcd COMMAND test_jdvlcd)
add_test(NAME peripherals COMMAND test_peripherals)
add_test(NAME firmware_default COMMAND test_firmware default)
add_test(NAME firmware_blink COMMAND test_firmware blink)
