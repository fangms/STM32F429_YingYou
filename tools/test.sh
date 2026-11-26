#!/bin/sh
set -eu
repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
output_root=$(realpath -m -- "${1:?an external output directory is required}")
case "$output_root/" in
  "$repo_root/"*) echo "Test output must be outside the repository" >&2; exit 2 ;;
esac
sh "$repo_root/tests/display/run_tests.sh" "$repo_root" "$output_root/display"
sh "$repo_root/tests/spi_nor/run_tests.sh" "$repo_root" "$output_root/spi_nor"
sh "$repo_root/tests/external_loader/run_tests.sh" "$repo_root" "$output_root/external_loader"
sh "$repo_root/tests/sdram/run_tests.sh" "$repo_root" "$output_root/sdram"
sh "$repo_root/tests/board_test/run_tests.sh" "$repo_root" "$output_root/board_test"
sh "$repo_root/tests/hwtest_io/run_tests.sh" "$repo_root" "$output_root/hwtest_io"
python3 "$repo_root/tests/hwtest_app/check_startup.py" "$repo_root" "$output_root/hwtest_app"
sh "$repo_root/tests/product_app/run_tests.sh" "$repo_root" "$output_root/product_app"
sh "$repo_root/tests/ntc/run_tests.sh" "$repo_root" "$output_root/ntc"
sh "$repo_root/tests/h863/run_tests.sh" "$repo_root" "$output_root/h863"
sh "$repo_root/tests/tds/run_tests.sh" "$repo_root" "$output_root/tds"
sh "$repo_root/tests/voice/run_tests.sh" "$repo_root" "$output_root/voice"
