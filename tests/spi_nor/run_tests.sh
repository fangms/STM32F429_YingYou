#!/bin/sh
set -eu
root=${1:?firmware root required}
output=${2:?external output required}
mkdir -p "$output"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I "$root/Core/Inc" -I "$root/Applications/HardwareTest" -I "$root/tests/spi_nor" \
  "$root/tests/spi_nor/test_spi_nor.c" "$root/tests/spi_nor/nor_model.c" \
  "$root/Core/Src/spi_nor.c" "$root/Applications/HardwareTest/hwtest_flash.c" -o "$output/test_spi_nor"
"$output/test_spi_nor"
