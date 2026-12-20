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
 * The synthetic POSIX port, with one host thread (pthread) for each µOS++
 * thread.
 *
 * Only one host thread, the running thread, executes µOS++ code at any
 * time; all the others are parked, each on its own condition variable. A
 * context switch is a hand-off: the running thread resumes the next one,
 * and parks itself.
 *
 * Two signals are used:
 * - the tick signal (SIGALRM), sent by a separate host thread to the
 *   running thread, is the SysTick interrupt;
 * - the switch signal (SIGVTALRM), sent by the running thread to itself,
 *   is the equivalent of the Cortex-M PendSV exception. It is blocked in
 *   the interrupts critical sections and in the signal handlers, so a
 *   context switch requested there is performed right after.
 *
 * The design is described in maintenance/docs/preemption-and-smp-plan.md.
 */

#if defined(__APPLE__) || defined(__linux__)

// ----------------------------------------------------------------------------

#include <cmsis-plus/rtos/os.h>

#include <cassert>
#include <cerrno>
#include <csetjmp>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include <pthread.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>

// ----------------------------------------------------------------------------

#if defined(__clang__)
#pragma clang diagnostic ignored "-Wc++98-compat"
#if (__clang_major__ >= 20)
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage-in-libc-call"
#endif // (__clang_major__ >= 20)
#endif

// ----------------------------------------------------------------------------

// Defined when compiled with -fsanitize=thread (GCC and clang).
#if defined(__SANITIZE_THREAD__)
#define OS_PORT_IS_THREAD_SANITIZER
#elif defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define OS_PORT_IS_THREAD_SANITIZER
#endif
#endif

// ----------------------------------------------------------------------------

uint32_t signal_nesting;

namespace os
{
  namespace rtos
  {
    namespace port
    {
      // ----------------------------------------------------------------------

      namespace
      {
        // The context of the thread which is allowed to run. Atomic, read
        // by the tick thread.
        thread_context_t* running_context;

        // True if a tick was generated and not yet processed. As for a
        // hardware interrupt, a single tick can be pending. Atomic, set by
        // the tick thread.
        bool is_tick_pending;

        // Prevents the tick thread from sending a signal to a host thread
        // that was already joined.
#pragma GCC diagnostic push
#if defined(__clang__)
#elif defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#endif
        pthread_mutex_t join_mutex = PTHREAD_MUTEX_INITIALIZER;
#pragma GCC diagnostic pop

        // Where the current host thread must jump to exit.
        thread_local sigjmp_buf* exit_environment;

        // --------------------------------------------------------------------

        [[noreturn]] void
        fail (const char* what, int error)
        {
          trace::printf ("port: %s failed with %s\n", what, strerror (error));
          abort ();
        }

        // --------------------------------------------------------------------

        // The sets are computed each time, and not stored in static
        // variables, since the threads created by static constructors use
        // them before any initialisation.

#pragma GCC diagnostic push
#if defined(__clang__)
#elif defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wsign-conversion"
#endif

        // The signals that are equivalent to interrupts: the tick and the
        // context switch.
        void
        get_interrupts_set (sigset_t& set)
        {
          sigemptyset (&set);
          sigaddset (&set, static_cast<int> (clock::signal_number));
          sigaddset (&set, interrupts::switch_signal_number);
        }

        // All signals, except those raised by faults, which must reach the
        // debugger, the sanitizers, or the default action even when they
        // occur during a context switch.
        void
        get_all_set (sigset_t& set)
        {
          sigfillset (&set);
          sigdelset (&set, SIGABRT);
          sigdelset (&set, SIGBUS);
          sigdelset (&set, SIGFPE);
          sigdelset (&set, SIGILL);
          sigdelset (&set, SIGSEGV);
          sigdelset (&set, SIGTRAP);
        }

        bool
        is_member (const sigset_t& set, int signum)
        {
          return sigismember (&set, signum) == 1;
        }

#pragma GCC diagnostic pop

        // --------------------------------------------------------------------

        // A condition variable is used to park the threads, and not a signal,
        // since on macOS sigwait() may consume a signal sent with
        // pthread_kill() to another thread.
        //
        // The functions below are called from the switch signal handler.
        // pthread_cond_wait() and pthread_mutex_lock() are not in the POSIX
        // list of async-signal-safe functions, since the handler may
        // interrupt code that uses the same objects; this cannot happen
        // here, because the objects are private to the port, and are used
        // only with the signals blocked.

        // Set the flag and notify the host thread that waits for it.
        void
        set_dispatched (thread_context_t& context, bool is_dispatched)
        {
          pthread_mutex_lock (&context.mutex);
          context.is_dispatched = is_dispatched;
          // With the mutex locked, so that the context is no longer used
          // by this thread when the other one continues, and possibly
          // destroys it.
          pthread_cond_signal (&context.condition);
          pthread_mutex_unlock (&context.mutex);
        }

        // Allow another thread to run. After this call, if the thread was
        // resumed by a context switch, the caller must no longer access
        // any µOS++ object. The mutex makes everything written by this
        // thread visible to the resumed one.
        void
        resume (thread_context_t& context)
        {
          set_dispatched (context, true);
        }

        // Wait for the current thread to be resumed. Must be called with
        // all signals blocked; if the thread was already resumed, it returns
        // immediately.
        void
        park (thread_context_t& context)
        {
          pthread_mutex_lock (&context.mutex);
          while (!context.is_dispatched)
            {
              pthread_cond_wait (&context.condition, &context.mutex);
            }
          context.is_dispatched = false;
          pthread_mutex_unlock (&context.mutex);
        }

        // Called with all signals blocked, when a thread starts to run. A
        // tick sent to the previous thread, but not processed by it, must
        // be processed by this one; send it again, to be delivered when the
        // signals are unblocked. The late signal of the previous thread is
        // ignored by the handler.
        void
        forward_pending_tick (void)
        {
          if (__atomic_load_n (&is_tick_pending, __ATOMIC_SEQ_CST))
            {
              pthread_kill (pthread_self (),
                            static_cast<int> (clock::signal_number));
            }
        }

        // Exit the current host thread, with all signals blocked.
        // pthread_exit() is not used, since on GNU/Linux it unwinds the
        // stack; the destructors of the objects of a killed thread must not
        // run, and the `catch (...)` blocks of the thread function would
        // abort the process. Return from the thread entry function instead.
        [[noreturn]] void
        exit_host_thread (void)
        {
          siglongjmp (*exit_environment, 1);
        }

        // --------------------------------------------------------------------

        // The function and the argument are passed to the host thread on
        // the stack of the creator, which waits for them to be copied.
        struct start_arguments
        {
          thread_context_t* context;
          void (*function) (void*);
          void* argument;
        };

        // All signals are blocked when the host thread starts, since the
        // mask is inherited from the creator.
        void*
        host_thread_entry (void* args)
        {
          const start_arguments* start = static_cast<start_arguments*> (args);
          thread_context_t* context = start->context;
          void (*function) (void*) = start->function;
          void* argument = start->argument;

          // The arguments were copied.
          set_dispatched (*context, false);

          // The first access may allocate the thread-local storage, so it
          // must not be done in a signal handler.
          sigjmp_buf environment;
          exit_environment = &environment;
          if (sigsetjmp (environment, 0) == 0)
            {
              park (*context);

              if (!context->must_exit)
                {
                  forward_pending_tick ();
                  pthread_sigmask (SIG_SETMASK, &context->start_mask, nullptr);

                  // It does not return, a thread function that returns is
                  // followed by exit().
                  function (argument);
                }
            }

          return nullptr;
        }

        // --------------------------------------------------------------------

        void
        switch_signal_handler (int signum __attribute__ ((unused)))
        {
          // The interrupted code may be between a failed call and the test
          // of errno.
          int saved_errno = errno;

#if defined(OS_PORT_IS_THREAD_SANITIZER)
          // ThreadSanitizer queues the signals, and calls their handlers at
          // the next intercepted function, even if the signals were blocked
          // in the meantime. Process now a queued tick, since later it would
          // run in the middle of the context switch, or after it, at the
          // same time with the new thread.
          sigset_t set;
          pthread_sigmask (SIG_BLOCK, nullptr, &set);
#endif

          if (rtos::interrupts::in_handler_mode ()
              || rtos::scheduler::locked ())
            {
              // Either the scheduler was locked after the request, or the
              // handler of another simulated interrupt does not block the
              // interrupts signals; in the second case the switch is
              // performed by the next tick.
              rtos::scheduler::is_reschedule_pending = true;
            }
          else
            {
              scheduler::switch_stacks (nullptr);
            }

          errno = saved_errno;
        }

        void
        tick_signal_handler (int signum __attribute__ ((unused)))
        {
          // Ignore the signal if the tick was already processed by another
          // thread.
          if (!__atomic_exchange_n (&is_tick_pending, false, __ATOMIC_SEQ_CST))
            {
              return;
            }

          int saved_errno = errno;

#if defined(OS_TRACE_RTOS_SYSCLOCK_TICK)
          trace::printf ("{i ");
#endif

          signal_nesting++;
          // Call the ticks timer ISR.
          os_systick_handler ();
          signal_nesting--;

#if defined(OS_TRACE_RTOS_SYSCLOCK_TICK)
          trace::printf (" i}");
#endif

          errno = saved_errno;
        }

        // --------------------------------------------------------------------

        void
        install_handler (int signum, void (*handler) (int),
                         const sigset_t& mask)
        {
          struct sigaction sa;
#if defined(__APPLE__)
          sa.__sigaction_u.__sa_handler = handler;
#elif defined(__linux__)
#pragma GCC diagnostic push
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wdisabled-macro-expansion"
#endif
          sa.sa_handler = handler;
#pragma GCC diagnostic pop
#else
#error Platform unsupported
#endif
          sa.sa_mask = mask;
          // Restart the host system calls of the preempted threads.
          sa.sa_flags = SA_RESTART;

          if (sigaction (signum, &sa, nullptr) != 0)
            {
              fail ("sigaction()", errno);
            }
        }

        void
        install_switch_handlers (void)
        {
          sigset_t all;
          get_all_set (all);

          install_handler (interrupts::switch_signal_number,
                           switch_signal_handler, all);
        }

        // --------------------------------------------------------------------

        // The part of the thread stack that can be used by a host thread.
        struct stack_area
        {
          void* address;
          std::size_t size_bytes;
        };

        void
        get_stack_area (class rtos::thread::stack& stack, stack_area& area)
        {
          uintptr_t begin = reinterpret_cast<uintptr_t> (stack.bottom ());
          uintptr_t end = begin + stack.size ();

#if defined(__APPLE__)
          // macOS accepts only stacks aligned to the page size.
          uintptr_t page = static_cast<uintptr_t> (sysconf (_SC_PAGESIZE));
#else
          // The alignment required by all the supported architectures.
          uintptr_t page = 16;
#endif
          begin = (begin + page - 1) & ~(page - 1);
          end &= ~(page - 1);

          area.address = reinterpret_cast<void*> (begin);
          area.size_bytes = (end > begin) ? (end - begin) : 0;
        }

      } // namespace

      // ----------------------------------------------------------------------

      void
      context::create (void* context, void* func, void* args)
      {
        /* class */ rtos::thread::context* th_ctx
            = static_cast</* class */ rtos::thread::context*> (context);

        // Not in scheduler::initialize(), since the static constructors
        // may create threads before it.
        static pthread_once_t once = PTHREAD_ONCE_INIT;
        pthread_once (&once, install_switch_handlers);

        thread_context_t& port_context = th_ctx->port_;
        port_context = thread_context_t{};

        // The host thread inherits the mask of its creator; it must start
        // with all signals blocked, and wait to be dispatched.
        sigset_t all;
        sigset_t old;
        get_all_set (all);
        pthread_sigmask (SIG_SETMASK, &all, &old);

        // Start every thread with the interrupts signals enabled, as
        // Cortex-M threads start with interrupts enabled, even if it is
        // created in an interrupts critical section; the other signals
        // keep the mask of the creator.
        port_context.start_mask = old;
        sigdelset (&port_context.start_mask,
                   static_cast<int> (clock::signal_number));
        sigdelset (&port_context.start_mask, interrupts::switch_signal_number);

        stack_area area;
        get_stack_area (th_ctx->stack (), area);

        pthread_attr_t attr;
        pthread_attr_init (&attr);
        int res = pthread_attr_setstack (&attr, area.address, area.size_bytes);
        if (res != 0)
          {
            trace::printf ("port::context::%s() stack %p, %u bytes\n",
                           __func__, area.address,
                           static_cast<unsigned int> (area.size_bytes));
            fail ("pthread_attr_setstack()", res);
          }

#pragma GCC diagnostic push
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wc++98-compat-pedantic"
#pragma clang diagnostic ignored "-Wcast-function-type-strict"
#endif
        start_arguments start{ &port_context,
                               reinterpret_cast<void (*) (void*)> (func),
                               args };
#pragma GCC diagnostic pop

        pthread_mutex_init (&port_context.mutex, nullptr);
        pthread_cond_init (&port_context.condition, nullptr);

        // Reset by the host thread after it copied the arguments.
        port_context.is_dispatched = true;
        res = pthread_create (&port_context.thread, &attr, host_thread_entry,
                              &start);
        pthread_attr_destroy (&attr);
        if (res != 0)
          {
            trace::printf ("port::context::%s() stack %p, %u bytes\n",
                           __func__, area.address,
                           static_cast<unsigned int> (area.size_bytes));
            fail ("pthread_create()", res);
          }
        port_context.is_created = true;

        // Wait for the arguments to be copied.
        pthread_mutex_lock (&port_context.mutex);
        while (port_context.is_dispatched)
          {
            pthread_cond_wait (&port_context.condition, &port_context.mutex);
          }
        pthread_mutex_unlock (&port_context.mutex);

        pthread_sigmask (SIG_SETMASK, &old, nullptr);

#if defined(OS_TRACE_RTOS_THREAD_CONTEXT)
        trace::printf ("port::context::%s() %p\n", __func__, &port_context);
#endif
      }

      void
      context::destroy (void* context)
      {
        /* class */ rtos::thread::context* th_ctx
            = static_cast</* class */ rtos::thread::context*> (context);
        thread_context_t& port_context = th_ctx->port_;

        if (!port_context.is_created)
          {
            return;
          }

#if defined(OS_TRACE_RTOS_THREAD_CONTEXT)
        trace::printf ("port::context::%s() %p\n", __func__, &port_context);
#endif

        if (pthread_equal (port_context.thread, pthread_self ()))
          {
            // The core would deallocate the stack in use.
            trace::printf ("port::context::%s() a thread cannot kill itself, "
                           "use this_thread::exit()\n",
                           __func__);
            abort ();
          }

        sigset_t all;
        sigset_t old;
        get_all_set (all);
        pthread_sigmask (SIG_SETMASK, &all, &old);

        pthread_mutex_lock (&join_mutex);

        // A thread that terminated itself is no longer parked.
        if (!port_context.is_exiting)
          {
            port_context.must_exit = true;
            resume (port_context);
          }

        // After this, the stack is no longer used by the host thread.
        int res = pthread_join (port_context.thread, nullptr);
        if (res != 0)
          {
            fail ("pthread_join()", res);
          }
        port_context.is_created = false;

        pthread_cond_destroy (&port_context.condition);
        pthread_mutex_destroy (&port_context.mutex);

        pthread_mutex_unlock (&join_mutex);

        pthread_sigmask (SIG_SETMASK, &old, nullptr);
      }

      // ----------------------------------------------------------------------

      namespace interrupts
      {
        namespace
        {
          // Change the signals mask of the current thread; return true if
          // the interrupts were disabled.
          rtos::interrupts::state_t
          change_mask (int how)
          {
            sigset_t set;
            sigset_t old;
            get_interrupts_set (set);
            pthread_sigmask (how, &set, &old);

            return is_member (old, static_cast<int> (clock::signal_number));
          }

          void
          restore_mask (rtos::interrupts::state_t state)
          {
            sigset_t set;
            get_interrupts_set (set);
            if (!state && rtos::interrupts::in_handler_mode ())
              {
                // Context switches are never performed in a handler; the
                // kernel unblocks the signal when the handler returns.
                sigdelset (&set, switch_signal_number);
              }
            pthread_sigmask (state ? SIG_BLOCK : SIG_UNBLOCK, &set, nullptr);
          }
        } // namespace

        // --------------------------------------------------------------------

        // Enter an IRQ critical section
        rtos::interrupts::state_t
        critical_section::enter (void)
        {
#if defined(OS_TRACE_RTOS_SCHEDULER)
          trace::printf ("{c ");
#endif
          return change_mask (SIG_BLOCK);
        }

        // Exit an IRQ critical section
        void
        critical_section::exit (rtos::interrupts::state_t state)
        {
#if defined(OS_TRACE_RTOS_SCHEDULER)
          trace::printf (" c}");
#endif
          restore_mask (state);
        }

        // ====================================================================

        // Enter an IRQ uncritical section
        rtos::interrupts::state_t
        uncritical_section::enter (void)
        {
#if defined(OS_TRACE_RTOS_SCHEDULER)
          trace::printf ("{u ");
#endif
          if (rtos::interrupts::in_handler_mode ())
            {
              // As on the physical devices, an interrupt cannot preempt its
              // own handler, or another one with the same priority; with
              // the signals enabled, the ticks would be nested.
              sigset_t old;
              pthread_sigmask (SIG_BLOCK, nullptr, &old);

              return is_member (old, static_cast<int> (clock::signal_number));
            }
          return change_mask (SIG_UNBLOCK);
        }

        // Exit an IRQ critical section
        void
        uncritical_section::exit (rtos::interrupts::state_t state)
        {
#if defined(OS_TRACE_RTOS_SCHEDULER)
          trace::printf (" u}");
#endif
          restore_mask (state);
        }

      } /* namespace interrupts */

      // ----------------------------------------------------------------------

      namespace scheduler
      {

        // --------------------------------------------------------------------

        state_t lock_state;

        // --------------------------------------------------------------------

        void
        greeting (void)
        {
          /* struct */ utsname name;
          if (::uname (&name) != -1)
            {
              trace::printf ("POSIX synthetic, running on %s %s %s",
                             name.machine, name.sysname, name.release);
            }
          else
            {
              trace::printf ("POSIX synthetic");
            }

          constexpr bool is_preemptive = OS_BOOL_RTOS_SCHEDULER_PREEMPTIVE;
          trace::printf ("; host threads, %s\n",
                         is_preemptive ? "preemptive" : "non-preemptive");
        }

        result_t
        initialize (void)
        {
          signal_nesting = 0;

          return result::ok;
        }

        // --------------------------------------------------------------------

        void
        start (void)
        {
          // The main host thread does not run µOS++ threads; from now on it
          // must not receive any signal.
          sigset_t all;
          get_all_set (all);
          pthread_sigmask (SIG_SETMASK, &all, nullptr);

          // Determine the next thread (unlink_head() also marks it as
          // running).
          rtos::scheduler::internal_set_current_thread (
              rtos::scheduler::ready_threads_list_.unlink_head ());

          instrumentation::thread::active (rtos::scheduler::current_thread ());

          thread_context_t& context
              = rtos::scheduler::current_thread ()->context_.port_;

#if defined(OS_TRACE_RTOS_THREAD_CONTEXT)
          trace::printf ("port::scheduler::%s() ctx %p %s\n", __func__,
                         &context,
                         rtos::scheduler::current_thread ()->name ());
#endif

          lock_state = state::init;

          __atomic_store_n (&running_context, &context, __ATOMIC_SEQ_CST);
          resume (context);

          // The process is terminated by exit(), called by a µOS++ thread.
          while (true)
            {
              sigsuspend (&all);
            }
        }

        // --------------------------------------------------------------------

        state_t
        locked (state_t state)
        {
          os_assert_throw (!interrupts::in_handler_mode (), EPERM);

          state_t tmp;

          {
            rtos::interrupts::critical_section ics;

            tmp = lock_state;
            lock_state = state;
          }

          return tmp;
        }

        // --------------------------------------------------------------------

        void
        reschedule (void)
        {
          // Before the scheduler is started there is nothing to switch
          // to; threads created by static constructors only become
          // ready, and run after scheduler::start(). The core sets the
          // started flag before calling port::scheduler::start().
          if (!rtos::scheduler::started ())
            {
              return;
            }

          if (rtos::scheduler::locked ())
            {
              // Remember the request; the core performs it when the
              // scheduler is unlocked.
              rtos::scheduler::is_reschedule_pending = true;
              return;
            }

          if (rtos::interrupts::in_handler_mode ())
            {
              if (!rtos::scheduler::preemptive ())
                {
                  return;
                }

              // Delay the switch until the outermost handler returns, when
              // the kernel restores the mask of the interrupted code.
              sigset_t set;
              sigemptyset (&set);
              sigaddset (&set, interrupts::switch_signal_number);
              pthread_sigmask (SIG_BLOCK, &set, nullptr);
            }

#if defined(OS_TRACE_RTOS_THREAD_CONTEXT)
          trace::printf ("port::scheduler::%s()\n", __func__);
#endif

          rtos::scheduler::is_reschedule_pending = true;

          // If the signal is not blocked, the switch is performed before
          // the call returns.
          int res = pthread_kill (pthread_self (),
                                  interrupts::switch_signal_number);
          if (res != 0)
            {
              fail ("pthread_kill(switch)", res);
            }
        }

        // --------------------------------------------------------------------

        // Perform the context switch. As on Cortex-M, it is called only by
        // the handler of the switch request, which blocks all signals. The
        // stack pointer is not used, it is saved by the host.
        stack::element_t*
        switch_stacks (stack::element_t* sp)
        {
          rtos::scheduler::is_reschedule_pending = false;

          rtos::thread* old_thread = rtos::scheduler::current_thread ();
          thread_context_t& old_context = old_thread->context_.port_;

          // Otherwise it is terminated, and never resumed.
          bool is_alive
              = (old_thread->state_ == rtos::thread::state::running)
                || (old_thread->state_ == rtos::thread::state::suspended)
                || (old_thread->state_ == rtos::thread::state::ready);

          rtos::scheduler::internal_switch_threads ();

          rtos::thread* new_thread = rtos::scheduler::current_thread ();
          if (new_thread == old_thread)
            {
              return sp;
            }

#if defined(OS_TRACE_RTOS_THREAD_CONTEXT)
          trace::printf ("port::scheduler::%s() %s -> %s\n", __func__,
                         old_thread->name (), new_thread->name ());
#endif

          thread_context_t& new_context = new_thread->context_.port_;

          old_context.is_exiting = !is_alive;

          // Must precede resume(), so that a tick sent to the old thread is
          // seen by the new one (see forward_pending_tick()).
          __atomic_store_n (&running_context, &new_context, __ATOMIC_SEQ_CST);

          resume (new_context);

          // ***** From here on, the new thread is running! *****

          if (!is_alive)
            {
              exit_host_thread ();
            }

          park (old_context);

          // ***** This thread is running again. *****

          if (old_context.must_exit)
            {
              exit_host_thread ();
            }

          forward_pending_tick ();

          return sp;
        }

        // --------------------------------------------------------------------

      } /* namespace scheduler */

      // ----------------------------------------------------------------------

      namespace
      {
        constexpr uint64_t nanos_per_second = 1000000000u;

        // The time since an unspecified start, from the monotonic clock,
        // which is not affected by changes of the system time.
        uint64_t
        get_current_nanos (void)
        {
          /* struct */ timespec ts;
          clock_gettime (CLOCK_MONOTONIC, &ts);

          return static_cast<uint64_t> (ts.tv_sec) * nanos_per_second
                 + static_cast<uint64_t> (ts.tv_nsec);
        }

        void
        sleep_until (uint64_t deadline)
        {
          // macOS has no clock_nanosleep(), so compute the interval. All
          // signals are blocked, the sleep is not interrupted.
          uint64_t now = get_current_nanos ();
          while (now < deadline)
            {
              uint64_t delta = deadline - now;

              /* struct */ timespec ts;
              ts.tv_sec = static_cast<time_t> (delta / nanos_per_second);
              ts.tv_nsec = static_cast<long> (delta % nanos_per_second);
              nanosleep (&ts, nullptr);

              now = get_current_nanos ();
            }
        }

        // The host thread that generates the ticks.
        [[noreturn]] void*
        tick_thread_entry (void* args __attribute__ ((unused)))
        {
          static_assert (rtos::clock_systick::frequency_hz > 0
                             && rtos::clock_systick::frequency_hz <= 1000000,
                         "OS_INTEGER_SYSTICK_FREQUENCY_HZ must be 1 to "
                         "1000000");
          constexpr uint64_t period
              = nanos_per_second / rtos::clock_systick::frequency_hz;

          // The absolute deadlines prevent the drift caused by the late
          // wake-ups.
          uint64_t deadline = get_current_nanos ();
          while (true)
            {
              deadline += period;
              sleep_until (deadline);

              // When the process does not run for more than a period (a
              // busy host, a debugger), the ticks are lost; by decision
              // they are not compensated (see the README Limitations).
              uint64_t now = get_current_nanos ();
              if (now - deadline > period)
                {
                  deadline = now;
                }

              pthread_mutex_lock (&join_mutex);

              // Must precede reading the running thread (see
              // forward_pending_tick()).
              __atomic_store_n (&is_tick_pending, true, __ATOMIC_SEQ_CST);

              thread_context_t* context
                  = __atomic_load_n (&running_context, __ATOMIC_SEQ_CST);
              if (context != nullptr)
                {
                  // Ignore the errors, the thread may be exiting.
                  pthread_kill (context->thread,
                                static_cast<int> (clock::signal_number));
                }

              pthread_mutex_unlock (&join_mutex);
            }

          /* NOTREACHED */
        }

      } // namespace

      // ======================================================================

      void
      clock_systick::start (void)
      {
        sigset_t set;
        get_interrupts_set (set);
        install_handler (static_cast<int> (clock::signal_number),
                         tick_signal_handler, set);

        // The host thread inherits the mask with all signals blocked.
        sigset_t all;
        sigset_t old;
        get_all_set (all);
        pthread_sigmask (SIG_SETMASK, &all, &old);

        pthread_t thread;
        int res
            = pthread_create (&thread, nullptr, tick_thread_entry, nullptr);
        if (res != 0)
          {
            fail ("pthread_create(tick)", res);
          }
        pthread_detach (thread);

        pthread_sigmask (SIG_SETMASK, &old, nullptr);
      }

      // ======================================================================

      // The time of the previous tick, in microseconds, as accounted
      // by the core (see cycles_per_tick()).
      static uint64_t previous_timestamp;

      static uint64_t
      get_current_micros (void)
      {
        return get_current_nanos () / 1000u;
      }

      // The core adds the uint32_t per tick deltas to its count; a longer
      // gap (the process stopped by a debugger, the host asleep) is
      // returned in parts over the next ticks, so no time is lost and
      // hrclock stays monotonic.
      static uint32_t
      micros_since_previous (void)
      {
        uint64_t delta = get_current_micros () - previous_timestamp;

        return (delta > UINT32_MAX) ? UINT32_MAX
                                    : static_cast<uint32_t> (delta);
      }

      void
      clock_highres::start (void)
      {
        previous_timestamp = get_current_micros ();
      }

      uint32_t
      clock_highres::input_clock_frequency_hz (void)
      {
        // The monotonic clock is read in microseconds; a higher frequency
        // would change the meaning of the hrclock values.
        return 1000000;
      }

      uint32_t
      clock_highres::cycles_per_tick (void)
      {
        uint32_t delta = micros_since_previous ();
        previous_timestamp += delta;

        return delta;
      }

      uint32_t
      clock_highres::cycles_since_tick (void)
      {
        return micros_since_previous ();
      }

    } /* namespace port */
  } /* namespace rtos */
} /* namespace os */

// ----------------------------------------------------------------------------

#endif /* defined(__APPLE__) || defined(__linux__) */
