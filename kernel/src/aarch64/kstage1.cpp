#include <aarch64/device_tree.h>
#include <aarch64/uart.h>
#include <kstage1.h>
#include <memory/api.h>
#include <memory/common.h>
#include <memory/heap.h>
#include <memory/physical_memory_manager.h>
#include <panic.h>
#include <uart.h>

void kstage1(uintptr_t base, BootInfo* bInfo) {
    KERNEL_PHYSICAL = (uintptr_t)base;

    UART::Base = 0xc81004c0;
    UART::initialize();
    UART::out_raw('^');
    UART::outc('\n');

    UART::out((uintptr_t)bInfo);
    UART::outc('\n');

    UART::out((uintptr_t)bInfo->map);
    UART::outc('\n');

    std::print("!LensorOS Testing!\n");

    std::print("!LensorOS {} Testing!\n", 12345);

    std::print("LensorOS Kernel loaded at {:#x}\n", base);

    // Setup physical memory allocator from EFI memory map.
    Memory::init_physical(
        bInfo->map,
        bInfo->mapSize,
        bInfo->mapDescSize);

    std::print("physical memory manager -- done\n");

    Memory::startup_handle = Memory::active_memory_space();

    // Setup dynamic memory allocation (`new`, `delete`).
    init_heap();

    std::print("heap initialized\n");

    // Informational/debug memory printout
    Memory::print_physmem();
    heap_print_debug_summed();

    fdt_header& fdt = *(fdt_header*)bInfo->devices;
    std::print("device tree: {}\n", bInfo->devices);
    dump_device_tree(&fdt);

    hang();
}
