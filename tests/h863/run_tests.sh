#!/bin/sh
set -eu
repo=${1:?repository required}
out=${2:?external output required}
mkdir -p "$out"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
 -I "$repo/Applications/ProductApp" -I "$repo/Core/Inc" \
 "$repo/tests/h863/test_protocol.c" "$repo/Applications/ProductApp/h863_protocol.c" \
 "$repo/Applications/ProductApp/product_h863_model.c" "$repo/Applications/ProductApp/product_control.c" "$repo/Applications/ProductApp/product_antifreeze.c" \
 "$repo/Core/Src/ntc_temperature.c" -o "$out/test_h863"
"$out/test_h863"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
 -I "$repo/tests/h863/hal_stub" -I "$repo/Applications/ProductApp" \
 "$repo/tests/h863/test_uart.c" "$repo/Applications/ProductApp/h863_uart.c" -o "$out/test_uart"
"$out/test_uart"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
 -I "$repo/tests/h863/hal_stub" -I "$repo/Applications/ProductApp" -I "$repo/Core/Inc" \
 "$repo/tests/h863/test_service.c" "$repo/Applications/ProductApp/product_h863.c" \
 "$repo/Applications/ProductApp/product_h863_model.c" "$repo/Applications/ProductApp/h863_protocol.c" \
 "$repo/Applications/ProductApp/product_control.c" "$repo/Applications/ProductApp/product_antifreeze.c" "$repo/Core/Src/ntc_temperature.c" -o "$out/test_service"
"$out/test_service"
