#!/bin/sh
set -eu
firmware_root=${1:?firmware root required}
output_root=${2:?external output directory required}
test_root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
mkdir -p "$output_root"
cc -std=c11 -DH863_HWTEST=1 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
  "$firmware_root/Core/Src/ntc_temperature.c" \
  -fno-omit-frame-pointer -I "$test_root/hal_stub" -I "$firmware_root/Core/Inc" -I "$firmware_root/Applications/HardwareTest" \
  "$test_root/test_board_test.c" "$firmware_root/Applications/HardwareTest/board_test.c" \
  "$firmware_root/Applications/HardwareTest/hwtest_model.c" \
  "$firmware_root/Applications/HardwareTest/hwtest_pages.c" \
  "$firmware_root/Core/Src/spi_nor.c" "$firmware_root/Applications/HardwareTest/hwtest_flash.c" \
  "$firmware_root/Core/Src/ui_text.c" "$firmware_root/Core/Src/boot_screen.c" "$firmware_root/Core/Src/display_test.c" \
  -lm -o "$output_root/test_board_test"
cd "$output_root"
"$output_root/test_board_test"
