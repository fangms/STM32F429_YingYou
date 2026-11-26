#!/bin/sh
set -eu
repo=${1:?repository};out=${2:?external output};mkdir -p "$out"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I "$repo/ExternalLoader/EKO10_SPI2_W25Q128" -I "$repo/Core/Inc" -I "$repo/tests/spi_nor" \
  "$repo/tests/external_loader/test_loader.c" "$repo/ExternalLoader/EKO10_SPI2_W25Q128/loader.c" \
  "$repo/Core/Src/spi_nor.c" "$repo/tests/spi_nor/nor_model.c" -o "$out/test_loader"
"$out/test_loader"
