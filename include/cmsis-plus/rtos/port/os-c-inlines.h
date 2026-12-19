/*
 * This file is part of the µOS++ project (https://micro-os-plus.github.io/).
 * Copyright (c) 2026 Liviu Ionescu. All rights reserved.
 *
 * Permission to use, copy, modify, and/or distribute this software
 * for any purpose is hereby granted, under the terms of the MIT license.
 *
 * If a copy of the license was not distributed with this file, it can
 * be obtained from https://opensource.org/licenses/mit/.
 */

/*
 * The POSIX (macOS and GNU/Linux) inline implementations of the port functions which are
 * available from both C and C++.
 *
 * It is included in `cmsis-plus/diag/trace.h`, so it must not include
 * any µOS++ header which uses the trace functions, or the CMSIS device
 * header.
 */

#ifndef CMSIS_PLUS_RTOS_PORT_OS_C_INLINES_H_
#define CMSIS_PLUS_RTOS_PORT_OS_C_INLINES_H_

// ----------------------------------------------------------------------------

#include <stdbool.h>
#include <stdint.h>

// ----------------------------------------------------------------------------

#if defined(__cplusplus)
extern "C"
{
#endif // defined(__cplusplus)

  // --------------------------------------------------------------------------

  /**
   * @brief Stop in the debugger.
   *
   * @details
   * Does nothing, since without a debugger a breakpoint would terminate
   * the process.
   */
  inline void __attribute__ ((always_inline))
  os_port_debug_break (void)
  {
  }

  /**
   * @brief Check if a debugger is connected.
   *
   * @retval false The presence of a debugger is not known.
   *
   * @details
   * There is no portable method to find if the process is debugged.
   */
  inline bool __attribute__ ((always_inline))
  os_port_debug_is_connected (void)
  {
    return false;
  }

  /**
   * @brief Allow the debugger to access the memory while the core sleeps.
   *
   * @details
   * Does nothing, since the memory of a process is always accessible to
   * the debugger.
   */
  inline void __attribute__ ((always_inline))
  os_port_debug_keep_accessible (void)
  {
  }

  // --------------------------------------------------------------------------

#if defined(__cplusplus)
}
#endif // defined(__cplusplus)

// ----------------------------------------------------------------------------

#endif /* CMSIS_PLUS_RTOS_PORT_OS_C_INLINES_H_ */
