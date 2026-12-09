# SPDX-License-Identifier: Apache-2.0
#
# SmartBand BLE bootloader. Flash this first (SWD or UF2), then the
# application which is linked into slot0 at 0x30000.

cmake_minimum_required(VERSION 3.20.0)

# Board overlays in boards/ would otherwise skip app.overlay.
set(EXTRA_DTC_OVERLAY_FILE ${CMAKE_CURRENT_SOURCE_DIR}/app.overlay)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smartband_btl LANGUAGES C)

target_sources(app PRIVATE
  src/main.c
  src/flash_img.c
  src/ble_dfu.c
  src/jump.c
  src/sha256.c
)

target_include_directories(app PRIVATE src)
