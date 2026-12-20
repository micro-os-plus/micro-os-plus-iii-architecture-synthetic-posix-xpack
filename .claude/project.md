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

- There are two implementations of the port, and an application uses exactly
  one of them: the one in the top `include/` and `src/` (the default one, one
  host thread for each thread, preemptive), and `libucontext/` (the previous
  one, cooperative, kept as a reference). Each has its own
  `include/cmsis-plus/rtos/port/*.h` and `src/rtos/os-core.cpp`;
  `src/diag/trace-posix.cpp` is common.
- The contract with the RTOS is declared in the `os::rtos::port`
  namespace, in `include/cmsis-plus/rtos/os-decls.h` of the RTOS; a
  change on either side is checked against the other, committed
  separately, and the commit message names the commits of the other
  repository that it needs.
- The coding conventions are those of the RTOS
  (`rtos/.claude/project.md` in the suite).

## Layout

- `include/` and `src/` — the default implementation; the paths are those of
  2.0.0, so that the existing projects do not have to change them:
  - `include/cmsis-plus/rtos/port/` — the headers the core includes by fixed
    path: `os-c-decls.h` (the C types), `os-decls.h` (the C++ types, the
    stack sizes, the signal numbers, `OS_HAS_PORT_CONTEXT_DESTROY`),
    `os-inlines.h` (the inline functions), and `os-c-inlines.h` (the
    inline functions for C and C++, included by `trace.h`);
  - `src/rtos/os-core.cpp` — the implementation.
- `libucontext/` — the previous implementation, with the same files; its
  `os-c-decls.h` selects `ucontext` or `libucontext` via the `os_impl_*`
  macros (`OS_INCLUDE_LIBUCONTEXT`). With the system `ucontext`, it errors
  out if `_XOPEN_SOURCE` is not defined.
- `src/diag/trace-posix.cpp` — the `os::trace::write()` backend, common.
- `tests/` — tiny trace smoke-test `main.cpp` files; not built by anything.
- `CMakeLists.txt` — generated from `xcdl-package.jsonc`; the INTERFACE
  libraries `micro-os-plus::iii-architecture-synthetic-posix` and
  `micro-os-plus::iii-architecture-synthetic-posix-libucontext`.

The function signatures being implemented are declared in the core repository, in
`rtos/include/cmsis-plus/rtos/os-decls.h` of the suite
(`namespace os::rtos::port`). Check there before changing any signature.

## How the default implementation works

The design, and the solutions that were tried and rejected, are in
`maintenance/docs/preemption-and-smp-plan.md`.

- **Threads**: each µOS++ thread is a pthread, on the µOS++ stack. Only the
  running one executes; the others are parked in `pthread_cond_wait()`, each
  on the condition variable of its context.
- **Context switching**: the core tests if a switch is allowed, and sets the
  pending flag; `reschedule()` only sends `SIGVTALRM` to the current
  thread (the equivalent of PendSV); its handler calls `switch_stacks()`,
  which resumes the next thread, and parks the current one. Do not access
  any µOS++ object between `resume()` and `park()`, since the other thread is
  already running.
- **Do not park with signals**: `sigwait()` loses wake-ups on macOS, and
  `sigsuspend()` hangs with ThreadSanitizer.
- **SysTick**: a separate pthread sends `SIGALRM` to the running thread. At
  most one tick is pending, as for a hardware interrupt.
- **Critical sections** block `SIGALRM` and `SIGVTALRM` with
  `pthread_sigmask()`. Never use `sigprocmask()`; on macOS it changes the
  masks of all the threads.
- **Compilers**: the code must not depend on a compiler version; defects of
  the toolchains and of the sanitizers are avoided in the code.

## How the libucontext implementation works

- **Context switching**: `getcontext/makecontext/setcontext/swapcontext`
  (deprecated POSIX, hence `-Wdeprecated-declarations` suppressions).
  `context::create()` builds a ucontext on the thread's µOS++ stack.
  With `OS_INCLUDE_LIBUCONTEXT` the `libucontext_*` equivalents are used
  (the native test platform links `xpack-3rd-party::libucontext-x86` or
  `-arm64`, and the test applications define `OS_INCLUDE_LIBUCONTEXT` in
  their `os-app-config.h`, so the system ucontext path is not tested).
- **`scheduler::reschedule()`** must keep the save and restore calls in the
  same function body; do not refactor into helpers/inlines (the comment in
  the code explains why). It uses `swapcontext` when the old thread must be
  resumed later, `setcontext` when it is terminated/destroyed.
- **Cooperative only**: the scheduler is non-preemptive; context switches
  never happen from the signal handler. `OS_BOOL_RTOS_SCHEDULER_PREEMPTIVE`
  is `(false)` by default. If the application enables the preemptive mode at
  run time, the requests made by handlers remain pending, until the scheduler
  is unlocked, or a thread waits.
- **Not delayed by the critical sections**: unlike on the other ports, a
  switch requested by a thread inside an interrupts critical section is
  performed at once, not at the end of the section.
- **Critical sections** block/unblock `SIGALRM` with `sigprocmask` on
  `interrupts::clock_set`.
- **SysTick**: `setitimer(ITIMER_REAL)`; about 8% of the ticks are lost on
  an idle macOS host (timer coalescing), none on GNU/Linux.
- **Stacks**: min 32 KiB, default doubled on Linux.

## Common to both implementations

- **Interrupts** are signals. `signal_nesting` (global, `extern "C"`,
  `uint32_t`) tracks handler mode; it is part of the port interface (the
  CMSIS RTOS validator increments it around its simulated interrupt, which
  it calls in an interrupts critical section, without signals), so keep its
  name and type.
- **Ticks**: `OS_INTEGER_SYSTICK_FREQUENCY_HZ` (default 1000); the handler
  calls `os_systick_handler()` once per signal. The delayed ticks are lost;
  by decision they are not compensated (see the README Limitations).
- **High-res clock**: `clock_gettime(CLOCK_MONOTONIC)`, fixed 1 MHz; the
  per tick deltas are `uint32_t` (core contract), longer gaps are carried
  over to the next ticks.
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
`synthetic-posix-cmake-clang-debug` configuration. The CMake option
`XPACK_SYNTHETIC_POSIX_USE_LIBUCONTEXT=ON` of the test platform selects the
`libucontext` implementation.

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
