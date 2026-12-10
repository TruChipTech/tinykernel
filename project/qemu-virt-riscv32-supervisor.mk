# RV32 on the QEMU "virt" machine, supervisor mode on top of OpenSBI, SMP
TARGET := qemu-virt-riscv32
RISCV_MODE := supervisor
MODULES += app/shell
