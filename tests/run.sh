
#!/bin/sh
# Host tests for the pure logic. No HAL, no toolchain, no device.
set -eu
cd "$(dirname "$0")/.."
mkdir -p tests/.build
cc -std=c11 -Wall -Wextra -Werror -Ihelpers \
    tests/test_nyx_logic.c helpers/nyx_logic.c -o tests/.build/test_nyx_logic
tests/.build/test_nyx_logic
