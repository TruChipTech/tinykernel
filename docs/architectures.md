# Architecture and board notes

Every project listed here is built and run in QEMU 8.2 by `make test`.
**Nothing has been run on physical hardware.**  Board ports follow the
datasheets as far as QEMU models them; clock trees, pin multiplexing and
memory sizes on real boards need checking (see the per-board notes).

Common to all ports: the kernel uses no floating point and does not save FP
state; there is no MMU-based protection or user mode; RAM size is a build
time constant (`MEMSIZE`), not read from firmware tables (x86 excepted).

## arm64 (AArch64) — `arch/arm64`

* Boot: enters at EL1, EL2 or EL3 and drops to EL1h; MMU and caches off.
* Exceptions: one frame layout (x0-x30, ELR, SPSR) pushed on the interrupted
  thread's stack; faults decode ESR/FAR and dump registers.
* Current thread in `TPIDR_EL1`, cpu number from MPIDR.
* SMP: PSCI `CPU_ON` (QEMU virt), or cores parked in `_start` until released
  (Raspberry Pi 3).
* Timer: generic virtual timer, one-shot, tickless.

| Project | Machine | Notes |
|---|---|---|
| `qemu-virt-arm64` | `virt`, cortex-a53, 4 cpus | GICv2, PL011, PSCI power off |
| `rpi3` | `raspi3b`, 4 cpus | BCM2836 local + BCM2835 interrupt controllers, PL011, watchdog power off |

Known issue: with `-machine virt,virtualization=on` PSCI moves to the SMC
conduit, which is not auto-selected; secondary cpus then do not start.

## arm (ARMv7-A) — `arch/arm`

* Runs in SVC mode; every exception switches to the SVC stack (`srsdb` /
  `cps`), so there are no per-mode stacks.  ARM-state kernel, soft-float.
* Current thread in `TPIDRPRW`.  SMP by PSCI or by park/release.
* Timer: generic virtual timer (virt, rpi2) or the Cortex-A9 global timer
  (Zynq, Versatile Express), both one-shot.

| Project | Machine | Notes |
|---|---|---|
| `qemu-virt-arm32` | `virt`, cortex-a15, 4 cpus | |
| `rpi2` | `raspi2b`, 4 cpus | |
| `vexpress-a9` | `vexpress-a9`, 4 cpus | |
| `zybo` | `xilinx-zynq-a9`, 1 cpu | Cadence uart.  The global timer rate is set to QEMU's 100 MHz; real Zynq boards run it at about 333 MHz (`ZYNQ_GTIMER_HZ`).  No power-off device. |

## arm-m (Cortex-M0/M3/M4/M7/M33/M55) — `arch/arm-m`

* Execute in place from flash; `.data` copied to RAM at start.
* Single stack model: privileged thread mode on MSP, handlers run on the
  interrupted thread's stack.  All interrupts share one priority.
* Preemption: the interrupt dispatcher pends PendSV; PendSV returns into a
  thread-mode trampoline that calls `thread_preempt()` and comes back
  through an `svc`, which resumes the originally interrupted frame.  The
  context switch itself is therefore the same plain function as elsewhere.
* Timer: SysTick (TIMER0 on nRF51) as a fixed 1 kHz tick with sub-tick
  interpolation.  **Not tickless.**
* ARMv8-M: MSPLIM is set per thread, so stack overflows fault immediately.
* ARMv6-M: `__atomic_*` helpers implemented by masking interrupts.
* Power off uses semihosting (`ARM_M_SEMIHOSTING=1`, set by the QEMU
  targets).  Set it to 0 for real hardware without a debugger.

| Project | Machine | CPU / RAM | Self test |
|---|---|---|---|
| `mps2-an385` / `-an386` / `-an500` | MPS2 | M3 / M4 / M7 | full |
| `mps2-an505`, `mps3-an547` | MPS2 / MPS3 | M33 / M55 (secure state) | full |
| `lm3s6965evb` | Stellaris | M3, 64 KiB | full |
| `netduinoplus2`, `olimex-stm32-h405` | STM32F405 | M4 | full |
| `netduino2` | STM32F205 | M3 | full |
| `stm32vldiscovery` | STM32F100 | M3, 8 KiB | smoke test |
| `microbit` | nRF51822 | M0, 16 KiB | smoke test |

The shell image is about 19 KiB of flash; on the 8 KiB board roughly 5 KiB
of RAM are in use with the shell running.  STM32 ports do no PLL setup:
`STM32_SYSCLK_HZ` matches what QEMU models, a real board needs clock code.

## riscv (RV32 and RV64) — `arch/riscv`

* One code base; `RISCV_XLEN := 32|64`, `rv{32,64}imac`, integer only.
* `RISCV_MODE := machine` (QEMU `-bios none`) or `supervisor` (on OpenSBI);
  CSR names are mapped so C and assembly are mode agnostic.
* Current thread in `tp`; dense cpu numbers in the scratch CSR, so hart ids
  need not start at 0.
* SMP: M-mode harts race for the boot role, losers wait for an IPI;
  S-mode uses SBI HSM.  IPIs via CLINT or SBI.
* Timer: CLINT `mtimecmp` or SBI `set_timer`, one-shot, tickless.

| Project | Machine | Notes |
|---|---|---|
| `qemu-virt-riscv32`, `qemu-virt-riscv64` | `virt`, 4 harts, M-mode | PLIC, 16550, test-finisher power off |
| `qemu-virt-riscv64-supervisor` | `virt`, 4 harts, S-mode | SBI reset |
| `qemu-virt-riscv32-supervisor` | `virt`, S-mode | needs a 32-bit OpenSBI image (Ubuntu package `opensbi`, or set `RISCV32_OPENSBI=<path>`); skipped by `make test` when none is found |
| `qemu-sifive-u` | `sifive_u`, 5 harts, M-mode | SiFive uart; no power-off device |
| `sifive-e` | `sifive_e`, RV32, 16 KiB RAM, XIP | smoke test |

## x86 (32-bit and 64-bit) — `arch/x86`, `platform/pc`

* Multiboot 1 with the a.out address fields, so QEMU boots the flat
  `tk.bin` for both widths.  The 64-bit build enters long mode itself.
* Identity mapped with page 0 unmapped (null pointer guard) and nothing
  mapped above the top of RAM; MMIO must be mapped with
  `x86_mmu_map_device()`.
* Heap sized from the Multiboot memory map.
* Interrupts: 8259 PICs (vectors 0-15) plus local APIC vectors; no IOAPIC.
* Time: TSC calibrated against the PIT; local APIC timer one-shot
  (tickless).  Falls back to a 1 kHz PIT tick without an APIC.
* Console: COM1, mirrored to VGA text.  No keyboard driver.
* **Uniprocessor only.**

| Project | Machine |
|---|---|
| `pc-x86` | `qemu-system-i386 -machine pc` |
| `pc-x86-64` | `qemu-system-x86_64 -machine pc` |

Caveat (64-bit): the host's libgcc is not built with `-mno-red-zone`.  The
only helper currently linked from it does not use the stack; a future
change that pulls in others should provide its own.

## m68k — `arch/m68k`, `platform/qemu-virt-m68k`

* 68040, soft-float, built with `m68k-elf-` or `m68k-linux-gnu-` gcc
  (`-mcpu=68040 -msoft-float -malign-int`).
* RAM at 0 (128 MiB), image loaded at 0x10000.  There is no MMU setup, so
  page 0 is ordinary RAM and a null pointer dereference does not fault.
* All 256 vectors share one entry that reads the vector number from the
  exception frame.  Traps run on the current thread's stack at interrupt
  level 7, so handlers never nest.
* Interrupts: six Goldfish PICs (`dev/interrupt/goldfish_pic`), PIC *n* on
  CPU level *n*+1; interrupt number = 32 x pic + input.
* Time: Goldfish RTC (`dev/timer/goldfish_rtc`), a 64-bit nanosecond counter
  with a one-shot alarm (tickless).  It follows the host clock; the driver
  never lets time go backwards, but a host clock step forward is visible.
* Console: Goldfish tty.  Reset and power-off through virt-ctrl, which can
  not pass an exit status to QEMU.
* **Uniprocessor only**, no FPU context.

| Project | Machine |
|---|---|
| `qemu-virt-m68k` | `qemu-system-m68k -machine virt -cpu m68040` |

## MIPS — `arch/mips`, `platform/malta`

* MIPS32r2, soft-float, big or little endian from one compiler
  (`mips-elf-` or `mips-linux-gnu-` gcc, `-mno-abicalls -G0`).  The Linux
  toolchain's libgcc can not be linked (PIC, hard-float), so
  `arch/mips/libgcc.c` supplies the 64-bit divide helpers; division by
  zero there returns all-ones instead of trapping.
* Runs in kseg0 at 0x80100000; the vector page is inside the image and
  selected with EBase.  No TLB, kuseg or cache setup.
* Time: CP0 Count/Compare one-shot (tickless), Count extended to 64 bits in
  software.  The Count rate is measured at boot against the i8254 PIT.
* QEMU's MIPS timer can leave Cause.TI set without raising the interrupt
  line when Count is read as Compare expires; `arch/mips/timer.c` detects
  that state and re-arms.  The check is harmless on hardware.
* Interrupts: the i8259 pair on CPU IRQ 2, polled (in the platform).
  Console: `dev/uart/ns16550` at the ISA COM1 address.
* Reboot through the Malta SOFTRES register, power-off through the PIIX4
  power-management block.
* **Uniprocessor only**, no FPU context, and no `arch_backtrace`: a panic
  shows registers but no call trace.

| Project | Machine |
|---|---|
| `qemu-malta` | `qemu-system-mips -machine malta` (24Kf, big endian) |
| `qemu-malta-el` | `qemu-system-mipsel -machine malta` (little endian) |

Both run the kernel test set without the cbuf/bio/fs library tests.

## Not ported

LK's OpenRISC, MicroBlaze and VAX ports have no TinyKernel counterpart.
