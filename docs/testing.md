# Testing

TinyKernel tests itself on the target.  The same kernel image that would run
on a board runs its unit tests inside QEMU and reports a verdict over the
serial console.

## Running

```
make test                                   # every project with a QEMU machine
python3 scripts/run-tests.py qemu-virt-arm64 pc-x86-64
python3 scripts/run-tests.py -j 4 --timeout 180
make PROJECT=qemu-virt-arm64-test run       # watch one run
```

`scripts/run-tests.py` builds `<project>-test`, boots it with the QEMU
command recorded in `out/<project>-test/qemu.cmd`, and waits for one of

```
TK-TESTS: PASS
TK-TESTS: FAIL
*** PANIC ***
```

or a timeout.  Serial logs are kept in `out/test-logs/<project>.log` and the
script's exit status is non-zero if anything failed, so it can be used
directly in CI.  The kernel powers the machine off after the verdict where
the platform can, which makes QEMU exit by itself.

From the interactive shell the same tests are available as `test`,
`test <suite>` and `test list`.

## What is covered

| Suite | Checks |
|---|---|
| `libc` | string and memory functions at every alignment, `printf` formatting, number parsing, sorting, 64-bit arithmetic helpers |
| `util` | intrusive lists |
| `heap` | allocation, alignment, reuse, a randomized stress run with content verification, full coalescing, consistency walk |
| `thread` | create/join/detach, static threads, join timeouts, sleep accuracy and monotonic time, strict priority ordering, round-robin time slicing under load, yield |
| `mutex` | mutual exclusion under contention, timeouts, priority inheritance (boost, un-boost on timeout, hand-off) |
| `semaphore`, `event`, `condvar`, `msgqueue` | blocking, timeouts, wake-one vs wake-all, destruction while waited on, producer/consumer |
| `timer` | one-shot accuracy, periodic timers, cancel, deadline ordering, re-arming from the callback, waking threads from interrupt context |
| `smp` | cpu pinning, spinlock contention, load spreading over all cpus |
| `cbuf`, `bio`, `fs` | when those libraries are in the project |

Boards with only a few kilobytes of RAM run `app/smoketest` instead: threads,
preemption, mutex, semaphore, sleep, timers and the heap in a few hundred
bytes of static memory.

## Writing a test

```c
#include <lib/unittest.h>

TEST(mydriver, loopback) {
    ASSERT_EQ(mydriver_open(), NO_ERROR);     /* ASSERT_* leaves the test on failure */
    EXPECT_EQ(mydriver_xfer(0x55), 0x55);     /* EXPECT_* records it and continues */
    EXPECT_TRUE(mydriver_idle());
}
```

Put the file in any module that is part of the build; tests register
themselves through a linker section.  Guard test code in libraries with
`#if WITH_LIB_UNITTEST`.
