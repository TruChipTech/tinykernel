# Kernel design and API

This document describes how the TinyKernel core works and how to use it.
Everything here is architecture independent; the per-architecture parts are
covered in [architectures.md](architectures.md) and [porting.md](porting.md).

## Boot sequence

```
arch start code (assembly)          set up a stack, copy .data (XIP), clear .bss
  tk_main()                         kernel/main.c
    thread_init_early()             the boot context becomes thread "idle 0"
    arch_early_init()
    platform_early_init()           uart, interrupt controller, timer
    init hooks < TK_INIT_LEVEL_HEAP
    heap_init()
    timer_init()
    create + resume thread "init"
    thread_become_idle()            scheduler starts; boot context is now the idle thread
  init thread: bootstrap2()
    arch_init()
    platform_init()                 interrupt driven console, secondary cpus, ...
    init hooks (level ordered)
    apps_init()                     every APP_START() app gets its own thread
```

Code can hook into the sequence without editing it:

```c
#include <tk/init.h>
static void my_init(uint level) { ... }
TK_INIT_HOOK(my_driver, my_init, TK_INIT_LEVEL_PLATFORM);
```

Applications are registered the same way and started automatically:

```c
#include <tk/app.h>
static void blink_entry(const struct app_descriptor *app, void *args) {
    for (;;) { toggle_led(); thread_sleep_ms(500); }
}
APP_START(blink)
    .entry = blink_entry,
APP_END
```

## Time

`tk_time_t` is an unsigned 64-bit count of **nanoseconds since boot**.
`current_time()` returns it; `TK_USEC()`, `TK_MSEC()`, `TK_SEC()` build
durations and `INFINITE_TIME` means "no timeout".  All blocking calls take a
relative timeout in this unit; `0` means "do not block".

## Threads

```c
#include <kernel/thread.h>

thread_t *t = thread_create("worker", worker_fn, arg, DEFAULT_PRIORITY, 0 /* default stack */);
thread_resume(t);                       /* threads are created suspended */
int ret;
thread_join(t, &ret, INFINITE_TIME);    /* or thread_detach(t) */
```

| Call | Purpose |
|---|---|
| `thread_create(name, entry, arg, priority, stack_size)` | allocate a thread and its stack from the heap |
| `thread_create_etc(t, name, entry, arg, priority, stack, stack_size)` | same, with caller supplied `thread_t` and/or stack (no heap needed) |
| `thread_resume(t)` | start a suspended thread |
| `thread_exit(ret)` | end the calling thread (returning from the entry function does the same) |
| `thread_join(t, &ret, timeout)` | wait for a thread and free it |
| `thread_detach(t)` / `thread_detach_and_resume(t)` | let the thread clean up after itself |
| `thread_sleep(ns)` / `thread_sleep_ms(ms)` | sleep |
| `thread_yield()` | let other threads of the same priority run |
| `thread_set_priority(t, prio)` | change the base priority |
| `thread_set_pinned_cpu(t, cpu)` | restrict a thread to one cpu (`-1` = any) |
| `get_current_thread()` | the calling thread |
| `tls_get(i)` / `tls_set(i, v)` | per-thread storage slots |

### Scheduling

* 32 priorities; `0` is reserved for the idle threads, `31` is the highest.
  The highest priority runnable thread always runs.
* Threads of equal priority are time sliced round-robin
  (`THREAD_QUANTUM_NS`, 10 ms by default).
* A thread that is preempted by a more important one keeps its place at the
  head of its queue; a thread whose time slice ran out goes to the tail.
* The kernel is **tickless when idle**: an idle cpu programs its timer for
  the next real deadline and sleeps (on platforms with a one-shot timer).
* SMP: one set of run queues shared by all cpus, guarded by the scheduler
  lock.  A woken thread is offered to an idle cpu first, then to the cpu
  running the least important thread, by inter-processor interrupt.

### Rescheduling from interrupts

Every wake-up primitive (`event_signal`, `sem_post`, `msgq_send` with a zero
timeout, timer callbacks, ...) may be called from interrupt context, and none
of them takes a "reschedule" flag.  A wake-up that should preempt the
running thread sets a per-cpu flag; the switch happens when the interrupt
returns, or when the code that had interrupts disabled re-enables them
(`spin_unlock_irqrestore()` checks the flag).  Interrupt handlers therefore
have no return value to get wrong.

### Stack overflow detection

Each stack has a canary word at its lowest address which is verified at every
context switch; a corrupted canary panics naming the thread.  With
`DEBUG >= 1` stacks are filled with a pattern at creation so the `threads`
command can report the high-water mark of every stack.

## Synchronisation

All blocking objects are built on one primitive, the **priority ordered wait
queue**: when several threads wait for the same object, the most important
one is woken first (FIFO among equals).

### Mutex — `<kernel/mutex.h>`

```c
static mutex_t lock = MUTEX_INITIAL_VALUE(lock);
mutex_acquire(&lock);                       /* or mutex_acquire_timeout(&lock, TK_MSEC(10)) */
...
mutex_release(&lock);
```

* **Priority inheritance.**  While a thread waits for a mutex, the holder
  runs at least at the waiter's priority, transitively along chains of
  mutexes.  The boost ends when the mutex is released or the wait times out.
* Ownership is handed directly to the most important waiter on release.
* Misuse is caught: acquiring a mutex twice, releasing one you do not own
  and exiting a thread that still holds one all panic with the thread name.
* Not usable from interrupt context (blocking there panics).

### Semaphore — `<kernel/semaphore.h>`

`sem_init`, `sem_post` (interrupt safe), `sem_wait`, `sem_trywait`,
`sem_timedwait`.

### Event — `<kernel/event.h>`

A binary signal.  With `EVENT_FLAG_AUTOUNSIGNAL` each `event_signal()` wakes
exactly one waiter (or is remembered once if nobody waits); without it the
event stays signaled and wakes everybody until `event_unsignal()`.

### Condition variable — `<kernel/condvar.h>`

`cond_wait(cv, mutex)`, `cond_wait_timeout`, `cond_signal`, `cond_broadcast`
with the usual semantics: the mutex is released and the thread blocked
atomically, and the mutex is held again on return.

### Message queue — `<kernel/msgqueue.h>`

A bounded queue of fixed size messages with blocking, timed and non-blocking
`msgq_send` / `msgq_recv`.  With a zero timeout both may be used from
interrupt handlers.

### Spinlocks — `<kernel/spinlock.h>`

`spin_lock_irqsave(&lock, state)` / `spin_unlock_irqrestore(&lock, state)`.
On uniprocessor builds they only mask interrupts.

## Timers — `<kernel/timer.h>`

```c
static timer_t timer = TIMER_INITIAL_VALUE(timer);
static void on_timeout(timer_t *t, tk_time_t now, void *arg) { event_signal(arg); }

timer_set_oneshot(&timer, TK_MSEC(250), on_timeout, &my_event);
timer_set_periodic(&timer, TK_MSEC(10), on_tick, NULL);
timer_cancel(&timer);
```

Callbacks run in interrupt context with no locks held, so they may wake
threads and set or cancel timers, including the one that is firing.
`timer_cancel()` guarantees that the callback is not running on another cpu
when it returns, so the timer's memory may then be released.

Thread sleeps and blocking timeouts do not use these timers: they live in a
deadline queue inside the scheduler, under the scheduler lock, so a timeout
and a wake-up for the same thread can not race.

## Interrupts — `<platform.h>`

```c
static void my_irq(void *arg) { ... }
register_int_handler(vector, my_irq, arg);
unmask_interrupt(vector);
```

Handlers run with interrupts disabled on the stack of the interrupted thread.

## Heap — `<stdlib.h>`, `<lib/heap.h>`

`malloc`, `calloc`, `realloc`, `memalign`, `free`.  A boundary tag allocator
with segregated free lists (two words of overhead per allocation, immediate
coalescing).  `free()` validates what it is given and panics on double
frees, invalid pointers and overwritten chunk headers.  `heap_validate()`
walks the whole heap; the `heap` shell command prints statistics.  The heap
is guarded by a priority inheriting mutex and must not be used from
interrupt handlers.

## Console and shell

`printf` and friends write to the platform's debug uart; output from
different threads and cpus does not interleave within one call.  Input is
interrupt driven.  With `app/shell` in the project an interactive shell runs
on the console:

```
] help
] threads
] heap
] test thread          (only when lib/unittest is in the build)
```

Add commands from any file:

```c
#include <tk/console_cmd.h>
static int cmd_hello(int argc, char **argv) { printf("hello\n"); return 0; }
STATIC_COMMAND("hello", "say hello", cmd_hello)
```

## Optional libraries

| Module | Provides |
|---|---|
| `lib/cbuf` | interrupt safe circular byte buffer with blocking reads |
| `lib/bio` | block device registry, byte and block I/O, RAM disk (`create_membdev`) |
| `lib/fs` | virtual file system with mount points, plus `memfs`; shell commands `ls cat write mkdir rm mount umount` |
| `lib/unittest` | the unit test framework and `test` command |
| `lib/console` | the shell |

## Debugging aids

* `panic()` prints the cpu, thread and a call trace (where the architecture
  supports frame pointer walking), stops the other cpus and halts.
* Faults print a register dump first.
* `ASSERT()` is always compiled in; `DEBUG_ASSERT()` only with `DEBUG=2`.
* `make PROJECT=<p> debug` starts QEMU waiting for gdb on port 1234; load
  `out/<p>/tk.elf` for symbols.
