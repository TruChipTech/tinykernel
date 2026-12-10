# TinyKernel

A small, portable, preemptive real-time kernel for embedded systems, in the
spirit of [LK (Little Kernel)](https://github.com/littlekernel/lk): the same
project / target / platform / arch layering and a similar API, written from
scratch, with a number of design changes (64-bit nanosecond time, priority
inheritance, interrupt-safe wake-ups without reschedule flags, always-on
stack and heap checks).

It runs on seven architecture families and 28 machine configurations, from an
8 KiB Cortex-M3 to 4-core AArch64, and every one of them is exercised by an
on-target unit test suite under QEMU.

> **Status.**  All testing so far is in QEMU 8.2.  Nothing has been run on
> physical boards.  TinyKernel is considerably smaller than LK and lacks
> several of its subsystems; see [docs/lk-comparison.md](docs/lk-comparison.md).

## Quick start

```sh
# Ubuntu 24.04
sudo apt install make python3 gcc gcc-multilib gcc-aarch64-linux-gnu \
     gcc-arm-none-eabi gcc-riscv64-unknown-elf \
     gcc-m68k-linux-gnu gcc-mips-linux-gnu \
     qemu-system-arm qemu-system-misc qemu-system-mips qemu-system-x86 opensbi

make list                               # all projects
make PROJECT=qemu-virt-arm64 run        # boot to a shell (ctrl-a x quits)
make PROJECT=qemu-virt-arm64-test run   # run the unit tests on the target
make test                               # build + test every project in QEMU
```

```
welcome to TinyKernel 1.0  (qemu-virt-arm64 on qemu-virt-arm/arm64, 4 cpus max)

heap: 129974 KiB at 0x401125f0
cpu 1 online
cpu 2 online
cpu 3 online
entering the TinyKernel shell, type 'help' for a list of commands
] threads
name               stat pri bas  cpu pin  stack used/sz     cpu ms  ptr
idle 0             rdy    0   0   -1   0       0/0            1433  0x40111940
idle 1             run    0   0    1   1       0/0            1443  0x40111a78
...
shell              run   16  16    0  -1    1184/8192           16  0x40114740
```

## Features

**Kernel**
- Preemptive, priority based scheduler: 32 levels, round-robin time slicing
- SMP on arm64, arm and riscv (shared run queues, cpu pinning, IPIs)
- Tickless idle wherever the timer can do one-shots
- 64-bit nanosecond time base
- Mutexes with transitive priority inheritance; semaphores, events,
  condition variables, message queues; priority ordered wait queues
- Kernel timers (one-shot, periodic) with SMP-safe cancel
- Wake-ups callable from interrupt handlers with no reschedule bookkeeping
- Stack canary checked at every context switch; stack high-water marks
- Heap with double-free / bad-pointer / overrun detection
- Panic with register dump and call trace

**Libraries and apps**
- libc subset (`printf` family, string, stdlib, ctype)
- Interactive shell with history; commands registered at link time
- Unit test framework and on-target test suite
- Circular buffers, block device layer with RAM disk, VFS with `memfs`
- Init hooks and auto-started apps registered at link time

## Supported machines

All of these pass `make test`.  "Full" is the complete unit test suite
(34-39 tests depending on configuration); "smoke" is the reduced test for
boards with only a few KiB of RAM.

| Architecture | Project | QEMU machine | CPUs | Test |
|---|---|---|---|---|
| arm64 | `qemu-virt-arm64` | virt (cortex-a53) | 4 | full |
| arm64 | `rpi3` | raspi3b | 4 | full |
| arm (v7-A) | `qemu-virt-arm32` | virt (cortex-a15) | 4 | full |
| arm (v7-A) | `rpi2` | raspi2b | 4 | full |
| arm (v7-A) | `vexpress-a9` | vexpress-a9 | 4 | full |
| arm (v7-A) | `zybo` | xilinx-zynq-a9 | 1 | full |
| arm-m | `mps2-an385`, `mps2-an386`, `mps2-an500` | MPS2 (M3, M4, M7) | 1 | full |
| arm-m | `mps2-an505`, `mps3-an547` | MPS2/MPS3 (M33, M55) | 1 | full |
| arm-m | `lm3s6965evb` | Stellaris LM3S6965 | 1 | full |
| arm-m | `netduinoplus2`, `olimex-stm32-h405` | STM32F405 | 1 | full |
| arm-m | `netduino2` | STM32F205 | 1 | full |
| arm-m | `stm32vldiscovery` | STM32F100 (8 KiB RAM) | 1 | smoke |
| arm-m | `microbit` | nRF51 (M0, 16 KiB RAM) | 1 | smoke |
| riscv | `qemu-virt-riscv32`, `qemu-virt-riscv64` | virt, machine mode | 4 | full |
| riscv | `qemu-virt-riscv64-supervisor` | virt on OpenSBI | 4 | full |
| riscv | `qemu-virt-riscv32-supervisor` | virt on OpenSBI | 4 | full ¹ |
| riscv | `qemu-sifive-u` | sifive_u | 5 | full |
| riscv | `sifive-e` | sifive_e (16 KiB RAM, XIP) | 1 | smoke |
| x86 | `pc-x86` | pc (i686) | 1 | full |
| x86 | `pc-x86-64` | pc (x86-64) | 1 | full |
| m68k | `qemu-virt-m68k` | virt (68040) | 1 | full |
| mips | `qemu-malta`, `qemu-malta-el` | Malta (MIPS32r2, big / little endian) | 1 | full |

¹ Needs a 32-bit OpenSBI firmware image.  Ubuntu's `opensbi` package provides
one; elsewhere set `RISCV32_OPENSBI=<path>`.  Without it the project builds
but `make test` skips it.

**Not supported:** SMP on x86, m68k and MIPS; LK's other architectures
(OpenRISC, MicroBlaze, VAX), and LK's many
physical-board targets beyond those above.  Details and per-port caveats are
in [docs/architectures.md](docs/architectures.md).

## Source layout

```
arch/        cpu architectures: arm, arm64, arm-m, riscv, x86
platform/    SoCs and machines
target/      boards
project/     buildable configurations
kernel/      scheduler, threads, synchronisation, timers
lib/         libc, heap, console, unittest, cbuf, bio, fs
dev/         device drivers (uarts, interrupt controllers, timers, power)
app/         shell, tests, smoketest
build/       build engine and the generic linker script
scripts/     run-tests.py
docs/        documentation
```

## Documentation

| | |
|---|---|
| [docs/kernel.md](docs/kernel.md) | kernel design and API reference |
| [docs/build-system.md](docs/build-system.md) | projects, modules, options |
| [docs/testing.md](docs/testing.md) | running and writing tests |
| [docs/porting.md](docs/porting.md) | adding a board, platform or architecture |
| [docs/architectures.md](docs/architectures.md) | notes and known issues per port |
| [docs/lk-comparison.md](docs/lk-comparison.md) | differences from LK, in both directions |

## License

MIT, see [LICENSE](LICENSE).
