# RV64 on the QEMU "virt" machine, supervisor mode on top of OpenSBI, SMP
TARGET := qemu-virt-riscv64
RISCV_MODE := supervisor
MODULES += app/shell
