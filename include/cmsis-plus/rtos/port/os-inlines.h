/*
 * This file is part of the µOS++ project (https://micro-os-plus.github.io/).
 * Copyright (c) 2016-2026 Liviu Ionescu. All rights reserved.
 *
 * Permission to use, copy, modify, and/or distribute this software
 * for any purpose is hereby granted, under the terms of the MIT license.
 *
 * If a copy of the license was not distributed with this file, it can
 * be obtained from https://opensource.org/licenses/mit/.
 */

/*
 * This file is part of the CMSIS++ proposal, intended as a CMSIS
 * replacement for C++ applications.
 *
 * It contains the POSIX (macOS and GNU/Linux) inline implementations
 * of the `os::rtos::port` functions (scheduler lock, wait for
 * interrupt, handler mode).
 *
 * It is included at the end of `cmsis-plus/rtos/os.h`.
 */

#ifndef CMSIS_PLUS_RTOS_PORT_OS_INLINES_H_
#define CMSIS_PLUS_RTOS_PORT_OS_INLINES_H_

// ----------------------------------------------------------------------------

#if defined(OS_USE_OS_APP_CONFIG_H)
#include <cmsis-plus/os-app-config.h>
#endif

#include <cmsis-plus/rtos/os-c-decls.h>

// ----------------------------------------------------------------------------

#ifdef __cplusplus

// ----------------------------------------------------------------------------

#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <sys/time.h>

// For Linux
#include <unistd.h>

#include <cmsis-plus/diag/trace.h>

// ----------------------------------------------------------------------------

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"

#if defined(__clang__)
#pragma clang diagnostic ignored "-Wc++98-compat"
#endif

// ----------------------------------------------------------------------------

// The interrupt (signal handler) nesting level; in_handler_mode() is
// true while it is not zero. Part of the port interface: code that
// simulates other interrupts must increment it around its handlers, as
// the SIGALRM handler does, and must call them in an interrupts critical
// section (for example the CMSIS RTOS validator), or, if they are signal
// handlers, with SIGALRM and SIGVTALRM blocked. Changed only by the
// running thread, with the interrupts disabled, and always zero when the
// context is switched, so it does not need to be atomic.
extern "C" uint32_t signal_nesting;

namespace os
{
  namespace rtos
  {
    namespace port
    {
      // ----------------------------------------------------------------------

      namespace scheduler
      {

        inline port::scheduler::state_t __attribute__ ((always_inline))
        lock (void)
        {
          return locked (state::locked);
        }

        inline port::scheduler::state_t __attribute__ ((always_inline))
        unlock (void)
        {
          return locked (state::unlocked);
        }

        inline bool __attribute__ ((always_inline))
        locked (void)
        {
          return lock_state != state::unlocked;
        }

        inline void __attribute__ ((always_inline))
        wait_for_interrupt (void)
        {
#if defined(OS_TRACE_RTOS_THREAD_CONTEXT)
          trace::printf ("%s() \n", __func__);
#endif
          // Check for ready threads with all signals blocked and wait with
          // sigsuspend(), which unblocks them and waits atomically, so a
          // thread made ready just before the wait does not have to wait
          // for the next signal. If the scheduler is preemptive, a thread
          // made ready by the signal handler preempts the idle thread;
          // otherwise the idle thread yields after this function returns.
          sigset_t all;
          sigset_t old;
          sigfillset (&all);
          pthread_sigmask (SIG_BLOCK, &all, &old);
          if (!rtos::scheduler::internal_is_any_thread_ready ())
            {
              // Returns after a signal handler ran (EINTR).
              sigsuspend (&old);
            }
          pthread_sigmask (SIG_SETMASK, &old, nullptr);
        }

      } /* namespace scheduler */

      namespace interrupts
      {

        inline bool __attribute__ ((always_inline))
        in_handler_mode (void)
        {
          return (signal_nesting > 0);
        }

        inline bool __attribute__ ((always_inline))
        is_priority_valid (void)
        {
          return true;
        }

        // The main stack is the host process stack; no hardware limit.
        inline void __attribute__ ((always_inline))
        set_stack_limit (const void* bottom __attribute__ ((unused)))
        {
        }

      } /* namespace interrupts */

      // ======================================================================

      namespace this_thread
      {
        inline void __attribute__ ((always_inline))
        prepare_suspend (void)
        {
        }

      } /* namespace this_thread */

      // ======================================================================

    } /* namespace port */
  } /* namespace rtos */
} /* namespace os */

#pragma GCC diagnostic pop

// ----------------------------------------------------------------------------

#endif /* __cplusplus */

// ----------------------------------------------------------------------------

#endif /* CMSIS_PLUS_RTOS_PORT_OS_INLINES_H_ */
