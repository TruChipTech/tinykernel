# Build system

TinyKernel builds with GNU make and a GCC cross toolchain.  There is no
configuration step.

```
make list                       show all projects
make qemu-virt-arm64            build one project  -> out/qemu-virt-arm64/tk.elf, tk.bin
make qemu-virt-arm64-test       build its self-test variant
make PROJECT=qemu-virt-arm64 run        build and boot in QEMU (ctrl-a x quits)
make PROJECT=qemu-virt-arm64-test run   build and run the unit tests in QEMU
make PROJECT=qemu-virt-arm64 debug      QEMU halted, waiting for gdb on :1234
make test                       build and test every project that has a QEMU machine
make all                        build every project
make clean
```

Useful variables: `V=1` (show commands), `DEBUG=0|1|2`, `OPT=-Os`,
`TOOLCHAIN_PREFIX=...`, `SMP_MAX_CPUS=n`, `EXTRA_CFLAGS=...`.  Settings you
always want can live in a `local.mk` next to the Makefile.

## Layers

```
project/<name>.mk     what to build: a TARGET plus optional modules (apps, libraries)
target/<board>/       a board: selects the platform, memory sizes, QEMU command line
platform/<soc>/       an SoC or machine: uart, interrupt controller, timer, power
arch/<arch>/          cpu architecture: boot, exceptions, context switch
kernel/ lib/ dev/ app/  portable code
```

Every directory with a `rules.mk` is a *module*.  A module appends to a few
global variables:

```make
LOCAL_DIR := $(GET_LOCAL_DIR)
SRCS     += $(LOCAL_DIR)/foo.c $(LOCAL_DIR)/bar.S
INCLUDES += -I$(LOCAL_DIR)/include
DEFINES  += WITH_FOO=1            # ends up in the generated config.h
MODULES  += lib/cbuf              # dependencies
```

`kernel`, `lib/libc`, `lib/heap`, `lib/io` and the target are always part of
a build.  A project file is usually two lines:

```make
TARGET := qemu-virt-arm64
MODULES += app/shell lib/fs
```

### Test variants

`make <project>-test` builds the same project with `RUN_TESTS_AT_BOOT=1` and
the modules in `TEST_MODULES` (default `app/tests`, the full unit test
suite).  Boards with very little RAM set `TEST_MODULES := app/smoketest`.

### Configuration header

All `DEFINES` are written to `out/<project>/config.h`, which is force
included in every C, assembly and linker script file.  The file is only
rewritten when its content changes, so changing an option rebuilds exactly
what is needed.

### Linker script

One generic script, `build/kernel.ld.S`, serves every architecture.  It is
preprocessed with the configuration header:

* RAM image: `MEMBASE`, `MEMSIZE`, `KERNEL_LOAD_OFFSET`
* execute-in-place image: additionally `ROMBASE`, `ROMSIZE`; code and
  constants go to ROM, `.data` is linked in RAM and loaded from ROM
  (`__data_lma`, `__data_start`, `__data_end`)

Sections named `.text.boot.vectab` and `.text.boot` are placed first, in
that order.  The tables for init hooks, shell commands, apps and unit tests
are collected between `__start_<name>` / `__stop_<name>` symbols.  The heap
is everything from `_end` to `_end_of_ram` unless the platform overrides
`platform_heap_region()`.

### Toolchains

Each architecture picks the first matching compiler found in `PATH` (for
example `aarch64-elf-`, `aarch64-none-elf-`, `aarch64-linux-gnu-` for
arm64); override with `TOOLCHAIN_PREFIX`.  Toolchains unpacked under
`toolchain/<name>/bin` are found automatically.
