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
 * The initial CMSIS++ RTOS API was inspired by CMSIS RTOS API v1.x,
 * Copyright (c) 2013 ARM LIMITED
 */

/*
 * This file is part of the CMSIS++ proposal, intended as a CMSIS
 * replacement for C++ applications.
 *
 * It is included in `cmsis-plus/rtos/port/os-decls.h`, to customise
 * it with port specific declarations.
 *
 * These structures (which basically contain handlers)
 * are conditionally included in the system objects
 * when they are implemented using the port native objects.
 */

#ifndef CMSIS_PLUS_RTOS_PORT_OS_C_DECLS_H_
#define CMSIS_PLUS_RTOS_PORT_OS_C_DECLS_H_

// The version of the port contract implemented by this port, checked by the
// RTOS. The port works only with the RTOS that requires the same version.
#define OS_INTEGER_RTOS_PORT_CONTRACT_VERSION (2)

#include <stdint.h>

#include <pthread.h>
#include <signal.h>
#include <stdbool.h>

// Must match port::clock::timestamp_t
typedef uint64_t os_port_clock_timestamp_t;

// Must match port::clock::duration_t
typedef uint32_t os_port_clock_duration_t;

// Must match port::clock::offset_t
typedef uint64_t os_port_clock_offset_t;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpadded"

// The host thread that runs the µOS++ thread, and its hand-off state.
// Must match port::thread_context_t.
typedef struct
{
  pthread_t thread; // Valid only while is_created is true.
  sigset_t start_mask; // The signal mask of the thread function.
  pthread_mutex_t mutex; // Protects is_dispatched.
  pthread_cond_t condition; // Signalled when is_dispatched changes.
  bool is_dispatched; // Set to allow the thread to run.
  bool is_created; // The host thread exists and was not yet joined.
  bool is_exiting; // The thread terminated itself.
  bool must_exit; // The thread was killed, and must exit when resumed.
} os_port_thread_context_t;

#pragma GCC diagnostic pop

typedef bool os_port_scheduler_state_t;

// Signal set (true if signal blocked)
typedef bool os_port_irq_state_t;

typedef uint64_t os_port_thread_stack_element_t;
typedef uint64_t os_port_thread_stack_allocation_element_t;

#endif /* CMSIS_PLUS_RTOS_PORT_OS_C_DECLS_H_ */
