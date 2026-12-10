# TinyKernel and LK

TinyKernel is modelled on [LK](https://github.com/littlekernel/lk): the same
layering (project / target / platform / arch / kernel / lib / dev / app), a
similar thread and synchronisation API, link-time registration of apps, shell
commands and init hooks, and the same habit of testing in QEMU.  It is an
independent implementation, not a fork; no LK source code is included.

This page states plainly where TinyKernel differs, and where LK offers more.
The LK statements refer to its `master` branch as of December 2026.

## What TinyKernel does differently

| Area | LK | TinyKernel |
|---|---|---|
| Kernel time | `lk_time_t`: 32-bit milliseconds, wraps after 49.7 days (a 64-bit `lk_bigtime_t` exists beside it) | one type, 64-bit nanoseconds; every timeout and timer has sub-millisecond resolution and does not wrap |
| Mutex | no priority inheritance | priority inheritance, transitive, un-boosted correctly when a waiter times out; direct hand-off to the most important waiter |
| Wait queues | FIFO | priority ordered, FIFO among equals, re-sorted when a waiting thread's priority changes |
| Rescheduling from interrupts | handlers return `INT_RESCHEDULE` / `INT_NO_RESCHEDULE`, wake-up calls take a `reschedule` flag that must be `false` in interrupt context | no flag and no return value: wake-ups can be called anywhere, the switch is deferred automatically to interrupt exit or to the point where interrupts are re-enabled |
| Thread sleep and blocking timeouts | implemented with kernel timers whose callbacks take the thread lock | a deadline queue inside the scheduler under the scheduler lock, so wake-up and timeout of one thread are serialized by construction |
| Idle | periodic tick unless the platform implements dynamic timers | tickless idle on every platform with a one-shot timer |
| Stack overflow | bounds check and high-water marks are debug options | a canary at the bottom of every stack is checked at every context switch in all builds; high-water marks with `DEBUG >= 1` |
| Heap misuse | depends on the selected heap implementation | every `free()` checks for double free, foreign pointers and an overwritten neighbouring header |
| Synchronisation objects | mutex, semaphore, event, port | mutex, semaphore, event, **condition variable**, **message queue** |
| Misuse diagnostics | asserts | recursive mutex acquire, releasing a mutex you do not own, exiting while holding a mutex, blocking in an interrupt handler or in the idle thread each panic with a specific message naming the thread |
| Build | recursive module system with per-module flags | one small engine (`build/engine.mk`), one generic linker script for all architectures, `-test` variant of every project generated automatically |
| Self test | per-project test apps, scripts per architecture | one `make test` builds and runs the unit tests of every project in QEMU and reports a pass/fail table |

## What LK has that TinyKernel does not

TinyKernel is much smaller and younger.  LK is the better choice when you
need any of the following:

* **Virtual memory**: kernel address spaces, an MMU-backed VM, user-space
  support.  TinyKernel runs entirely in physical (or identity mapped)
  memory with no memory protection.
* **Floating point / SIMD in threads**: TinyKernel is built without FP
  instructions and does not save FP state on context switch.
* **Networking**: LK's `minip` TCP/IP stack and network drivers.
* **Storage and file systems**: FAT, ext2, SPIFS, block cache, partition
  tables, virtio-blk.  TinyKernel has a VFS, a RAM file system and a RAM
  block device only.
* **Device support**: virtio (block, net, gpu), PCI, USB device stacks,
  displays and graphics, GPIO/I2C/SPI frameworks, device tree parsing.
* **Boards**: LK supports many physical boards (STM32 F0/F1/F2/F4/F7/H5
  families, nRF52, LPC, RP2040/RP2350, Zynq, Amlogic, MediaTek, several
  RISC-V SoCs, ...).  TinyKernel supports the machines listed in the README,
  each of which is verified in QEMU; real hardware has not been tested.
* **Languages**: C++ and Rust support.
* **Maturity**: LK has been used in shipping products for years.

## Feature parity overview

| | LK | TinyKernel |
|---|---|---|
| Preemptive priority scheduler, 32 levels, round robin | yes | yes |
| SMP | arm, arm64, riscv, x86 | arm, arm64, riscv |
| Architectures | arm, arm-m, arm64, riscv, x86, m68k, mips, or1k, microblaze, vax | arm, arm-m, arm64, riscv, x86, m68k, mips |
| Threads, mutexes, semaphores, events, timers | yes | yes |
| Ports (named message channels) | yes | no (message queues instead) |
| Shell with link-time registered commands | yes | yes |
| Apps and init hooks via linker sections | yes | yes |
| Unit test framework | yes | yes |
| libc subset, printf | yes (with optional float) | yes (no float) |
| Heap | miniheap / cmpctmalloc / dlmalloc | one boundary-tag allocator |
| Circular buffers, block I/O layer | yes | yes |
| VFS + memfs | yes | yes |
