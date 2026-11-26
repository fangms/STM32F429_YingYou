#!/bin/sh
set -eu
repo_root=${1:?repository required}
out=${2:?external output required}
mkdir -p "$out"
python3 "$repo_root/tests/ntc/check_reference.py" "$repo_root/tests/ntc/reference.csv" "$out/expected.csv"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
  -fno-omit-frame-pointer -I "$repo_root/Core/Inc" \
  "$repo_root/tests/ntc/test_ntc.c" "$repo_root/Core/Src/ntc_temperature.c" -o "$out/test_ntc"
"$out/test_ntc" "$out/expected.csv"
