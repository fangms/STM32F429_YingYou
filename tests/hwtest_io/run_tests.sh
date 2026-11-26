#!/bin/sh
set -eu
firmware_root=${1:?firmware root required}
output_root=${2:?external output directory required}
test_root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
mkdir -p "$output_root"
for mode in default compensated; do
  compensation_flags=''
  if [ "$mode" = compensated ]; then
    compensation_flags='-DNTC_WATER_COMPENSATION10=12 -DNTC_AMBIENT_COMPENSATION10=-8'
  fi
  cc -std=c11 -DH863_HWTEST=1 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    $compensation_flags "$firmware_root/Core/Src/ntc_temperature.c" \
    -fno-omit-frame-pointer -I "$test_root/hal_stub" -I "$firmware_root/Core/Inc" \
    -I "$firmware_root/Applications/HardwareTest" "$test_root/test_hwtest_io.c" \
    "$firmware_root/Applications/HardwareTest/hwtest_io.c" \
    "$firmware_root/Applications/HardwareTest/hwtest_model.c" \
    -I "$firmware_root/tests/spi_nor" "$firmware_root/tests/spi_nor/nor_model.c" \
    "$firmware_root/Core/Src/spi_nor.c" "$firmware_root/Applications/HardwareTest/hwtest_flash.c" -lm -o "$output_root/test_hwtest_io_$mode"
  "$output_root/test_hwtest_io_$mode"
done
