#!/bin/sh
set -eu
repo=${1:?repository required}
out=${2:?external output required}
mkdir -p "$out"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I "$repo/Applications/ProductApp" "$repo/tests/tds/test_protocol.c" \
  "$repo/Applications/ProductApp/ba111_protocol.c" -o "$out/test_protocol"
"$out/test_protocol"
for confirmed in 0 1; do
  cc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
    -DAPP_TDS_CHECKSUM_CONFIRMED=$confirmed -I "$repo/tests/tds/hal_stub" -I "$repo/Applications/ProductApp" \
    "$repo/tests/tds/test_uart.c" "$repo/Applications/ProductApp/product_tds.c" \
    "$repo/Applications/ProductApp/ba111_protocol.c" -o "$out/test_uart_$confirmed"
  "$out/test_uart_$confirmed"
done
