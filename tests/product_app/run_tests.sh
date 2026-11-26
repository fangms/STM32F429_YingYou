#!/bin/sh
set -eu
repo_root=${1:?repository required}
out=${2:?external output required}
mkdir -p "$out"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I "$repo_root/Applications/ProductApp" -I "$repo_root/Core/Inc" \
  "$repo_root/tests/product_app/test_antifreeze.c" "$repo_root/Applications/ProductApp/product_antifreeze.c" \
  "$repo_root/Applications/ProductApp/product_control.c" "$repo_root/Applications/ProductApp/product_h863_model.c" \
  "$repo_root/Applications/ProductApp/h863_protocol.c" "$repo_root/Core/Src/ntc_temperature.c" -o "$out/test_antifreeze"
"$out/test_antifreeze"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I "$repo_root/Applications/ProductApp" "$repo_root/tests/product_app/test_screen_policy.c" \
  "$repo_root/Applications/ProductApp/product_screen_policy.c" -o "$out/test_screen_policy"
"$out/test_screen_policy"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -DH863_APP=1 -DH863_UI_LAYOUT_CHECK=1 -fsanitize=address,undefined \
  "$repo_root/Core/Src/ntc_temperature.c" \
  -fno-omit-frame-pointer -I "$repo_root/Applications/ProductApp" -I "$repo_root/Core/Inc" \
  "$repo_root/tests/product_app/test_product.c" \
  "$repo_root/Applications/ProductApp/product_control.c" "$repo_root/Applications/ProductApp/product_antifreeze.c" \
  "$repo_root/Applications/ProductApp/product_record.c" \
  "$repo_root/Applications/ProductApp/product_graphics.c" \
  "$repo_root/Applications/ProductApp/product_ui.c" "$repo_root/Core/Src/ui_text.c" \
  -lm -o "$out/test_product"
cd "$out"
"$out/test_product"
python3 "$repo_root/tests/product_app/check_keys.py" "$repo_root" "$out/keys"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I "$repo_root/tests/product_app/store_stub" -I "$repo_root/tests/spi_nor" -I "$repo_root/Applications/ProductApp" -I "$repo_root/Core/Inc" \
  "$repo_root/tests/product_app/test_store.c" "$repo_root/Applications/ProductApp/product_store.c" \
  "$repo_root/Applications/ProductApp/product_nv.c" "$repo_root/Core/Src/flash_layout.c" \
  "$repo_root/Core/Src/spi_nor.c" "$repo_root/tests/spi_nor/nor_model.c" \
  "$repo_root/Applications/ProductApp/product_record.c" "$repo_root/Applications/ProductApp/product_control.c" "$repo_root/Applications/ProductApp/product_antifreeze.c" \
  "$repo_root/Core/Src/ntc_temperature.c" -o "$out/test_store"
"$out/test_store"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -Wno-clobbered -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I "$repo_root/tests/spi_nor" -I "$repo_root/Applications/ProductApp" -I "$repo_root/Core/Inc" \
  "$repo_root/tests/product_app/test_nv.c" "$repo_root/Applications/ProductApp/product_nv.c" \
  "$repo_root/Applications/ProductApp/product_record.c" "$repo_root/Applications/ProductApp/product_control.c" "$repo_root/Applications/ProductApp/product_antifreeze.c" \
  "$repo_root/Core/Src/ntc_temperature.c" "$repo_root/Core/Src/flash_layout.c" \
  "$repo_root/Core/Src/spi_nor.c" "$repo_root/tests/spi_nor/nor_model.c" -o "$out/test_nv"
"$out/test_nv" > "$out/nv.log"
cat "$out/nv.log"
python3 - "$out/nv.log" <<'PY'
import pathlib,struct,sys,zlib
parts=[(0,0x10000),(0x10000,0x10000),(0x20000,0x20000),(0x40000,0x40000),(0x80000,0x80000),(0x100000,0x100000),(0x200000,0x100000),(0x300000,0x100000),(0x400000,0x400000),(0x800000,0x400000),(0xC00000,0x200000),(0xE00000,0x200000)]
crc=zlib.crc32(b''.join(struct.pack('<II',*p) for p in parts))
assert f'LAYOUT_CRC={crc:08X}' in pathlib.Path(sys.argv[1]).read_text()
print('PASS partition CRC: independent Python zlib oracle, 16 MiB/12 partitions')
PY
for mode in default compensated; do
  compensation_flags=''
  if [ "$mode" = compensated ]; then
    compensation_flags='-DNTC_WATER_COMPENSATION10=12 -DNTC_AMBIENT_COMPENSATION10=-8'
  fi
  cc -std=c11 -O1 -g -Wall -Wextra -Werror -DH863_APP=1 -fsanitize=address,undefined \
    $compensation_flags "$repo_root/Core/Src/ntc_temperature.c" \
    -fno-omit-frame-pointer -I "$repo_root/tests/product_app/hal_stub" \
    -I "$repo_root/Applications/ProductApp" -I "$repo_root/Core/Inc" \
    "$repo_root/tests/product_app/test_io.c" "$repo_root/Applications/ProductApp/product_io.c" \
    "$repo_root/Applications/ProductApp/product_control.c" "$repo_root/Applications/ProductApp/product_antifreeze.c" -lm -o "$out/test_product_io_$mode"
  "$out/test_product_io_$mode"
done
cc -std=c11 -O1 -g -Wall -Wextra -Werror -DH863_APP=1 -fsanitize=address,undefined \
  -fno-omit-frame-pointer -I "$repo_root/tests/product_display/hal_stub" \
  -I "$repo_root/tests/display/hal_stub" -I "$repo_root/Applications/ProductApp" -I "$repo_root/Core/Inc" \
  "$repo_root/tests/product_display/test_recovery.c" "$repo_root/Applications/ProductApp/product_display.c" \
  "$repo_root/Applications/ProductApp/product_control.c" "$repo_root/Applications/ProductApp/product_antifreeze.c" "$repo_root/Core/Src/ntc_temperature.c" \
  "$repo_root/Applications/ProductApp/product_screen_policy.c" -o "$out/test_display_recovery"
"$out/test_display_recovery"
