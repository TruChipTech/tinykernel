# Porting guide

A port has up to three layers.  Adding a board to an existing SoC family
usually means writing only a `target/`; a new SoC needs a `platform/`; a new
cpu architecture needs an `arch/`.

The arm64 port (`arch/arm64`, `platform/qemu-virt-arm`,
`target/qemu-virt-arm64`) is small and is the recommended example to read
alongside this document.

## 1. Target (board)

`target/<board>/rules.mk`:

```make
LOCAL_DIR := $(GET_LOCAL_DIR)
TARGET := my-board
MODULES += platform/my-soc
MEMSIZE ?= 0x00020000                 # anything the platform leaves open
QEMU := qemu-system-arm               # optional: lets `make run` / `make test` work
QEMU_FLAGS := -machine my-machine
# QEMU_IMAGE := bin                   # give QEMU tk.bin instead of tk.elf
# TEST_MODULES := app/smoketest       # for boards too small for the full test suite
```

and `project/<board>.mk`:

```make
TARGET := my-board
MODULES += app/shell
```

## 2. Platform (SoC / machine)

`platform/<soc>/rules.mk` sets `ARCH`, the memory layout (`MEMBASE`,
`MEMSIZE`, optionally `ROMBASE`/`ROMSIZE` for execute-in-place and
`KERNEL_LOAD_OFFSET`), and pulls in the device drivers it needs from `dev/`.

The platform implements the functions declared in `include/platform.h`:

| Function | Notes |
|---|---|
| `platform_early_init()` | boot cpu, interrupts off, no heap.  Bring up the debug uart (polled output), the interrupt controller and the timer. |
| `platform_init()` | runs in the init thread.  Enable interrupt driven console input, start secondary cpus, register other drivers. |
| `platform_dputc(c)` | polled character output; must work in any context, including panics. |
| `platform_dgetc(&c)` | optional polled input. |
| `platform_halt(action, reason)` | power off / reboot / spin.  For QEMU machines make `HALT_ACTION_SHUTDOWN` end the emulation so test runs terminate. |
| `platform_current_time()` | monotonic nanoseconds since boot.  Must never go backwards, also when read concurrently with the timer interrupt. |
| `platform_timer_set_oneshot(deadline)` | arrange for `tk_timer_tick()` to be called at or shortly after the absolute time `deadline` on the calling cpu.  Firing early is harmless (the kernel re-arms), firing late delays wake-ups. |
| `platform_timer_cancel()` | no tick needed until the next `set_oneshot`. |
| `register_int_handler`, `mask_interrupt`, `unmask_interrupt` | normally provided by the interrupt controller driver. |

Timer hardware that can not do one-shots (for example a fixed SysTick) may
implement the two timer functions as empty and call `tk_timer_tick()` from
every periodic tick instead; the kernel then simply is not tickless.

Console input: the uart driver's receive interrupt calls
`console_rx_push(c)` (`<lib/io.h>`).

`tk_ticks_to_ns()` / `tk_ns_to_ticks()` in `platform.h` convert between a
counter and nanoseconds without intermediate overflow.

The heap defaults to all memory between the end of the image (`_end`) and
`MEMBASE + MEMSIZE`.  Override `platform_heap_region()` (`<lib/heap.h>`) if
that is not right, and call `heap_add_region()` for additional memory.

## 3. Architecture

`arch/<arch>/rules.mk` sets `ARCH`, picks `TOOLCHAIN_PREFIX`, and adds
`ARCH_CFLAGS` / `ARCH_LDFLAGS`.  The kernel does not use floating point; build
with the compiler's "general registers only" or soft-float option so no FP
state needs to be saved.

### Headers

`arch/<arch>/include/arch/arch_thread.h`

```c
struct arch_thread { vaddr_t sp; /* whatever a suspended thread needs */ };
```

`arch/<arch>/include/arch/arch_ops.h` (static inlines or macros)

| | |
|---|---|
| `arch_enable_ints()`, `arch_disable_ints()`, `arch_ints_disabled()` | interrupt mask of the calling cpu |
| `arch_idle()` | wait for an interrupt; called with interrupts enabled |
| `arch_spinloop_pause()` | cpu relax hint |
| `arch_curr_cpu_num()` | 0 on uniprocessor |
| `arch_get_current_thread()`, `arch_set_current_thread(t)` | a global variable on uniprocessor; a per-cpu register (TPIDR_EL1, `tp`, ...) on SMP |
| `ARCH_DEFAULT_STACK_SIZE` | default thread stack size |

### Functions (`include/arch.h`)

* **Start code** (assembly, section `.text.boot`, symbol `_start`): disable
  interrupts, set up a stack, copy `.data` from `__data_lma` if the image
  executes in place, clear `__bss_start..__bss_end`, call `tk_main()`.
* `arch_early_init()`, `arch_init()`.
* `arch_thread_initialize(t)`: build an initial frame on `t->stack` so that
  the first `arch_context_switch()` to `t` "returns" into
  `thread_entry_trampoline()`.
* `arch_context_switch(old, new)`: an ordinary function called with the
  scheduler lock held and interrupts disabled.  Save the callee-saved
  registers on the old stack, store the stack pointer in `old->arch`, load
  the new one, restore, return.  Nothing else is needed because preemption
  also goes through a normal C call (below).
* **Interrupt entry**: save the caller-saved state, then

  ```c
  tk_irq_enter();
  /* dispatch to the handler registered for the pending interrupt */
  if (tk_irq_exit())
      thread_preempt();
  ```

  and restore.  `thread_preempt()` may switch to another thread; the
  interrupted thread's state simply stays on its stack until it is switched
  back.  (On Cortex-M, where handler mode can not be left this way, the
  equivalent is done from PendSV; see [architectures.md](architectures.md).)
* **Faults**: print a register dump and call `panic()`.
* `arch_backtrace(pcs, max)`: optional; a weak default returns nothing.

### SMP (optional)

Set `SMP_MAX_CPUS` > 1 in the target.  Additionally provide:

* a secondary entry path that gives each cpu a stack, performs per-cpu
  interrupt controller and timer setup and calls
  `thread_secondary_cpu_entry()`;
* `arch_mp_send_ipi(mask, ipi)`; the IPI handlers call
  `mp_ipi_reschedule_handler()` / `mp_ipi_halt_handler()`;
* `arch_get_current_thread()` and `arch_curr_cpu_num()` backed by per-cpu
  state.

## Checklist

1. `make <project>` links.
2. `make PROJECT=<project>-test run` prints `TK-TESTS: PASS`; run it several
   times, timing bugs do not always show on the first run.
3. In the interactive build, typed characters are echoed (receive interrupt
   works) and `crash fault` prints a register dump.
4. Add the board to the table in the README.
