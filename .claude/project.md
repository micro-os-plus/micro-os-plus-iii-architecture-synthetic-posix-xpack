# Project Rules — Synthetic POSIX

This file is owned by the project; it was created from the template
`npm-packages-helper/templates/first-time/.claude/project-liquid.md`
and is never regenerated.

`CLAUDE.md` imports this file. Put here only the rules for this
project; the rules common to all projects are generated into
`CLAUDE.md` and are changed in the `npm-packages-helper` templates.
Where a rule here contradicts `CLAUDE.md`, the rule here applies.

## Project overview

The package is the µOS++ IIIe synthetic POSIX port (macOS and
GNU/Linux). It is a submodule of the µOS++ IIIe Suite
(`targets/architectures/synthetic-posix`); the rules of the suite are in
its `.claude/project.md`.

- The port files are `include/cmsis-plus/rtos/port/*.h`,
  `src/rtos/os-core.cpp`, and `src/diag/trace-posix.cpp`.
- The contract with the RTOS is declared in the `os::rtos::port`
  namespace, in `include/cmsis-plus/rtos/os-decls.h` of the RTOS; a
  change on either side is checked against the other, committed
  separately, and the commit message names the commits of the other
  repository that it needs.
- The coding conventions are those of the RTOS
  (`rtos/.claude/project.md` in the suite).

## Layout

- `include/cmsis-plus/rtos/port/` — headers the core includes by fixed path:
  - `os-c-decls.h` — C-compatible types (`os_port_*_t`), pulled in by core
    `cmsis-plus/rtos/os-c-decls.h`. Selects `ucontext` vs `libucontext`
    via `os_impl_*` macros (`OS_INCLUDE_LIBUCONTEXT`). With the system
    ucontext, errors out if `_XOPEN_SOURCE` is not defined.
  - `os-decls.h` — C++ `os::rtos::port` namespace: stack sizes/magic,
    `interrupts`, `scheduler` lock state, `clock::signal_number`
    (`SIGALRM`), `thread_context_t`. Also defines `OS_INTEGER_*` defaults.
  - `os-inlines.h` — inline port functions (`scheduler::lock/unlock/locked`,
    `wait_for_interrupt` → `pause()`, `in_handler_mode`), included by core
    `cmsis-plus/rtos/os.h`.
- `src/rtos/os-core.cpp` — the actual port implementation.
- `src/diag/trace-posix.cpp` — `os::trace::write()` backend.
- `tests/` — tiny trace smoke-test `main.cpp` files; not built by anything.
- `CMakeLists.txt` — INTERFACE library `micro-os-plus::iii-architecture-synthetic-posix`
  (include dir + the two sources; no defines/options of its own).

The function signatures being implemented are declared in the core repository, in
`rtos/include/cmsis-plus/rtos/os-decls.h` of the suite
(`namespace os::rtos::port`). Check there before changing any signature.

## How the port works

- **Context switching**: `getcontext/makecontext/setcontext/swapcontext`
  (deprecated POSIX, hence `-Wdeprecated-declarations` suppressions).
  `context::create()` builds a ucontext on the thread's µOS++ stack.
  With `OS_INCLUDE_LIBUCONTEXT` the `libucontext_*` equivalents are used
  (the native test platform links `xpack-3rd-party::libucontext-x86` or `-arm64`, and the
  test applications define `OS_INCLUDE_LIBUCONTEXT` in their
  `os-app-config.h`, so the system ucontext path is not tested).
- **`scheduler::reschedule()`** must keep the save and restore calls in the
  same function body; do not refactor into helpers/inlines (the comment in the
  code explains why). It uses `swapcontext` when the old thread must be
  resumed later, `setcontext` when it is terminated/destroyed.
- **Cooperative only**: the scheduler is non-preemptive; context switches
  never happen from the signal handler.
- **"Interrupts"** = the `SIGALRM` signal. Critical sections block/unblock
  it with `sigprocmask` on `interrupts::clock_set`. `signal_nesting` (global,
  `extern "C"`, `uint32_t`) tracks handler mode; it is part of the port
  interface (the CMSIS RTOS validator increments it in its `SIGUSR1`
  handler), so keep its name and type.
- **SysTick**: `setitimer(ITIMER_REAL)` at `OS_INTEGER_SYSTICK_FREQUENCY_HZ`
  (default 1000); the handler calls `os_systick_handler()` once per signal.
  SIGALRM does not queue, so delayed ticks are lost (about 8% on an idle
  macOS host, timer coalescing; none measured on GNU/Linux); by decision
  they are not compensated (documented in the README Limitations).
- **High-res clock**: `clock_gettime(CLOCK_MONOTONIC)`, fixed 1 MHz; the
  per tick deltas are `uint32_t` (core contract), longer gaps are carried
  over to the next ticks.
- **Stacks**: 64-bit elements; min 32 KiB, default doubled on Linux.
- **Startup**: execution starts in normal `main()`; static constructor order
  is unspecified, so registries must rely on BSS zero-init and not clear
  themselves in constructors.
- **Trace** (only when `TRACE` is defined): output selected by
  `OS_USE_TRACE_POSIX_STDOUT` (default used by tests), `..._STDERR`, or the
  buffered `..._FWRITE_STDOUT/STDERR` (not thread-safe, may hang). Works
  before any init, from the first static constructor.

Platform-specific code is guarded by `__APPLE__` / `__linux__`; both sources
compile to nothing on other systems. `struct sigaction` field access differs
between macOS and Linux — keep both branches.

## Build and test

There is nothing to build in this repository on its own. It is built
and tested by the `synthetic-posix` platform of the tests of the core
(`rtos/tests` in the suite), with this package linked (`xpm link`, then
`xpm run link-dependencies` in the tests), for example with the
`synthetic-posix-cmake-clang-debug` configuration.

Native tests build with `-Werror` and `_POSIX_C_SOURCE=200809L`; consumers
must also define `_XOPEN_SOURCE=700L` (or `600L`). Code must be warning-free
under GCC and clang, which is why diagnostics are suppressed locally with
`#pragma GCC diagnostic push/pop` around specific lines — follow that pattern
rather than global flags.

## Conventions

- C++20, formatted with the repo `.clang-format` (GNU style: space before
  `(`, return type on its own line, indented namespaces, `Left` pointers,
  includes not sorted). Closing namespaces carry `/* namespace x */` comments.
- MIT header block (`Copyright (c) <first>-<current> Liviu Ionescu`) on every
  source file.
- Debug tracing hooks use `OS_TRACE_RTOS_THREAD_CONTEXT`,
  `OS_TRACE_RTOS_SCHEDULER`, `OS_TRACE_RTOS_SYSCLOCK_TICK`.

## Releases

- Work on `xpack-development`; `xpack` is the stable branch, merged on
  release; `master` is not used.
- The release steps are in `maintenance/docs/README-MAINTAINER.md`.
- `.npmignore` excludes the tests, `.claude/`, `CLAUDE.md`, and
  `maintenance/`; check the `npm pack --dry-run` output when adding
  files.
- `maintenance/docs/NOTES.md` has developer notes (limitations, and
  debugging with CodeLLDB).
