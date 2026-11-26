#!/bin/sh
set -eu
repo=${1:?repository required}
out=${2:?external output required}
mkdir -p "$out"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I "$repo/tests/voice/hal_stub" -I "$repo/Applications/ProductApp" \
  "$repo/tests/voice/test_voice.c" "$repo/Applications/ProductApp/product_voice.c" -o "$out/test_voice"
"$out/test_voice"
python3 "$repo/tests/voice/check_startup.py" "$repo" "$out"
