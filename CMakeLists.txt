# -----------------------------------------------------------------------------
# DO NOT EDIT! Automatically generated from template file:
# xcdl-package.jsonc
#
# This file is part of the µOS++ project (https://micro-os-plus.github.io/).
# Copyright (c) 2021-2026 Liviu Ionescu. All rights reserved.
#
# Permission to use, copy, modify, and/or distribute this software for any
# purpose is hereby granted, under the terms of the MIT license.
#
# If a copy of the license was not distributed with this file, it can be
# obtained from https://opensource.org/licenses/mit.
#
# -----------------------------------------------------------------------------

# This file is intended to be used by applications via:
#
# `add_subdirectory("xpacks/@micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix")`
#
# This creates libraries that can be linked to a target with:
#
# ~~~
# target_link_libraries(your-target PUBLIC micro-os-plus::iii-architecture-synthetic-posix-libucontext)
# target_link_libraries(your-target PUBLIC micro-os-plus::iii-architecture-synthetic-posix)
# ~~~

# -----------------------------------------------------------------------------

# To access the optional functions, include the
# `cmake/micro-os-plus-build-helper.cmake` file from the
# `@micro-os-plus/build-helper` package.

if (COMMAND xpack_get_package_name_and_version)
  xpack_get_package_name_and_version (
    "${CMAKE_CURRENT_SOURCE_DIR}/package.json"
  )
  message (
    VERBOSE
    "Processing xpm package ${PACKAGE_JSON_NAME}@${PACKAGE_JSON_VERSION}..."
  )
endif ()

# -----------------------------------------------------------------------------

if (CMAKE_VERSION VERSION_LESS 3.20)
  message (
    FATAL_ERROR
      "@micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix requires CMake 3.20 or later;"
      "found ${CMAKE_VERSION}"
  )
endif ()

# -----------------------------------------------------------------------------

# https://cmake.org/cmake/help/v3.20/command/add_library.html?highlight=interface#interface-libraries
# Interface libraries are the main targets, which consumers (like embedded
# applications) link against. It defines the public API and properties of the
# library; sources are propagated to and compiled by each consumer.
#
# When the XCDL component requests them in `cdlArtefacts`, an objects library
# and/or a static library are also defined, each built independently from the
# same public and private parts, so that the sources are compiled once for all
# the consumers, with their private settings, which do not reach them.
#
# The objects and static libraries carry no configuration of their own (the
# target options, the application configuration headers); the consumer must
# provide it to each of them that it uses (for example by prepending the
# compile options common to all its targets).

# Visibility keywords: PRIVATE applies to the target itself; INTERFACE passes
# properties up to targets that link against it; PUBLIC does both.

# -----------------------------------------------------------------------------

# The synthetic POSIX architecture definitions, with the context switch implemented with ucontext or libucontext, cooperative only.

# The XCDL definitions are split into two libraries, one public and one private.

# The public part: the definitions also needed by the consumers, and the
# public parts of the dependencies.
add_library (
  micro-os-plus-iii-architecture-synthetic-posix-libucontext-public-interface
  INTERFACE EXCLUDE_FROM_ALL
)

target_include_directories (
  micro-os-plus-iii-architecture-synthetic-posix-libucontext-public-interface
  INTERFACE "libucontext/include"
)

# The private part: the sources, and the definitions used only to compile
# them.
add_library (
  micro-os-plus-iii-architecture-synthetic-posix-libucontext-private-interface
  INTERFACE EXCLUDE_FROM_ALL
)

target_sources (
  micro-os-plus-iii-architecture-synthetic-posix-libucontext-private-interface
  INTERFACE "src/diag/trace-posix.cpp" "libucontext/src/rtos/os-core.cpp"
)

# The full interface library: the public and the private parts, and the full
# interface libraries of the dependencies; the sources are compiled by each
# consumer.
add_library (
  micro-os-plus-iii-architecture-synthetic-posix-libucontext-interface
  INTERFACE EXCLUDE_FROM_ALL
)

target_link_libraries (
  micro-os-plus-iii-architecture-synthetic-posix-libucontext-interface
  INTERFACE
    micro-os-plus-iii-architecture-synthetic-posix-libucontext-public-interface
    micro-os-plus-iii-architecture-synthetic-posix-libucontext-private-interface
)

if (COMMAND xpack_display_target_lists)
  xpack_display_target_lists (
    micro-os-plus-iii-architecture-synthetic-posix-libucontext-public-interface
  )
  xpack_display_target_lists (
    micro-os-plus-iii-architecture-synthetic-posix-libucontext-private-interface
  )
  xpack_display_target_lists (
    micro-os-plus-iii-architecture-synthetic-posix-libucontext-interface
  )
endif ()

# -----------------------------------------------------------------------------
# Alias.

# Export an alias target using namespaced syntax (Project::Target). This is the
# canonical pattern for consumption via target_link_libraries(), whether the
# dependency is added via add_subdirectory(), FetchContent, or an installed
# package via find_package(). Using "::" lets CMake detect an invalid or
# misspelled target name at configure time, rather than silently passing it
# through to the linker as a plain string or flag. Note: alias targets are
# read-only; properties must be set on the underlying target, not on the alias
# itself.
# https://cmake.org/cmake/help/v3.20/command/add_library.html#alias-libraries
add_library (
  micro-os-plus::iii-architecture-synthetic-posix-libucontext ALIAS
  micro-os-plus-iii-architecture-synthetic-posix-libucontext-interface
)
message (
  VERBOSE
  "> micro-os-plus::iii-architecture-synthetic-posix-libucontext -> micro-os-plus-iii-architecture-synthetic-posix-libucontext-interface"
)

# -----------------------------------------------------------------------------

# The synthetic POSIX architecture definitions, with one host thread for each µOS++ thread.

# The XCDL definitions are split into two libraries, one public and one private.

# The public part: the definitions also needed by the consumers, and the
# public parts of the dependencies.
add_library (
  micro-os-plus-iii-architecture-synthetic-posix-public-interface INTERFACE
  EXCLUDE_FROM_ALL
)

target_include_directories (
  micro-os-plus-iii-architecture-synthetic-posix-public-interface
  INTERFACE "posix/include"
)

# The private part: the sources, and the definitions used only to compile
# them.
add_library (
  micro-os-plus-iii-architecture-synthetic-posix-private-interface INTERFACE
  EXCLUDE_FROM_ALL
)

target_sources (
  micro-os-plus-iii-architecture-synthetic-posix-private-interface
  INTERFACE "src/diag/trace-posix.cpp" "posix/src/rtos/os-core.cpp"
)

# The full interface library: the public and the private parts, and the full
# interface libraries of the dependencies; the sources are compiled by each
# consumer.
add_library (
  micro-os-plus-iii-architecture-synthetic-posix-interface INTERFACE
  EXCLUDE_FROM_ALL
)

target_link_libraries (
  micro-os-plus-iii-architecture-synthetic-posix-interface
  INTERFACE micro-os-plus-iii-architecture-synthetic-posix-public-interface
            micro-os-plus-iii-architecture-synthetic-posix-private-interface
)

if (COMMAND xpack_display_target_lists)
  xpack_display_target_lists (
    micro-os-plus-iii-architecture-synthetic-posix-public-interface
  )
  xpack_display_target_lists (
    micro-os-plus-iii-architecture-synthetic-posix-private-interface
  )
  xpack_display_target_lists (
    micro-os-plus-iii-architecture-synthetic-posix-interface
  )
endif ()

# -----------------------------------------------------------------------------
# Alias.

# Export an alias target using namespaced syntax (Project::Target). This is the
# canonical pattern for consumption via target_link_libraries(), whether the
# dependency is added via add_subdirectory(), FetchContent, or an installed
# package via find_package(). Using "::" lets CMake detect an invalid or
# misspelled target name at configure time, rather than silently passing it
# through to the linker as a plain string or flag. Note: alias targets are
# read-only; properties must be set on the underlying target, not on the alias
# itself.
# https://cmake.org/cmake/help/v3.20/command/add_library.html#alias-libraries
add_library (
  micro-os-plus::iii-architecture-synthetic-posix ALIAS
  micro-os-plus-iii-architecture-synthetic-posix-interface
)
message (
  VERBOSE
  "> micro-os-plus::iii-architecture-synthetic-posix -> micro-os-plus-iii-architecture-synthetic-posix-interface"
)

# -----------------------------------------------------------------------------
