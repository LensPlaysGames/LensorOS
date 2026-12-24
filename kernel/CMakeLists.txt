# Copyright 2022, Contributors To LensorOS.
# All rights reserved.
#
# This file is part of LensorOS.
#
# LensorOS is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# LensorOS is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with LensorOS. If not, see <https://www.gnu.org/licenses

# Export compilation database in JSON format.
set( CMAKE_EXPORT_COMPILE_COMMANDS on )

# Output executable files to `/bin` directory.
set( EXECUTABLE_OUTPUT_PATH ${CMAKE_SOURCE_DIR}/bin )

# NOTE: *NOT* cached! Only while processing this directory
set(LENSOROS_KERNEL_BUILD ON)

cmake_minimum_required( VERSION 3.20 )
project( LensorOSKernel VERSION ${LensorOS_VERSION} LANGUAGES ${LensorOS_LANGUAGES} )

add_definitions(-D__kernel__)

# Interrupts must be compiled with general registers only.
add_library(
  Interrupts
  src/${ARCH}/interrupts.cpp
  src/panic.cpp
)
target_compile_options(
  Interrupts PRIVATE
  -ffreestanding
  -fshort-wchar

  -fno-exceptions
  -fno-tree-vectorize
  -fno-fast-math
  -fno-associative-math

  -c
)
target_compile_definitions(
  Interrupts PRIVATE
  ${MACHINE} ${ARCH}
)
target_include_directories(
  Interrupts
  PRIVATE
  src/
)

if (${ARCH} MATCHES "x86_64")
  target_compile_options(
    Interrupts PRIVATE
    -mcmodel=kernel
    -mgeneral-regs-only
    -mno-red-zone
    -mno-sse
    -mno-sse2
  )

  add_library(
    Assembly
    src/x86_64/cpuid.asm
    src/x86_64/gdt.asm
    src/x86_64/syscalls.asm
    src/x86_64/prekernel.asm
    src/x86_64/scheduler.asm
  )
  string( APPEND CMAKE_ASM_NASM_COMPILE_OBJECT " -f elf64" )
elseif(${ARCH} MATCHES "aarch64")
  target_compile_options(
    Interrupts PRIVATE
    # +nofp -- no floating point (floats/doubles)
    # +nosimd -- no single instruction multiple data (vectors)
    -march=armv8-a+nofp+nosimd
  )

  add_library(
    Assembly
    src/aarch64/cache.s
    src/aarch64/prekernel.s
    src/aarch64/prekernel_map_hi.s
    src/aarch64/prekernel_map_lo.s
    src/aarch64/scheduler.s
    src/aarch64/timer.s
  )
endif()

add_executable(
  Kernel
  src/acpi.cpp
  src/ahci.cpp
  src/basic_renderer.cpp
  src/bitmap.cpp
  src/cstr.cpp
  src/debug.cpp
  src/devices/devices.cpp
  src/e1000.cpp
  src/efi_memory.cpp
  src/event.cpp
  src/gpt.cpp
  src/interrupts/syscalls.cpp
  src/kernel.cpp
  src/keyboard.cpp
  src/keyboard_scancode_translation.cpp
  src/memory.cpp
  src/memory/heap.cpp
  src/memory/physical_memory_manager.cpp
  src/pci.cpp
  src/pci_descriptors.cpp
  src/pure_virtuals.cpp
  src/random_lcg.cpp
  src/random_lfsr.cpp
  src/scheduler.cpp
  src/spinlock.cpp
  src/storage/device_drivers/port_controller.cpp
  src/storage/filesystem_drivers/file_allocation_table.cpp
  src/storage/filesystem_drivers/input.cpp
  src/storage/filesystem_drivers/pipe.cpp
  src/storage/filesystem_drivers/socket.cpp
  src/system.cpp
  src/tests.cpp
  src/time.cpp
  src/uart.cpp
  src/utf.cpp
  src/virtual_filesystem.cpp
  src/xhci_driver.cpp
)
if (${ARCH} MATCHES "x86_64")
  target_compile_options(
    Kernel PRIVATE
    -mcmodel=kernel
    -mno-red-zone
    -mno-sse
    -mno-sse2
  )
  target_sources(
    Kernel PRIVATE
    src/x86_64/cpu.cpp
    src/x86_64/cpuid.cpp
    src/x86_64/gdt.cpp
    src/x86_64/high_definition_audio.cpp
    src/x86_64/hpet.cpp
    src/x86_64/idt.cpp
    src/x86_64/kstage1.cpp
    src/x86_64/lapic.cpp
    src/x86_64/mouse.cpp
    src/x86_64/pit.cpp
    src/x86_64/rtc.cpp
    src/x86_64/time.cpp
    src/x86_64/tss.cpp
    src/x86_64/uart.cpp
    src/x86_64/virtual_memory_manager.cpp
  )
elseif(${ARCH} MATCHES "aarch64")

  target_sources(
    Kernel PRIVATE
    src/aarch64/cpu.cpp
    src/aarch64/device_tree_dump.cpp
    src/aarch64/kstage1.cpp
    src/aarch64/time.cpp
    src/aarch64/virtual_memory.cpp
  )

  if (${MACHINE} MATCHES "LAFRITE")
    target_sources(
      Kernel PRIVATE
      src/aarch64/uart_meson.cpp
    )
    target_sources(
      Assembly PRIVATE
      src/aarch64/uart_meson.s
    )
  else()
    target_sources(
      Kernel PRIVATE
      src/aarch64/uart_primecell.cpp
    )
    target_sources(
      Assembly PRIVATE
      src/aarch64/uart_primecell.s
    )
  endif()

endif()
set_target_properties( Kernel PROPERTIES OUTPUT_NAME kernel.elf )
target_compile_definitions(
  Kernel PRIVATE
  ${MACHINE} ${ARCH}
)
if( HIDE_UART_COLOR_CODES )
  target_compile_definitions(
    Kernel PRIVATE
    "LENSOR_OS_UART_HIDE_COLOR_CODES"
  )
endif()
target_compile_options(
  Kernel PRIVATE
  -nostdinc
  -ffreestanding
  -fshort-wchar

  -fno-use-cxa-atexit
  -fno-exceptions
  -fno-rtti
  -fno-tree-vectorize
  -fno-fast-math
  -fno-associative-math

  -Wall
  -Wextra
  -Werror

  -Wno-unused-parameter
)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  target_compile_options(
    Kernel PRIVATE
    -Wno-unused-private-field
    -Wno-unused-const-variable
    -Wno-c99-designator
    -Wno-unknown-warning-option
    -fno-use-cxa-atexit
  )
endif()
target_link_options(
  Kernel PRIVATE
  -T ${CMAKE_CURRENT_LIST_DIR}/src/${ARCH}/kernel.ld
  -static
  -Bsymbolic
  -nostdlib
  -z max-page-size=0x1000
)
target_include_directories(
  Kernel
  PRIVATE
  src/
)
target_link_libraries( Kernel PRIVATE Interrupts )
target_link_libraries( Kernel PRIVATE Assembly )

# Ensure `kernel/bin` directory exists and copy `kernel/res` into it.
add_custom_command(
  TARGET Kernel
  PRE_BUILD
  COMMAND
  ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_LIST_DIR}/../boot/LensorOS
  COMMAND
  ${CMAKE_COMMAND} -E copy_directory
  ${CMAKE_CURRENT_LIST_DIR}/res ${CMAKE_CURRENT_LIST_DIR}/../boot/LensorOS
  VERBATIM
)
