# BBC micro:bit (Cortex-M0, 16 KiB RAM): shell, and the smoke test as self test
TARGET := microbit
MODULES += app/shell
# the full unit test suite does not fit in 16 KiB
TEST_MODULES := app/smoketest
