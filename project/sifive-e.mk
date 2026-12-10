# SiFive Freedom E310 / HiFive1 (QEMU sifive_e): RV32, XIP from flash, 16 KiB RAM
TARGET := sifive-e
MODULES += app/shell
# too small for the full unit test suite
TEST_MODULES := app/smoketest
