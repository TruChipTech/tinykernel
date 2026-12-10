# STM32VLDISCOVERY (Cortex-M3, 8 KiB RAM): shell, and the smoke test as self test
TARGET := stm32vldiscovery
MODULES += app/shell
# the full unit test suite does not fit in 8 KiB
TEST_MODULES := app/smoketest
